#include <Arduino.h>
#include <RMaker.h>
#include <esp_rmaker_mqtt.h>
#include <esp_rmaker_user_mapping.h>
#include <WiFi.h>
#include <WiFiProv.h>
#include <esp_partition.h>
#include <qrcode.h>
#include <time.h>
#include "Nuvem.h"
#include "Configuracao.h"
#include "Visor.h"

namespace nuvem {
namespace {
struct Grupo {
  int controle;
  esp_rmaker_param_t *motor, *velocidade, *direcao, *luz, *geral, *ajusteLuz;
};
Grupo grupos[rf::CONTROLES]{};
QueueHandle_t pedidos = nullptr;
bool iniciado = false;
volatile bool pareando = false;
char servico[20], codigo[17];
constexpr wifi_prov_security_t segurancaBLE = WIFI_PROV_SECURITY_1;
constexpr const char *FUSO_HORARIO = "BRT3";  // Salvador, UTC-3 no formato POSIX.

// A tarefa MQTT apenas enfileira. Serial, RX, memoria e TX ficam no loop.
esp_err_t receber(const esp_rmaker_device_t *, const esp_rmaker_param_t *param,
                  esp_rmaker_param_val_t valor, void *priv, esp_rmaker_write_ctx_t *ctx) {
  if (ctx && ctx->src == ESP_RMAKER_REQ_SRC_INIT) return ESP_OK;
  const Grupo &g = *static_cast<Grupo *>(priv);
  rf::Pedido p{g.controle, rf::MOTOR, 0};
  if (param == g.velocidade || param == g.direcao) {
    if (valor.type != RMAKER_VAL_TYPE_INTEGER) return ESP_ERR_INVALID_ARG;
    p.funcao = param == g.velocidade ? rf::VELOCIDADE : rf::DIRECAO;
    p.valor = valor.val.i;
  } else if (param == g.ajusteLuz) {
    if (valor.type != RMAKER_VAL_TYPE_BOOLEAN) return ESP_ERR_INVALID_ARG;
    p.funcao = rf::AJUSTE_LUZ;
    p.valor = valor.val.b;
  } else if (param == g.motor || param == g.luz || param == g.geral) {
    if (valor.type != RMAKER_VAL_TYPE_BOOLEAN) return ESP_ERR_INVALID_ARG;
    p.funcao = param == g.motor ? rf::MOTOR : (param == g.luz ? rf::LUZ : rf::GERAL);
    p.valor = valor.val.b;
  } else {
    // Alterar o nome do dispositivo nunca deve acionar o radio.
    return esp_rmaker_param_update_and_report(param, valor);
  }
  if (xQueueSend(pedidos, &p, 0) == pdTRUE) return ESP_OK;
  Serial.println("Fila RainMaker cheia. Pedido descartado.");
  visor::mensagem("RainMaker", "Fila cheia\nPedido descartado");
  return ESP_ERR_NO_MEM;
}

esp_rmaker_device_t *criar(esp_rmaker_node_t *no, Grupo &g, const char *prefixo,
                           const char *tipo, esp_rmaker_param_t *&power, bool ligado) {
  char nome[32];
  snprintf(nome, sizeof(nome), "%s %d", prefixo, g.controle);
  auto *d = esp_rmaker_device_create(nome, tipo, &g);
  auto *nomeParam = esp_rmaker_name_param_create(ESP_RMAKER_DEF_NAME_PARAM, nome);
  power = esp_rmaker_param_create(ESP_RMAKER_DEF_POWER_NAME, ESP_RMAKER_PARAM_POWER,
                                 esp_rmaker_bool(ligado), PROP_FLAG_READ | PROP_FLAG_WRITE);
  if (!d || !nomeParam || !power ||
      esp_rmaker_param_add_ui_type(power, ESP_RMAKER_UI_TOGGLE) != ESP_OK ||
      esp_rmaker_device_add_param(d, nomeParam) != ESP_OK ||
      esp_rmaker_device_add_param(d, power) != ESP_OK ||
      esp_rmaker_device_assign_primary_param(d, power) != ESP_OK ||
      esp_rmaker_device_add_cb(d, receber, nullptr) != ESP_OK ||
      esp_rmaker_node_add_device(no, d) != ESP_OK) return nullptr;
  return d;
}

bool configurar(esp_rmaker_node_t *no, Grupo &g, const rf::Estado &e) {
  auto *fan = criar(no, g, "Ventilador", ESP_RMAKER_DEVICE_FAN, g.motor, e.velocidade > 0);
  auto *luz = criar(no, g, "Luz", ESP_RMAKER_DEVICE_LIGHTBULB, g.luz, e.luz);
  if (!fan || !luz) return false;
  g.ajusteLuz = esp_rmaker_param_create("Ajuste sem RF", "rf.param.ajuste-luz",
                                       esp_rmaker_bool(e.luz), PROP_FLAG_READ | PROP_FLAG_WRITE);
  if (!g.ajusteLuz ||
      esp_rmaker_param_add_ui_type(g.ajusteLuz, ESP_RMAKER_UI_TOGGLE) != ESP_OK ||
      esp_rmaker_device_add_param(luz, g.ajusteLuz) != ESP_OK) return false;
  g.velocidade = esp_rmaker_param_create(ESP_RMAKER_DEF_SPEED_NAME, ESP_RMAKER_PARAM_SPEED,
                                        esp_rmaker_int(e.velocidade), PROP_FLAG_READ | PROP_FLAG_WRITE);
  g.direcao = esp_rmaker_direction_param_create(ESP_RMAKER_DEF_DIRECTION_NAME, e.exaustor ? 1 : 0);
  return g.velocidade && g.direcao &&
         esp_rmaker_param_add_bounds(g.velocidade, esp_rmaker_int(0), esp_rmaker_int(6),
                                     esp_rmaker_int(1)) == ESP_OK &&
         esp_rmaker_param_add_ui_type(g.velocidade, ESP_RMAKER_UI_SLIDER) == ESP_OK &&
         esp_rmaker_device_add_param(fan, g.velocidade) == ESP_OK &&
         esp_rmaker_device_add_param(fan, g.direcao) == ESP_OK &&
         criar(no, g, "Geral", ESP_RMAKER_DEVICE_SWITCH, g.geral, false);
}

void evento(arduino_event_t *ev) {
  switch (ev->event_id) {
    case ARDUINO_EVENT_PROV_INIT: wifi_prov_mgr_disable_auto_stop(10000); break;
    case ARDUINO_EVENT_PROV_START:
      pareando = true;
      mostrarQR();
      break;
    case ARDUINO_EVENT_PROV_CRED_SUCCESS:
      pareando = false;
      wifi_prov_mgr_stop_provisioning();
      break;
    case ARDUINO_EVENT_PROV_END: pareando = false; break;
    case ARDUINO_EVENT_WIFI_STA_GOT_IP: Serial.println("Wi-Fi conectado."); break;
    default: break;
  }
}
}  // namespace

bool iniciar(const rf::Estado *estados) {
  if (!esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_NVS, "fctry")) {
    Serial.println("Selecione Partition Scheme > RainMaker e grave novamente.");
    return false;
  }
  pedidos = xQueueCreate(12, sizeof(rf::Pedido));
  RMaker.setTimeSync(false);  // O loop configura o SNTP sem atrasar a nuvem.
  Node no = RMaker.initNode("Ventiladores RF");
  if (!pedidos || !no.getNodeHandle()) return false;
  for (int i = 0; i < rf::CONTROLES; ++i) {
    grupos[i].controle = i + 1;
    if (!configurar(no.getNodeHandle(), grupos[i], estados[i])) return false;
  }
  if (RMaker.start() != ESP_OK) return false;
  const uint64_t mac = ESP.getEfuseMac();
  snprintf(servico, sizeof(servico), "PROV_%02X%02X%02X",
           unsigned((mac >> 24) & 255), unsigned((mac >> 32) & 255), unsigned((mac >> 40) & 255));
  snprintf(codigo, sizeof(codigo), "%08lX%08lX", (unsigned long)esp_random(), (unsigned long)esp_random());
  WiFi.onEvent(evento);
  WiFiProv.beginProvision(WIFI_PROV_SCHEME_BLE, WIFI_PROV_SCHEME_HANDLER_FREE_BTDM,
                          segurancaBLE, codigo, servico);
  iniciado = true;
  return true;
}

