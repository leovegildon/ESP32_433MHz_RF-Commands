#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <WiFi.h>
#include <stdarg.h>
#include <time.h>
#include "Visor.h"

namespace visor {
namespace {
constexpr int PIN_SDA = 21, PIN_SCL = 22;
constexpr int LARGURA = 128, ALTURA = 32;
constexpr int COLUNAS = LARGURA / 6;
constexpr uint32_t TEMPO_RESULTADO_MS = 5000;
constexpr uint32_t INTERVALO_SINAL_MS = 1000;
constexpr time_t INICIO_2024 = 1704067200;  // Descarta a hora inicial do ESP32 sem sincronizacao.
Adafruit_SSD1306 oled(LARGURA, ALTURA, &Wire, -1);

// Uma unica tela pendente. Os callbacks do Wi-Fi nunca acessam o barramento.
enum class Modo { Espera, Temporaria, Fixa, Pareamento };
struct Tela {
  char titulo[15];
  char texto[3 * (COLUNAS + 1)];
  Modo modo;
};
QueueHandle_t pendente = nullptr;
Tela atual{};
Tela acessoWeb{};
uint32_t ultimaAtualizacao = 0;
uint32_t exibidaDesde = 0, ultimaLeitura = 0;
bool conectado = false;
int sinal = 0;
time_t segundoExibido = 0;

bool detectar(uint8_t endereco) {
  Wire.beginTransmission(endereco);
  return Wire.endTransmission() == 0;
}

int barras(int dbm) {
  if (dbm >= 0) return 0;
  if (dbm >= -55) return 4;
  if (dbm >= -67) return 3;
  if (dbm >= -75) return 2;
  return 1;
}

void centralizar(const char *linha, int y) {
  oled.setCursor((LARGURA - 6 * int(strlen(linha))) / 2, y);
  oled.print(linha);
}

void desenhar() {
  const bool web = acessoWeb.titulo[0] && (atual.modo == Modo::Espera || atual.modo == Modo::Pareamento);
  const Tela &tela = web ? acessoWeb : atual;
  const bool espera = tela.modo == Modo::Espera;
  oled.clearDisplay();
  oled.fillRect(0, 0, LARGURA, 8, SSD1306_WHITE);
  oled.setTextColor(SSD1306_BLACK);
  oled.setCursor(1, 0);
  oled.print(espera ? "RF 433 MHz" : tela.titulo);
  oled.setCursor(87, 0);
  oled.print(conectado ? "WiFi" : "WiFi -");
  if (conectado) {
    const int nivel = barras(sinal);
    for (int i = 0; i < 4; ++i) {
      const int altura = i < nivel ? 2 + i * 2 : 1;
      oled.fillRect(113 + 4 * i, 8 - altura, 3, altura, SSD1306_BLACK);
    }
  }
  oled.setTextColor(SSD1306_WHITE);
  if (espera) {
    centralizar("Aguardando Comando.", 11);
    char dataHora[COLUNAS + 1];
    struct tm local{};
    if (segundoExibido && localtime_r(&segundoExibido, &local) &&
        strftime(dataHora, sizeof(dataHora), "%d/%m/%Y %H:%M:%S", &local)) {
      centralizar(dataHora, 23);
    } else {
      centralizar(conectado ? "Sincronizando NTP..." : "Aguardando WiFi...", 23);
    }
    oled.display();
    return;
  }
  const char *p = tela.texto;
  for (int y = 8; y < ALTURA && *p; y += 8) {
    oled.setCursor(1, y);
    int x = 0;
    while (*p && *p != '\n') {
      if (x++ < COLUNAS) oled.write(*p);
      ++p;
    }
    if (*p) ++p;
  }
  oled.display();
}
void publicar(Modo modo, const char *titulo, const char *formato, va_list args) {
  if (!pendente) return;
  Tela tela{};
  tela.modo = modo;
  snprintf(tela.titulo, sizeof(tela.titulo), "%s", titulo);
  vsnprintf(tela.texto, sizeof(tela.texto), formato, args);
  xQueueOverwrite(pendente, &tela);
}
}  // namespace

void iniciar() {
  if (!Wire.begin(PIN_SDA, PIN_SCL)) {
    Serial.println("OLED: falha ao iniciar I2C.");
    return;
  }
  const uint8_t endereco = detectar(0x3C) ? 0x3C : detectar(0x3D) ? 0x3D : 0;
  if (!endereco) {
    Serial.println("OLED ausente. Confira SDA 21 e SCL 22. Serial e RF disponiveis.");
    return;
  }
  if (!oled.begin(SSD1306_SWITCHCAPVCC, endereco, false, false) ||
      !(pendente = xQueueCreate(1, sizeof(Tela)))) {
    Serial.println("OLED: falha de inicializacao.");
    return;
  }
  oled.setTextSize(1);
  oled.setTextWrap(false);
  Serial.printf("OLED SSD1306 128x32 I2C 0x%02X\n", endereco);
  fixa("RF 433 MHz", "Iniciando ESP32\n3 controles\n33 teclas");
  xQueueReceive(pendente, &atual, 0);
  desenhar();
}

void aguardar() {
  if (!pendente) return;
  const Tela espera{};
  xQueueOverwrite(pendente, &espera);
}

void acesso(const char *rede, const char *senha) {
  acessoWeb = Tela{};
  if (rede) {
    acessoWeb.modo = Modo::Fixa;
    strcpy(acessoWeb.titulo, "Configurar");
    snprintf(acessoWeb.texto, sizeof(acessoWeb.texto), "Rede %s\nSenha %s\nhttp://192.168.4.1", rede, senha);
  }
  if (pendente && atual.modo != Modo::Fixa) aguardar();
}

void pareamento(const char *servico) {
  if (!pendente) return;
  Tela tela{"RainMaker BLE", "", Modo::Pareamento};
  snprintf(tela.texto, sizeof(tela.texto), "Parear pelo celular\nQR Code no serial\n%s", servico);
  xQueueOverwrite(pendente, &tela);
}

void fixa(const char *titulo, const char *formato, ...) {
  va_list args;
  va_start(args, formato);
  publicar(Modo::Fixa, titulo, formato, args);
  va_end(args);
}

void mensagem(const char *titulo, const char *formato, ...) {
  va_list args;
  va_start(args, formato);
  publicar(Modo::Temporaria, titulo, formato, args);
  va_end(args);
}

void comando(const char *origem, rf::Tecla tecla, const rf::Estado &e) {
  mensagem(origem, "%-13s Tec. %d\n%s\nLuz %s  %s %d", tecla.nome(),
           tecla.numero, rf::nomeTecla(tecla.numero), e.luz ? "ON" : "OFF",
           e.exaustor ? "Exaust" : "Vent", e.velocidade);
}

void resumo(const rf::Estado *estados) {
  char linhas[rf::CONTROLES][COLUNAS + 1];
  for (int i = 0; i < rf::CONTROLES; ++i) {
    const rf::Estado &e = estados[i];
    snprintf(linhas[i], sizeof(linhas[i]), "%-13s %-3s %c%d", rf::nomeControle(i + 1),
             e.luz ? "ON" : "OFF", e.exaustor ? 'E' : 'V', e.velocidade);
  }
  mensagem("Estimativa", "%s\n%s\n%s", linhas[0], linhas[1], linhas[2]);
}

void atualizar() {
  const uint32_t agora = millis();
  if (!pendente || agora - ultimaAtualizacao < 100) return;
  ultimaAtualizacao = agora;
  bool mudou = xQueueReceive(pendente, &atual, 0) == pdTRUE;
  // Apenas uma mensagem nova reinicia o prazo.
  if (mudou) exibidaDesde = agora;
  const bool wifi = WiFi.status() == WL_CONNECTED;
  if (wifi != conectado || (wifi && agora - ultimaLeitura >= INTERVALO_SINAL_MS)) {
    const int leitura = wifi ? WiFi.RSSI() : 0;
    mudou = mudou || wifi != conectado || barras(leitura) != barras(sinal);
    conectado = wifi;
    sinal = leitura;
    ultimaLeitura = agora;
  }
  if ((atual.modo == Modo::Temporaria && agora - exibidaDesde >= TEMPO_RESULTADO_MS) ||
      (atual.modo == Modo::Pareamento && conectado)) {
    atual = Tela{};
    mudou = true;
  }
  if (atual.modo == Modo::Espera && !acessoWeb.titulo[0]) {
    const time_t utc = time(nullptr);
    const time_t segundo = utc >= INICIO_2024 ? utc : 0;
    mudou = mudou || segundo != segundoExibido;
    segundoExibido = segundo;
  }
  if (mudou) desenhar();
}
}  // namespace visor
