#include <Arduino.h>
#include <Preferences.h>
#include <driver/rmt.h>
#include <esp_timer.h>
#include "Controles.h"
#include "Pulsos.h"
#include "Historico.h"
#include "Nuvem.h"
#include "Visor.h"
#include "Painel.h"

constexpr int RX_PIN = 27;
constexpr gpio_num_t TX_PIN = GPIO_NUM_26;
constexpr int LED_AZUL_PIN = 2;
constexpr int LED_ACESO = HIGH;
constexpr uint32_t PISCADA_MS = 150;
constexpr bool RX_INVERTIDO = false;
constexpr int REPETICOES = 6;
constexpr uint32_t TEMPO_CAPTURA_MS = 10000;
constexpr rmt_channel_t CANAL = RMT_CHANNEL_0;
static_assert(RX_PIN != TX_PIN, "Use pinos distintos para RX e TX");
static_assert(LED_AZUL_PIN != RX_PIN && LED_AZUL_PIN != TX_PIN, "Separe o LED dos pinos RF");

struct Pulso {
  uint32_t us;
  bool alto;
};

Preferences memoria;
esp_timer_handle_t temporizadorLed = nullptr;
QueueHandle_t fila;
volatile uint32_t ultimaBorda;
volatile bool perdeuPulso;
bool pronto = false;
bool escutando = false;
rf::Catalogo catalogo;
rf::Estado estados[rf::CONTROLES];
rf::Historico historico;
uint32_t proximoRegistro = 0, fimConsulta = 0;
int filtroControle = 0;
uint32_t estadosSalvos = 0, ultimaMudanca = 0;
bool salvarPendente = false;
rf::Captura captura;
rf::Diagnostico diagnostico;
rf::Quadro trecho{}, amostra{};
rf::Tecla aprendendo{};
bool monitorando = false;
uint16_t pulsosDetectados = 0;
uint32_t inicio;
uint32_t bordas;

void IRAM_ATTR receberBorda() {
  const uint32_t agora = micros();
  const bool novoAlto = (digitalRead(RX_PIN) == HIGH) != RX_INVERTIDO;
  // Uma duracao zero descarta o quadro se houve perda de dados na fila.
  Pulso pulso{perdeuPulso ? 0U : agora - ultimaBorda, !novoAlto};
  ultimaBorda = agora;
  perdeuPulso = xQueueSendFromISR(fila, &pulso, nullptr) != pdTRUE;
}

String chave(rf::Tecla tecla) {
  return String("rf") + tecla.idMemoria();
}

bool carregar(rf::Tecla tecla, rf::Quadro &q) {
  const String nome = chave(tecla);
  if (!memoria.isKey(nome.c_str())) return false;
  const size_t bytes = memoria.getBytesLength(nome.c_str());
  if (!bytes || bytes > sizeof(q.us) || bytes % sizeof(uint16_t)) return false;
  q.tamanho = static_cast<uint16_t>(bytes / sizeof(uint16_t));
  return memoria.getBytes(nome.c_str(), q.us, bytes) == bytes && q.valido();
}

void escutar() {
  if (escutando) detachInterrupt(digitalPinToInterrupt(RX_PIN));
  captura = rf::Captura{};
  catalogo.limparLeitura();
  xQueueReset(fila);
  perdeuPulso = true;
  attachInterrupt(digitalPinToInterrupt(RX_PIN), receberBorda, CHANGE);
  escutando = true;
}

void iniciarCaptura(rf::Tecla tecla) {
  diagnostico = rf::Diagnostico{};
  trecho.tamanho = amostra.tamanho = 0;
  aprendendo = tecla;
  monitorando = tecla.controle == 0;
  pulsosDetectados = 0;
  bordas = 0;
  inicio = millis();
  escutar();
  painel::inicioCaptura(tecla);
  if (monitorando) {
    visor::mensagem("Monitor RX", "Aguardando sinal\nSem gravacao\nSair: cancelar");
    Serial.println("Monitor RX ativo. Sem gravacao. Use cancelar para sair.");
    Serial.printf("Janela do ventilador %lu ms.\n", (unsigned long)(rf::JANELA_VENTILADOR_US / 1000));
    return;
  }
  visor::fixa("Aprendendo", "%-13s Tec. %d\n%s\nSegure o botao (%lus)",
                  tecla.nome(), tecla.numero, rf::nomeTecla(tecla.numero),
                  (unsigned long)(TEMPO_CAPTURA_MS / 1000));
  Serial.printf("%s, tecla %d. Pressione e segure o botao. Prazo de %lu ms.\n",
                tecla.nome(), tecla.numero, (unsigned long)TEMPO_CAPTURA_MS);
}

