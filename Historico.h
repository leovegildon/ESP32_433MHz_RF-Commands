#pragma once
#include "Funcoes.h"

namespace rf {
struct Registro {
  uint32_t segundos;
  const char *origem;  // Texto constante do firmware.
  Tecla tecla;         // Numero zero identifica ajuste sem RF.
  Estado estado;
};

class Historico {
 public:
  static constexpr uint32_t CAPACIDADE = 30;

  const Registro &adicionar(uint32_t segundos, const char *origem, Tecla tecla, const Estado &e) {
    Registro &r = eventos[total++ % CAPACIDADE];
    r = {segundos, origem, tecla, e};
    return r;
  }

  uint32_t inicio() const { return total > CAPACIDADE ? total - CAPACIDADE : 0; }
  uint32_t fim() const { return total; }

  const Registro *consultar(uint32_t indice, int controle = 0) const {
    if (indice < inicio() || indice >= fim()) return nullptr;
    const Registro &r = eventos[indice % CAPACIDADE];
    return !controle || r.tecla.controle == controle ? &r : nullptr;
  }

 private:
  Registro eventos[CAPACIDADE]{};
  uint32_t total = 0;
};

// Uma unica chave NVS. Versao no byte superior e um byte por ventilador.
static_assert(CONTROLES == 3, "Rever o formato das estimativas");
constexpr uint32_t VERSAO_ESTADOS = 0x01000000U;

inline uint32_t codificarEstados(const Estado *estados) {
  uint32_t valor = VERSAO_ESTADOS;
  for (int i = 0; i < CONTROLES; ++i) {
    const Estado &e = estados[i];
    const uint32_t dados = (e.ultima << 5) | (e.velocidade << 2) |
                           (e.exaustor ? 2 : 0) | (e.luz ? 1 : 0);
    valor |= dados << (8 * i);
  }
  return valor;
}

inline bool restaurarEstados(uint32_t valor, Estado *estados) {
  if ((valor & 0xff000000U) != VERSAO_ESTADOS) return false;
  Estado copia[CONTROLES];
  for (int i = 0; i < CONTROLES; ++i) {
    const uint8_t dados = uint8_t(valor >> (8 * i));
    Estado &e = copia[i];
    e.luz = dados & 1;
    e.exaustor = dados & 2;
    e.velocidade = (dados >> 2) & 7;
    e.ultima = dados >> 5;
    if (e.ultima < 1 || e.ultima > 6 || (e.velocidade && e.velocidade != e.ultima)) return false;
  }
  for (int i = 0; i < CONTROLES; ++i) estados[i] = copia[i];
  return true;
}
}  // namespace rf
