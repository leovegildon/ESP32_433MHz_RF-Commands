#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <time.h>
#include "Configuracao.h"
#include "Nuvem.h"
#include "Painel.h"
#include "PainelHttp.h"
#include "Visor.h"

namespace painel {
namespace {
constexpr int BOOT = 0;
Botao botao;
Preferences *nvs = nullptr;
char servidor[MAX_NTP + 1]{};
bool aberto = false, saindo = false, capturaWeb = false;
uint32_t abertoEm, sairEm;
uint16_t teclas[rf::CONTROLES]{};
rf::Tecla alvo{};
bool capturando = false, repetido = false;
uint32_t bordas = 0, candidatos = 0;
const char *resultado = "";
int redes = WIFI_SCAN_FAILED;
uint32_t consulta = 0;
bool buscando = false;
bool retomarSta = false;
enum class Etapa { Livre, EncerrarBLE, Testar, AguardarIP };
Etapa etapa = Etapa::Livre;
wifi_config_t anterior{}, nova{};
bool reconectar = true;
uint32_t inicioTeste;
const char *avisoWifi = "";

void limparTeste() {
  WiFi.setAutoReconnect(reconectar);
  memset(&nova, 0, sizeof(nova));
  memset(&anterior, 0, sizeof(anterior));
  etapa = Etapa::Livre;
}

void finalizarTeste(bool sucesso) {
  // A tentativa usou somente RAM. Grava a nova rede apos receber um IP.
  esp_wifi_disconnect();
  // Antes de ativar a flash, retire a rede de teste do cache do driver.
  if (etapa == Etapa::AguardarIP) esp_wifi_set_config(WIFI_IF_STA, &anterior);
  const bool flash = esp_wifi_set_storage(WIFI_STORAGE_FLASH) == ESP_OK;
  const bool salvo = sucesso && flash && esp_wifi_set_config(WIFI_IF_STA, &nova) == ESP_OK;
  if (!salvo) {
    esp_wifi_set_config(WIFI_IF_STA, &anterior);
    avisoWifi = sucesso ? "Erro ao salvar. Rede anterior mantida." :
                          "Falha na conexão. Configuração anterior mantida.";
  } else avisoWifi = "Rede testada e salva.";
  const bool conectar = salvo || anterior.sta.ssid[0];
  limparTeste();
  if (conectar) esp_wifi_connect();
}

void fimBusca() {
  buscando = false;
  if (retomarSta) {
    retomarSta = false;
    WiFi.setAutoReconnect(reconectar);
    if (WiFi.status() != WL_CONNECTED) esp_wifi_connect();
  }
}

void atualizarWifi(uint32_t agora) {
  if (buscando) {
    const int n = WiFi.scanComplete();
    if (n != WIFI_SCAN_RUNNING) {
      redes = n;
      fimBusca();
      ++consulta;
      avisoWifi = n < 0 ? "Busca indisponível. Tente novamente." :
                  n == 0 ? "Nenhuma rede encontrada." : "";
    }
  }
  if (etapa == Etapa::Livre) return;
  if (etapa == Etapa::EncerrarBLE) {
    if (!nuvem::emPareamento()) {
      etapa = Etapa::Testar;
    } else if (agora - inicioTeste >= 5000) {
      avisoWifi = "Pareamento em andamento. Tente novamente.";
      limparTeste();
    }
    return;
  }
  if (etapa == Etapa::Testar) {
    // Da tempo para a resposta HTTP sair antes de o AP trocar de canal.
    if (agora - inicioTeste < 500) return;
    WiFi.setAutoReconnect(false);
    esp_wifi_disconnect();
    if (esp_wifi_set_storage(WIFI_STORAGE_RAM) != ESP_OK ||
        esp_wifi_set_config(WIFI_IF_STA, &nova) != ESP_OK ||
        esp_wifi_connect() != ESP_OK) {
      finalizarTeste(false);
      return;
    }
    etapa = Etapa::AguardarIP;
    inicioTeste = agora;
  } else if (etapa == Etapa::AguardarIP) {
    if (agora - inicioTeste >= 800 && WiFi.status() == WL_CONNECTED &&
        WiFi.SSID() == String(reinterpret_cast<const char *>(nova.sta.ssid),
                             strnlen(reinterpret_cast<const char *>(nova.sta.ssid), 32)) &&
        uint32_t(WiFi.localIP())) finalizarTeste(true);
    else if (agora - inicioTeste >= 20000) finalizarTeste(false);
  }
}

void abrir() {
  char rede[16], senha[13];
  snprintf(rede, sizeof(rede), "RF433-%04X", unsigned(ESP.getEfuseMac() >> 32) & 0xffff);
  snprintf(senha, sizeof(senha), "%08lX%04X", (unsigned long)esp_random(), unsigned(esp_random() & 0xffff));
  const bool sta = WiFi.enableSTA(true);
  const bool ap = sta && esp_wifi_set_storage(WIFI_STORAGE_RAM) == ESP_OK &&
                  WiFi.softAP(rede, senha, 1, 0, 1);
  const bool flash = esp_wifi_set_storage(WIFI_STORAGE_FLASH) == ESP_OK;
  if (!ap || !flash || !abrirHttp()) {
    WiFi.enableAP(false);
    Serial.println("Falha ao iniciar o painel.");
    visor::mensagem("Configuracao", "Falha ao abrir painel");
    return;
  }
  aberto = true;
  saindo = false;
  abertoEm = millis();
  avisoWifi = "";
  redes = WIFI_SCAN_FAILED;
  visor::acesso(rede, senha);
  Serial.printf("Painel por 10 min | Rede %s | Senha %s | http://192.168.4.1\n", rede, senha);
}

void fechar() {
  fecharHttp();
  if (capturaWeb && capturando) pararCaptura();
  if (etapa == Etapa::AguardarIP) finalizarTeste(false);
  else if (etapa != Etapa::Livre) limparTeste();
  if (buscando) {
    esp_wifi_scan_stop();
    fimBusca();
  }
  WiFi.scanDelete();
  buscando = aberto = saindo = false;
  WiFi.enableAP(false);
  visor::acesso(nullptr, nullptr);
  if (!capturando) {
    visor::aguardar();
    if (nuvem::emPareamento()) nuvem::mostrarQR();
  }
  Serial.println("Painel encerrado.");
}

const char *texto(cJSON *p, const char *campo) {
  const char *s = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(p, campo));
  return s ? s : "";
}

int inteiro(cJSON *p, const char *campo) {
  auto *v = cJSON_GetObjectItemCaseSensitive(p, campo);
  return cJSON_IsNumber(v) && v->valueint == v->valuedouble ? v->valueint : -1;
}

bool confirmado(cJSON *p) {
  return cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(p, "confirmar"));
}