void pararCaptura() {
  if (monitorando || aprendendo.controle) painel::fimCaptura("Captura cancelada.");
  if (escutando) detachInterrupt(digitalPinToInterrupt(RX_PIN));
  escutando = false;
  aprendendo = {};
  monitorando = false;
}

void mostrarPulsos(const rf::Quadro &q) {
  if (q.duplo()) Serial.println("Dois quadros de 66 pulsos com finais diferentes.");
  Serial.println("Duracoes em us, alternando alto e baixo");
  for (int i = 0; i < q.tamanho; ++i) Serial.printf("%u ", q.us[i]);
  Serial.println();
}

// Guarda um trecho para diagnostico mesmo sem reconhecer a pausa do controle.
void observar(const Pulso &pulso) {
  if (pulso.us < rf::MIN_US || pulso.us > rf::MAX_US ||
      pulso.alto != (trecho.tamanho % 2 == 0)) {
    if (trecho.tamanho > amostra.tamanho) amostra = trecho;
    trecho.tamanho = 0;
    return;
  }
  trecho.us[trecho.tamanho++] = static_cast<uint16_t>(pulso.us);
  if (trecho.tamanho == rf::MAX_PULSOS) {
    amostra = trecho;
    trecho.tamanho = 0;
  }
}

void mostrarDiagnostico(const rf::Diagnostico &d) {
  Serial.printf("RX | Compativeis %lu | Comparacoes %lu | Exemplo %u pulsos, pausa %u us | ",
                (unsigned long)d.compativeis, (unsigned long)d.comparacoes, d.atual, d.pausa);
  if (!d.anterior) {
    Serial.println("Sem candidato anterior disponivel");
  } else if (d.anterior != d.atual) {
    Serial.printf("Tamanhos diferentes (%u e %u)\n", d.anterior, d.atual);
  } else if (!d.posicao) {
    Serial.println("Apenas um quadro corresponde ao perfil do ventilador");
  } else {
    Serial.printf("Diferenca no pulso %u (%u e %u us)\n", d.posicao, d.antes, d.depois);
  }
}

void informarRecepcao() {
  painel::atividade(bordas, captura.candidatos, pulsosDetectados != 0);
  const char *situacao = pulsosDetectados ? "Padrao repetido" :
      diagnostico.compativeis ? "Quadro compativel" : bordas ? "Sem repeticao" : "Sem atividade";
  visor::mensagem("Monitor RX", "Bordas %lu\nCandidatos %lu\n%s", (unsigned long)bordas,
                  (unsigned long)captura.candidatos, situacao);
  Serial.printf("RX | Bordas %lu | Candidatos %lu | ",
                (unsigned long)bordas, (unsigned long)captura.candidatos);
  if (pulsosDetectados) {
    Serial.printf("PADRAO REPETIDO (%u pulsos por quadro)\n", pulsosDetectados);
  } else if (diagnostico.compativeis) {
    Serial.println("QUADRO COMPATIVEL (sem repeticao confirmada)");
  } else if (bordas) {
    Serial.println("Atividade sem repeticao confirmada");
  } else {
    Serial.println("Sem atividade");
  }
  if (!pulsosDetectados && captura.candidatos) mostrarDiagnostico(diagnostico);
  // Zera apenas os contadores. Um comando pode atravessar a virada do segundo.
  bordas = captura.candidatos = 0;
  diagnostico = rf::Diagnostico{};
  pulsosDetectados = 0;
  inicio = millis();
}

void imprimirRegistro(const rf::Registro &r) {
  const rf::Estado &e = r.estado;
  Serial.printf("[+%lus] %s | %s - %s | Motor %s | %s | Velocidade %d | Luz %s\n",
                (unsigned long)r.segundos, r.origem, r.tecla.nome(),
                r.tecla.numero ? rf::nomeTecla(r.tecla.numero) : "Ajuste de luz",
                e.velocidade ? "ligado" : "parado", e.exaustor ? "Exaustor" : "Ventilador",
                e.velocidade, e.luz ? "ligada" : "desligada");
}

