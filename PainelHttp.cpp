#include <Arduino.h>
#include <esp_http_server.h>
#include <lwip/sockets.h>
#include "PainelHttp.h"
#include "Pagina.h"

namespace painel {
namespace {
httpd_handle_t servidor = nullptr;
struct Mensagem { uint32_t id; cJSON *dados; };
QueueHandle_t pedidos = nullptr, respostas = nullptr;

// Somente clientes da rede temporaria. O servidor do IDF escuta tambem na STA.
bool endereco(int fd, bool local) {
  sockaddr_storage a{};
  socklen_t n = sizeof(a);
  auto *sa = reinterpret_cast<sockaddr *>(&a);
  if ((local ? getsockname(fd, sa, &n) : getpeername(fd, sa, &n)) != 0) return false;
  uint32_t ip;
  if (a.ss_family == AF_INET) {
    ip = reinterpret_cast<sockaddr_in *>(&a)->sin_addr.s_addr;
  } else if (a.ss_family == AF_INET6) {
    const auto &v6 = reinterpret_cast<sockaddr_in6 *>(&a)->sin6_addr;
    static const uint8_t mapeado[12] = {0,0,0,0,0,0,0,0,0,0,255,255};
    if (memcmp(v6.s6_addr, mapeado, sizeof(mapeado))) return false;
    memcpy(&ip, &v6.s6_addr[12], 4);
  } else return false;
  ip = ntohl(ip);
  return local ? ip == 0xc0a80401 : (ip >> 8) == 0xc0a804;
}

esp_err_t aceitar(httpd_handle_t, int fd) {
  return endereco(fd, true) && endereco(fd, false) ? ESP_OK : ESP_FAIL;
}

esp_err_t atender(httpd_req_t *r) {
  char host[24], cabecalho[4];
  if (httpd_req_get_hdr_value_str(r, "Host", host, sizeof(host)) != ESP_OK ||
      (strcmp(host, "192.168.4.1") && strcmp(host, "192.168.4.1:80")))
    return httpd_resp_send_err(r, HTTPD_403_FORBIDDEN, "Acesso local");
  httpd_resp_set_hdr(r, "Cache-Control", "no-store");
  httpd_resp_set_hdr(r, "X-Frame-Options", "DENY");
  if (r->method == HTTP_GET) {
    httpd_resp_set_type(r, "text/html; charset=utf-8");
    return httpd_resp_send(r, PAGINA, sizeof(PAGINA) - 1);
  }
  // Um formulario de outro site nao pode incluir este cabecalho. Sem CORS.
  if (httpd_req_get_hdr_value_str(r, "X-Painel", cabecalho, sizeof(cabecalho)) != ESP_OK ||
      strcmp(cabecalho, "1") || !r->content_len || r->content_len > 512)
    return httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST, "Pedido invalido");
  char texto[513];
  size_t lidos = 0;
  while (lidos < r->content_len) {
    const int n = httpd_req_recv(r, texto + lidos, r->content_len - lidos);
    if (n <= 0) return ESP_FAIL;
    lidos += n;
  }
  texto[lidos] = 0;
  static uint32_t id = 0;
  Mensagem m{++id, cJSON_ParseWithOpts(texto, nullptr, true)};
  memset(texto, 0, sizeof(texto));
  if (!cJSON_IsObject(m.dados) || xQueueSend(pedidos, &m, 0) != pdTRUE) {
    cJSON_Delete(m.dados);
    return httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST, "Pedido invalido ou ocupado");
  }
  // A tarefa HTTP cuida dos sockets. So o loop altera radio, Wi-Fi e NVS.
  while (xQueueReceive(respostas, &m, pdMS_TO_TICKS(1500)) == pdTRUE) {
    if (m.id != id) { cJSON_Delete(m.dados); continue; }
    char *json = m.dados ? cJSON_PrintUnformatted(m.dados) : nullptr;
    cJSON_Delete(m.dados);
    if (!json) break;
    httpd_resp_set_type(r, "application/json");
    esp_err_t err = httpd_resp_sendstr(r, json);
    cJSON_free(json);
    return err;
  }
  return httpd_resp_send_err(r, HTTPD_500_INTERNAL_SERVER_ERROR, "Sem resposta");
}
}  // namespace

void atenderHttp() {
  Mensagem m;
  if (xQueueReceive(pedidos, &m, 0) == pdTRUE) {
    cJSON *retorno = processar(m.dados);
    cJSON_Delete(m.dados);
    m.dados = retorno;
    if (xQueueSend(respostas, &m, 0) != pdTRUE) cJSON_Delete(retorno);
  }
}

void fecharHttp() {
  if (servidor) httpd_stop(servidor);
  servidor = nullptr;
  for (QueueHandle_t fila : {pedidos, respostas}) {
    if (!fila) continue;
    Mensagem m;
    while (xQueueReceive(fila, &m, 0) == pdTRUE) cJSON_Delete(m.dados);
    vQueueDelete(fila);
  }
  pedidos = respostas = nullptr;
}

bool abrirHttp() {
  httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
  cfg.open_fn = aceitar;
  cfg.max_open_sockets = 3;
  cfg.lru_purge_enable = true;
  cfg.recv_wait_timeout = cfg.send_wait_timeout = 2;
  pedidos = xQueueCreate(1, sizeof(Mensagem));
  respostas = xQueueCreate(2, sizeof(Mensagem));
  httpd_uri_t index{}, api{};
  index.uri = "/";
  index.method = HTTP_GET;
  index.handler = atender;
  api.uri = "/api";
  api.method = HTTP_POST;
  api.handler = atender;
  if (!pedidos || !respostas || httpd_start(&servidor, &cfg) != ESP_OK ||
      httpd_register_uri_handler(servidor, &index) != ESP_OK ||
      httpd_register_uri_handler(servidor, &api) != ESP_OK) {
    fecharHttp();
    return false;
  }
  return true;
}
}  // namespace painel