bool emPareamento() { return pareando; }

void encerrarPareamento() {
  if (pareando) wifi_prov_mgr_stop_provisioning();
}

bool conectada() {
  return iniciado && esp_rmaker_is_mqtt_connected();
}

const char *vinculo() {
  if (!iniciado) return "Indisponível";
  if (pareando) return "Pareamento BLE";
  switch (esp_rmaker_user_node_mapping_get_state()) {
    case ESP_RMAKER_USER_MAPPING_DONE: return "Vinculado";
    case ESP_RMAKER_USER_MAPPING_STARTED:
    case ESP_RMAKER_USER_MAPPING_REQ_SENT: return "Em andamento";
    default: return "Não confirmado";
  }
}

void atualizarRelogio(const char *servidor) {
  // O SNTP guarda o ponteiro. So alteramos o buffer que nao esta em uso.
  static char hosts[2][painel::MAX_NTP + 1]{};
  static int ativo = 0;
  static bool online = false;
  if (WiFi.status() != WL_CONNECTED) {
    online = false;
  } else if (!online || strcmp(hosts[ativo], servidor)) {
    ativo ^= 1;
    strcpy(hosts[ativo], servidor);
    configTzTime(FUSO_HORARIO, hosts[ativo], "pool.ntp.org");
    online = true;
    Serial.printf("Sincronizando relogio via NTP com %s.\n", servidor);
  }
}