void consultarHistorico(int controle) {
  filtroControle = controle;
  proximoRegistro = historico.inicio();
  fimConsulta = historico.fim();
  int quantidade = 0;
  for (uint32_t i = proximoRegistro; i < fimConsulta; ++i) {
    if (historico.consultar(i, controle)) ++quantidade;
  }
  const char *nome = controle ? rf::nomeControle(controle) : "Todos os controles";
  Serial.printf("Historico | %s | %d registros | Segundos desde a inicializacao | Estados estimados\n",
                nome, quantidade);
  visor::mensagem("Historico", "%s\n%d registros\nDetalhes no serial", nome, quantidade);
}

// Intercala a listagem com o processamento dos pulsos do RX.
void imprimirProximoRegistro() {
  while (proximoRegistro < fimConsulta) {
    const rf::Registro *r = historico.consultar(proximoRegistro++, filtroControle);
    if (r) {
      imprimirRegistro(*r);
      break;
    }
  }
}

void registrarEstado(rf::Tecla tecla, const char *origem) {
  const rf::Estado &e = estados[tecla.controle - 1];
  imprimirRegistro(historico.adicionar(uint32_t(esp_timer_get_time() / 1000000), origem, tecla, e));
  ultimaMudanca = millis();
  salvarPendente = rf::codificarEstados(estados) != estadosSalvos;
}

void salvarEstimativas() {
  if (!salvarPendente || aprendendo.controle || millis() - ultimaMudanca < 5000) return;
  const uint32_t valor = rf::codificarEstados(estados);
  if (memoria.putUInt("estados", valor) == sizeof(valor)) {
    estadosSalvos = valor;
  } else {
    Serial.println("Falha ao salvar estimativas. Estados mantidos apenas em RAM.");
  }
  salvarPendente = false;
}

void atualizarEstado(rf::Tecla tecla, const char *origem) {
  rf::Estado &e = estados[tecla.controle - 1];
  e.aplicar(tecla.numero);
  registrarEstado(tecla, origem);
  visor::comando(origem, tecla, e);
  nuvem::informar(tecla.controle, e);
}

void processarCaptura() {
  if (monitorando) {
    if (millis() - inicio >= 1000) informarRecepcao();
  } else if (aprendendo.controle && millis() - inicio >= TEMPO_CAPTURA_MS) {
    visor::mensagem("Tempo esgotado", "%-13s Tec. %d\nCandidatos %lu\nNada gravado",
                    aprendendo.nome(), aprendendo.numero, (unsigned long)captura.candidatos);
    pararCaptura();
    painel::fimCaptura("Tempo esgotado. Nenhuma alteração.");
    Serial.printf("Tempo esgotado. %lu bordas, %lu quadros candidatos. Nada gravado.\n",
                  (unsigned long)bordas, (unsigned long)captura.candidatos);
    if (trecho.tamanho > amostra.tamanho) amostra = trecho;
    if (amostra.tamanho) {
      Serial.println("Amostra sem validacao, pode conter ruido.");
      mostrarPulsos(amostra);
    }
    return;
  }
  Pulso pulso;
  rf::Quadro q;
  for (int i = 0; i < 128 && xQueueReceive(fila, &pulso, 0) == pdTRUE; ++i) {
    if (!aprendendo.controle) {
      const rf::Tecla original = catalogo.receber(pulso.alto, pulso.us, millis());
      if (original.controle) atualizarEstado(original, "RX controle");
      if (!monitorando) continue;
    }
    if (monitorando || aprendendo.controle) ++bordas;
    if (aprendendo.controle) observar(pulso);
    if (!captura.adicionar(pulso.alto, pulso.us, q, monitorando ? &diagnostico : nullptr)) continue;
    if (monitorando) {
      pulsosDetectados = q.pulsosPorQuadro();
      continue;
    }
    const rf::Tecla tecla = aprendendo;
    pararCaptura();
    const size_t bytes = q.tamanho * sizeof(uint16_t);
    if (memoria.putBytes(chave(tecla).c_str(), q.us, bytes) == bytes) {
      catalogo.registrar(tecla, q);
      painel::gravada(tecla);
      painel::fimCaptura("Tecla gravada.");
      catalogo.reconhecer(q, millis());  // Ignora a tecla ainda pressionada.
      visor::mensagem("Tecla gravada", "%-13s Tec. %d\n%s\n%u pulsos", tecla.nome(),
                      tecla.numero, rf::nomeTecla(tecla.numero), q.tamanho);
      Serial.printf("%s, tecla %d gravada com %u pulsos. Pode soltar o botao.\n",
                    tecla.nome(), tecla.numero, q.tamanho);
      if (q.duplo()) Serial.println("Dois quadros de 66 pulsos. Finais preservados.");
    } else {
      painel::fimCaptura("Falha ao gravar a tecla.");
      Serial.println("Falha ao gravar na memoria.");
      visor::mensagem("Erro", "Falha na gravacao\n%-13s Tec. %d", tecla.nome(), tecla.numero);
    }
    return;
  }
}