const char *executar(cJSON *p) {
  const char *acao = texto(p, "acao");
  if (!strcmp(acao, "estado")) return nullptr;
  if (saindo) return "Painel encerrando.";
  if (!strcmp(acao, "sair")) {
    saindo = true;
    sairEm = millis();
    return nullptr;
  }
  if (!strcmp(acao, "cancelar")) {
    if (!capturando || !capturaWeb) return "Nenhuma captura iniciada pelo painel.";
    pararCaptura();
    visor::aguardar();
    return nullptr;
  }
  if (capturando) return "Encerre a captura atual antes de continuar.";
  if (buscando || etapa != Etapa::Livre) return "Aguarde a operação de rede.";
  if (!strcmp(acao, "aprender") || !strcmp(acao, "monitor")) {
    rf::Tecla t{};
    if (!strcmp(acao, "aprender")) {
      t = {inteiro(p, "controle"), inteiro(p, "tecla")};
      if (t.controle < 1 || t.controle > rf::CONTROLES || t.numero < 1 || t.numero > rf::TECLAS)
        return "Controle ou tecla inválidos.";
      if ((teclas[t.controle - 1] & (1U << (t.numero - 1))) && !confirmado(p))
        return "Confirme a substituição da tecla.";
    }
    iniciarCaptura(t);
    capturaWeb = true;
    return nullptr;
  }
  if (!strcmp(acao, "ntp")) {
    const char *host = hostNtp(texto(p, "host"));
    if (!host) return "Informe um domínio ou IPv4, sem porta ou caminho.";
    if (strcmp(host, servidor)) {
      if (nvs->putString("ntp", host) != strlen(host)) return "Não foi possível salvar o servidor.";
      strcpy(servidor, host);
    }
    return nullptr;
  }
  if (!strcmp(acao, "buscar")) {
    redes = WIFI_SCAN_FAILED;
    // O driver recusa scans se estiver tentando reconectar a um AP ausente.
    if (!nuvem::emPareamento() && WiFi.status() != WL_CONNECTED) {
      wifi_config_t salva{};
      if (esp_wifi_get_config(WIFI_IF_STA, &salva) == ESP_OK && salva.sta.ssid[0]) {
        reconectar = WiFi.getAutoReconnect();
        retomarSta = true;
        WiFi.setAutoReconnect(false);
        esp_wifi_disconnect();
      }
    }
    buscando = WiFi.scanNetworks(true, false, false, 180) == WIFI_SCAN_RUNNING;
    if (!buscando) fimBusca();
    avisoWifi = "";
    return buscando ? nullptr : "Busca indisponível. Aguarde e tente novamente.";
  }
  if (!strcmp(acao, "wifi")) {
    const char *ssid = texto(p, "ssid"), *senha = texto(p, "senha");
    const size_t n = strlen(ssid), m = strlen(senha);
    if (!n || n > 32 || m > 63 || (m && m < 8)) return "Verifique o nome da rede e a senha.";
    if (!m && !cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(p, "aberta")))
      return "Confirme se a rede é aberta.";
    if (nuvem::emPareamento() && !confirmado(p)) return "Confirme a saída do pareamento BLE.";
    if (esp_wifi_get_config(WIFI_IF_STA, &anterior) != ESP_OK) return "Wi-Fi indisponível.";
    memcpy(nova.sta.ssid, ssid, n);
    memcpy(nova.sta.password, senha, m);
    nova.sta.threshold.authmode = m ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;
    nova.sta.pmf_cfg.capable = true;
    reconectar = WiFi.getAutoReconnect();
    inicioTeste = millis();
    etapa = nuvem::emPareamento() ? Etapa::EncerrarBLE : Etapa::Testar;
    if (etapa == Etapa::EncerrarBLE) nuvem::encerrarPareamento();
    avisoWifi = "Testando a rede por até 20 s. Se perder a conexão, volte à rede RF433.";
    return nullptr;
  }
  return "Ação desconhecida.";
}