void mostrarQR() {
  if (!pareando) {
    Serial.println("Provisionamento BLE inativo.");
    visor::mensagem("RainMaker", "Pareamento inativo");
    return;
  }
  // O printQR do Arduino-ESP32 2.0.14 omite "security". "ver" identifica
  // a versao do formato do QR, nao a seguranca da sessao de provisionamento.
  char dados[160];
  const int n = snprintf(dados, sizeof(dados),
      "{\"ver\":\"v1\",\"name\":\"%s\",\"pop\":\"%s\",\"transport\":\"ble\",\"security\":%d}",
      servico, codigo, int(segurancaBLE));
  if (n < 0 || size_t(n) >= sizeof(dados)) {
    Serial.println("Erro ao montar o QR Code.");
    return;
  }
  Serial.printf("RainMaker BLE | %s | Security %d | Escaneie este novo QR Code.\n",
                servico, int(segurancaBLE));
  visor::pareamento(servico);
  if (qrcode_display(dados) != ESP_OK) Serial.println("Falha ao exibir QR. Use o link abaixo.");
  Serial.printf("Link privado de pareamento (nao compartilhe):\n%s?data=%s\n", QRCODE_BASE_URL, dados);
}

void redefinirWiFi() {
  if (iniciado) {
    visor::mensagem("Wi-Fi", "Redefinindo rede\nReiniciando...");
    RMakerWiFiReset(2);
  }
}

bool proximo(rf::Pedido &pedido) {
  return iniciado && xQueueReceive(pedidos, &pedido, 0) == pdTRUE;
}

void informar(int controle, const rf::Estado &e) {
  if (!iniciado) return;
  const Grupo &g = grupos[controle - 1];
  esp_rmaker_param_update(g.motor, esp_rmaker_bool(e.velocidade > 0));
  esp_rmaker_param_update(g.velocidade, esp_rmaker_int(e.velocidade));
  esp_rmaker_param_update(g.direcao, esp_rmaker_int(e.exaustor ? 1 : 0));
  esp_rmaker_param_update(g.luz, esp_rmaker_bool(e.luz));
  esp_rmaker_param_update(g.ajusteLuz, esp_rmaker_bool(e.luz));
  // A chave Geral funciona como botao momentaneo para o OFF ALL.
  esp_rmaker_param_update_and_report(g.geral, esp_rmaker_bool(false));
}
}  // namespace nuvem