void apagarLed(void *) {
  digitalWrite(LED_AZUL_PIN, !LED_ACESO);
}

void iniciarLed() {
  pinMode(LED_AZUL_PIN, OUTPUT);
  apagarLed(nullptr);
  esp_timer_create_args_t config{};
  config.callback = apagarLed;
  config.name = "led_tx";
  if (esp_timer_create(&config, &temporizadorLed) != ESP_OK) {
    Serial.println("Indicador LED indisponivel. RF continua ativo.");
  }
}

void sinalizarEnvio() {
  if (!temporizadorLed) return;
  // O temporizador apaga o LED mesmo se outro envio bloquear o loop.
  esp_timer_stop(temporizadorLed);
  digitalWrite(LED_AZUL_PIN, LED_ACESO);
  if (esp_timer_start_once(temporizadorLed, PISCADA_MS * 1000ULL) != ESP_OK) {
    apagarLed(nullptr);
  }
}

void enviar(rf::Tecla tecla, const rf::Quadro &q, const char *origem) {
  pararCaptura();  // Nao interpretar como novo comando o eco do proprio TX.
  static rmt_item32_t itens[REPETICOES * rf::MAX_PULSOS / 2];
  int total = 0;
  const int tamanho = q.pulsosPorQuadro();
  for (int r = 0; r < REPETICOES; ++r) {
    const uint16_t *us = q.pulsosDaRepeticao(r);
    for (int i = 0; i < tamanho; i += 2) {
      rmt_item32_t &item = itens[total++];
      item.level0 = 1;
      item.duration0 = us[i];
      item.level1 = 0;
      item.duration1 = us[i + 1];
    }
  }
  const esp_err_t erro = rmt_write_items(CANAL, itens, total, true);
  if (erro == ESP_OK) {
    sinalizarEnvio();
    atualizarEstado(tecla, origem);
  } else {
    visor::mensagem("Falha no TX", "%-13s Tec. %d\n%s", tecla.nome(), tecla.numero,
                    esp_err_to_name(erro));
    nuvem::informar(tecla.controle, estados[tecla.controle - 1]);
  }
  Serial.println(erro == ESP_OK ? "Transmissao concluida." : esp_err_to_name(erro));
}

void processarNuvem() {
  rf::Pedido p;
  if (!nuvem::proximo(p)) return;
  rf::Estado &e = estados[p.controle - 1];
  const int numero = e.selecionar(p.funcao, p.valor);
  if (monitorando || aprendendo.controle) {
    Serial.println("RainMaker ocupado com a captura. Repita apos sair.");
    visor::mensagem("RainMaker", "Captura em andamento\nTente novamente\napos sair");
  } else if (p.funcao == rf::AJUSTE_LUZ && numero == 0) {
    e.luz = bool(p.valor);
    registrarEstado({p.controle, 0}, "Ajuste sem RF");
    visor::mensagem("Ajuste sem RF", "%s\nLuz %s\nSem transmissao",
                    rf::nomeControle(p.controle), e.luz ? "ligada" : "desligada");
    Serial.printf("%s | Luz corrigida para %s, sem RF.\n", rf::nomeControle(p.controle),
                  e.luz ? "ligada" : "desligada");
  } else if (numero > 0) {
    const rf::Tecla tecla{p.controle, numero};
    rf::Quadro q;
    Serial.printf("RainMaker %s - %s. ", tecla.nome(), rf::nomeTecla(numero));
    if (carregar(tecla, q)) return enviar(tecla, q, "TX RainMaker");
    Serial.printf("Falta aprender %d %d.\n", p.controle, numero);
    visor::mensagem("Tecla vazia", "%s\n%s\naprender %d %d",
                    tecla.nome(), rf::nomeTecla(numero), p.controle, numero);
  } else if (p.funcao == rf::LUZ && numero == 0) {
    visor::mensagem("RainMaker", "%s\nLuz ja %s\nSem transmissao",
                    rf::nomeControle(p.controle), e.luz ? "ligada" : "desligada");
  }
  nuvem::informar(p.controle, e);
}