void listarRedes(cJSON *r) {
  cJSON *lista = cJSON_AddArrayToObject(r, "redes");
  if (!lista) return;
  // O driver ordena por intensidade. Evita duplicar as redes de repetidores.
  for (int i = 0; i < redes && cJSON_GetArraySize(lista) < 16; ++i) {
    const String ssid = WiFi.SSID(i);
    if (!ssid.length()) continue;
    bool existe = false;
    for (auto *rede = lista->child; rede; rede = rede->next)
      if (ssid == texto(rede, "ssid")) existe = true;
    if (existe) continue;
    cJSON *item = cJSON_CreateObject();
    if (!item) break;
    cJSON_AddItemToArray(lista, item);
    cJSON_AddStringToObject(item, "ssid", ssid.c_str());
    cJSON_AddNumberToObject(item, "sinal", WiFi.RSSI(i));
    cJSON_AddNumberToObject(item, "canal", WiFi.channel(i));
    cJSON_AddBoolToObject(item, "aberta", WiFi.encryptionType(i) == WIFI_AUTH_OPEN);
  }
}
}  // namespace

cJSON *processar(cJSON *pedido) {
  cJSON *r = cJSON_CreateObject();
  if (!r) return nullptr;
  const char *erro = executar(pedido);
  if (erro) cJSON_AddStringToObject(r, "erro", erro);
  const bool wifi = WiFi.status() == WL_CONNECTED;
  const uint32_t decorrido = millis() - abertoEm;
  cJSON_AddNumberToObject(r, "restante", decorrido < DURACAO_MS ? (DURACAO_MS - decorrido + 999) / 1000 : 0);
  cJSON_AddStringToObject(r, "ssid", wifi ? WiFi.SSID().c_str() : "");
  cJSON_AddStringToObject(r, "ip", wifi ? WiFi.localIP().toString().c_str() : "");
  cJSON_AddBoolToObject(r, "mqtt", nuvem::conectada());
  cJSON_AddStringToObject(r, "vinculo", nuvem::vinculo());
  cJSON_AddBoolToObject(r, "ble", nuvem::emPareamento());
  cJSON_AddStringToObject(r, "ntp", servidor);
  char data[22] = "";
  const time_t agora = time(nullptr);
  struct tm local{};
  if (agora >= 1704067200 && localtime_r(&agora, &local))
    strftime(data, sizeof(data), "%d/%m/%Y %H:%M:%S", &local);
  cJSON_AddStringToObject(r, "hora", data);
  cJSON *slots = cJSON_AddArrayToObject(r, "teclas");
  for (auto mapa : teclas) cJSON_AddItemToArray(slots, cJSON_CreateNumber(mapa));
  cJSON_AddStringToObject(r, "modo", !capturando ? "livre" : alvo.controle ? "aprender" : "monitor");
  cJSON_AddNumberToObject(r, "controle", alvo.controle);
  cJSON_AddNumberToObject(r, "tecla", alvo.numero);
  cJSON_AddBoolToObject(r, "web", capturaWeb);
  cJSON_AddNumberToObject(r, "bordas", bordas);
  cJSON_AddNumberToObject(r, "candidatos", candidatos);
  cJSON_AddBoolToObject(r, "repetido", repetido);
  cJSON_AddStringToObject(r, "resultado", resultado);
  cJSON_AddStringToObject(r, "aviso", avisoWifi);
  cJSON_AddBoolToObject(r, "buscando", buscando);
  cJSON_AddBoolToObject(r, "testando", etapa != Etapa::Livre);
  cJSON_AddNumberToObject(r, "consulta", consulta);
  if (!buscando && redes >= 0 && inteiro(pedido, "consulta") != int(consulta)) listarRedes(r);
  return r;
}

