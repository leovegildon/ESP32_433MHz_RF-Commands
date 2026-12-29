#pragma once
#include <stdint.h>
#include <string.h>

namespace painel {
constexpr uint32_t DURACAO_MS = 600000;
constexpr uint32_t PRESSIONAR_MS = 3000;
constexpr size_t MAX_NTP = 128;
constexpr const char *NTP_PADRAO = "br.pool.ntp.org";

class Botao {
  bool pressionado = false, acionado = false;
  uint32_t desde = 0, ultimoBaixo = 0;
 public:
  bool atualizar(bool baixo, uint32_t agora) {
    if (!baixo) {
      if (agora - ultimoBaixo >= 40) pressionado = acionado = false;
      return false;
    }
    ultimoBaixo = agora;
    if (!pressionado) {
      pressionado = true;
      desde = agora;
    }
    if (acionado || agora - desde < PRESSIONAR_MS) return false;
    acionado = true;
    return true;
  }
};

// O cliente SNTP recebe somente o nome do host ou IPv4, sem porta ou caminho.
inline const char *hostNtp(const char *s) {
  if (!s) return nullptr;
  if (!strncmp(s, "ntp://", 6)) s += 6;
  const size_t n = strlen(s);
  if (!n || n > MAX_NTP) return nullptr;
  bool numerico = true;
  for (size_t i = 0; i < n; ++i) {
    if ((s[i] < '0' || s[i] > '9') && s[i] != '.') numerico = false;
  }
  int parte = 0, pontos = 0, octeto = 0;
  for (size_t i = 0; i < n; ++i) {
    const char c = s[i];
    if (c == '.') {
      if (!parte || s[i - 1] == '-') return nullptr;
      ++pontos;
      parte = octeto = 0;
      continue;
    }
    if (numerico) {
      if (parte && !octeto) return nullptr;
      octeto = 10 * octeto + (c - '0');
      if (octeto > 255) return nullptr;
    } else if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                 (c >= '0' && c <= '9') || (parte && c == '-'))) return nullptr;
    if (++parte > 63) return nullptr;
  }
  if (!parte || s[n - 1] == '-' || (numerico && pontos != 3)) return nullptr;
  return s;
}
}  // namespace painel