void ajuda() {
  visor::mensagem("Ajuda serial", "aprender C T | listar\nenviar C T | ver C T\nestado | monitor | qr");
  Serial.printf("Controle C de 1 a %d | Tecla T de 1 a %d\n", rf::CONTROLES, rf::TECLAS);
  Serial.println("aprender C T | enviar C T | ver C T | listar C | listar | monitor | cancelar | ajuda");
  for (int c = 1; c <= rf::CONTROLES; ++c) Serial.printf("%d - %s\n", c, rf::nomeControle(c));
  Serial.printf("Exemplo: enviar 2 1 usa a tecla 1 de %s. Com apenas T, usa %s.\n",
                rf::nomeControle(2), rf::nomeControle(1));
  Serial.println("Aprender substitui somente a tecla indicada apos uma captura valida.");
  Serial.println("qr | estado | historico | historico C | wifi reset");
}

int listarControle(int controle) {
  rf::Quadro q;
  int gravadas = 0;
  Serial.printf("%s\n", rf::nomeControle(controle));
  for (int t = 1; t <= rf::TECLAS; ++t) {
    const rf::Tecla tecla{controle, t};
    if (carregar(tecla, q)) {
      ++gravadas;
      Serial.printf("  Tecla %2d - %-12s - %u pulsos\n", t, rf::nomeTecla(t), q.tamanho);
    } else {
      Serial.printf("  Tecla %2d - %-12s - %s\n", t, rf::nomeTecla(t),
                    memoria.isKey(chave(tecla).c_str()) ? "invalida" : "livre");
    }
  }
  Serial.printf("  Gravadas %d de %d\n", gravadas, rf::TECLAS);
  return gravadas;
}

void executar(String linha) {
  linha.trim();
  linha.toLowerCase();
  if (!linha.length()) return;
  if (aprendendo.controle || monitorando) {
    if (linha == "cancelar") {
      if (monitorando && bordas) informarRecepcao();
      pararCaptura();
      Serial.println("Captura cancelada.");
      visor::mensagem("Captura", "Cancelada\nNada gravado");
    } else Serial.println("Captura em curso. Use cancelar para sair.");
    return;
  }
  if (linha == "monitor") return iniciarCaptura({});
  if (linha == "qr") return nuvem::mostrarQR();
  if (linha == "wifi reset") return nuvem::redefinirWiFi();
  if (linha == "historico") return consultarHistorico(0);
  if (linha == "estado") {
    visor::resumo(estados);
    for (int c = 1; c <= rf::CONTROLES; ++c) {
      const rf::Estado &e = estados[c - 1];
      Serial.printf("Estimativa %s | Motor %s | %s | Velocidade %d | Luz %s\n",
                    rf::nomeControle(c), e.velocidade ? "ligado" : "parado",
                    e.exaustor ? "Exaustor" : "Ventilador", e.velocidade, e.luz ? "ligada" : "desligada");
    }
    return;
  }
  if (linha == "listar") {
    int gravadas[rf::CONTROLES];
    for (int c = 1; c <= rf::CONTROLES; ++c) gravadas[c - 1] = listarControle(c);
    visor::mensagem("Gravadas", "%-13s  %2d/11\n%-13s  %2d/11\n%-13s  %2d/11",
                    rf::nomeControle(1), gravadas[0], rf::nomeControle(2), gravadas[1],
                    rf::nomeControle(3), gravadas[2]);
    return;
  }
  if (linha == "ajuda") return ajuda();
  const int espaco = linha.indexOf(' ');
  if (espaco < 0) return ajuda();
  const String acao = linha.substring(0, espaco);
  const char *args = linha.c_str() + espaco + 1;
  if (acao == "listar" || acao == "historico") {
    const int controle = rf::lerControle(args);
    if (!controle) return ajuda();
    if (acao == "historico") return consultarHistorico(controle);
    const int total = listarControle(controle);
    visor::mensagem("Gravadas", "%s\n%d de %d teclas\nLista no serial", rf::nomeControle(controle), total, rf::TECLAS);
    return;
  }
  if (acao != "aprender" && acao != "ver" && acao != "enviar") return ajuda();
  rf::Tecla tecla{};
  if (!rf::lerTecla(args, tecla)) {
    visor::mensagem("Dado invalido", "Controle de 1 a 3\nTecla de 1 a 11");
    Serial.printf("Use controle de 1 a %d e tecla de 1 a %d.\n", rf::CONTROLES, rf::TECLAS);
    return;
  }
  if (acao == "aprender") return iniciarCaptura(tecla);
  rf::Quadro q;
  Serial.printf("%s, tecla %d. ", tecla.nome(), tecla.numero);
  if (!carregar(tecla, q)) {
    visor::mensagem("Sem gravacao", "%-13s Tec. %d\nVazia ou invalida", tecla.nome(), tecla.numero);
    Serial.println("Tecla vazia ou invalida.");
    return;
  }
  if (acao == "enviar") return enviar(tecla, q, "TX Serial");
  visor::mensagem("Pulsos", "%-13s Tec. %d\n%s\n%u pulsos", tecla.nome(),
                  tecla.numero, rf::nomeTecla(tecla.numero), q.tamanho);
  mostrarPulsos(q);
}