void iniciar(Preferences &memoria) {
  pinMode(BOOT, INPUT_PULLUP);
  nvs = &memoria;
  if (nvs->isKey("ntp")) nvs->getString("ntp", servidor, sizeof(servidor));
  if (!hostNtp(servidor)) strcpy(servidor, NTP_PADRAO);
}

void atualizar() {
  const uint32_t agora = millis();
  if (botao.atualizar(digitalRead(BOOT) == LOW, agora)) {
    if (aberto) fechar();
    else if (!capturando) { abrir(); return; }
    else Serial.println("Encerre a captura antes de abrir o painel.");
  }
  if (aberto) {
    if (agora - abertoEm >= DURACAO_MS || (saindo && agora - sairEm >= 400)) fechar();
    else {
      atualizarWifi(agora);
      atenderHttp();
    }
  }
  nuvem::atualizarRelogio(servidor);
}

void gravada(rf::Tecla t) { teclas[t.controle - 1] |= 1U << (t.numero - 1); }
void inicioCaptura(rf::Tecla t) {
  capturando = true;
  capturaWeb = false;
  alvo = t;
  resultado = "";
  atividade(0, 0, false);
}
void fimCaptura(const char *mensagem) {
  capturando = capturaWeb = false;
  resultado = mensagem;
}
void atividade(uint32_t b, uint32_t c, bool repetiu) {
  bordas = b;
  candidatos = c;
  repetido = repetiu;
}
}  // namespace painel