void setup() {
  Serial.begin(115200);
  visor::iniciar();
  iniciarLed();
  pinMode(RX_PIN, INPUT);
  rmt_config_t config = RMT_DEFAULT_CONFIG_TX(TX_PIN, CANAL);
  config.clk_div = 80;  // 80 MHz / 80 = 1 MHz
  config.tx_config.carrier_en = false;  // O modulo TX gera a portadora.
  fila = xQueueCreate(512, sizeof(Pulso));
  if (!fila || !memoria.begin("ventilador", false) ||
      rmt_config(&config) != ESP_OK || rmt_driver_install(CANAL, 0, 0) != ESP_OK) {
    Serial.println("Erro ao iniciar fila, memoria ou RMT. Reinicie a placa.");
    visor::fixa("Erro ao ligar", "Fila, memoria ou RMT\nReinicie a placa");
    return;
  }
  pronto = true;
  painel::iniciar(memoria);
  ajuda();
  if (memoria.isKey("estados")) {
    Serial.println(rf::restaurarEstados(memoria.getUInt("estados"), estados)
                     ? "Estimativas restauradas. Nenhum comando enviado."
                     : "Estimativas invalidas. Usando valores iniciais.");
  }
  estadosSalvos = rf::codificarEstados(estados);
  rf::Quadro q;
  for (int c = 1; c <= rf::CONTROLES; ++c) {
    for (int t = 1; t <= rf::TECLAS; ++t) {
      const rf::Tecla tecla{c, t};
      if (carregar(tecla, q)) {
        catalogo.registrar(tecla, q);
        painel::gravada(tecla);
      }
    }
  }
  visor::aguardar();
  if (!nuvem::iniciar(estados)) {
    Serial.println("RainMaker indisponivel. Serial e RF ativos.");
    visor::mensagem("RainMaker", "Indisponivel\nSerial e RF ativos");
  }
}

void loop() {
  static String linha;
  static bool longa = false;
  if (pronto) {
    while (Serial.available()) {
      const char c = Serial.read();
      if (c == '\n' || c == '\r') {
        if (!longa) executar(linha);
        else Serial.println("Comando longo demais.");
        linha = "";
        longa = false;
      } else if (linha.length() < 40) linha += c;
      else longa = true;
    }
    if (!escutando) escutar();
    processarCaptura();
    if (aprendendo.controle) painel::atividade(bordas, captura.candidatos, false);
    painel::atualizar();
    processarNuvem();
    imprimirProximoRegistro();
    salvarEstimativas();
  }
  visor::atualizar();
  delay(1);
}
