#pragma once

#include <stdint.h>

namespace rf {
constexpr uint16_t MIN_US = 80;
constexpr uint16_t PAUSA_US = 3500;
constexpr uint16_t MAX_US = 32767;  // 15 bits do RMT, com passo de 1 us
constexpr uint16_t MIN_PULSOS = 16;
constexpr uint16_t MAX_PULSOS = 256;
constexpr uint16_t PULSOS_VENTILADOR = 32 * 2 + 2;  // 32 pares, alto final e pausa
constexpr uint32_t JANELA_VENTILADOR_US = 1000000;

inline bool temposProximos(int a, int b) {
  const int diferenca = a > b ? a - b : b - a;
  // Margem de 25% da media, com um minimo de 60 us.
  return diferenca <= 60 || 8 * diferenca <= a + b;
}

inline bool curto(int us) { return us >= 180 && us <= 430; }
inline bool longo(int us) { return us >= 550 && us <= 850; }

// Perfil observado no ventilador. Cada par de dados dura cerca de 1 ms.
inline int simbolo(int alto, int baixo) {
  if (alto + baixo < 850 || alto + baixo > 1150) return -1;
  if (curto(alto) && longo(baixo)) return 0;
  if (longo(alto) && curto(baixo)) return 1;
  return -1;
}

// Compara os 32 simbolos e as pausas. O ultimo alto e tratado separadamente.
inline bool mesmosDados(const uint16_t *a, const uint16_t *b) {
  const int fim = PULSOS_VENTILADOR - 2;
  if (!temposProximos(a[fim + 1], b[fim + 1])) return false;
  for (int i = 0; i < fim; i += 2) {
    const int valor = simbolo(a[i], a[i + 1]);
    if (valor < 0 || valor != simbolo(b[i], b[i + 1])) return false;
  }
  return true;
}

inline bool finaisDistintos(const uint16_t *a, const uint16_t *b) {
  const int fim = PULSOS_VENTILADOR - 2;
  return (curto(a[fim]) && longo(b[fim])) || (longo(a[fim]) && curto(b[fim]));
}

// Pares alto/baixo. Um registro pode conter dois quadros do ventilador.
struct Quadro {
  uint16_t us[MAX_PULSOS];
  uint16_t tamanho = 0;

  bool duplo() const {
    return tamanho == 2 * PULSOS_VENTILADOR && us[PULSOS_VENTILADOR - 1] >= PAUSA_US;
  }

  uint16_t pulsosPorQuadro() const {
    return duplo() ? PULSOS_VENTILADOR : tamanho;
  }

  const uint16_t *pulsosDaRepeticao(int r) const {
    return us + (duplo() && r % 2 ? PULSOS_VENTILADOR : 0);
  }

  bool valido() const {
    if (tamanho < MIN_PULSOS || tamanho > MAX_PULSOS || tamanho % 2) return false;
    const bool dois = duplo();
    for (uint16_t i = 0; i < tamanho; ++i) {
      if (us[i] < MIN_US || us[i] > MAX_US) return false;
      const bool fim = i == tamanho - 1 || (dois && i == PULSOS_VENTILADOR - 1);
      if (i % 2 && (us[i] >= PAUSA_US) != fim) return false;
    }
    return !dois || (finaisDistintos(us, us + PULSOS_VENTILADOR) &&
                     mesmosDados(us, us + PULSOS_VENTILADOR));
  }

  bool perfilVentilador() const {
    if (tamanho != PULSOS_VENTILADOR || us[tamanho - 1] < PAUSA_US) return false;
    for (int i = 0; i < tamanho - 2; i += 2) {
      if (simbolo(us[i], us[i + 1]) < 0) return false;
    }
    return curto(us[tamanho - 2]) || longo(us[tamanho - 2]);
  }

  // Indice a partir de 1. So compara duracoes de quadros de mesmo tamanho.
  uint16_t primeiraDiferenca(const Quadro &outro) const {
    if (tamanho != outro.tamanho) return 0;
    for (uint16_t i = 0; i < tamanho; ++i) {
      if (!temposProximos(us[i], outro.us[i])) return i + 1;
    }
    return 0;
  }
};

// Um exemplo por intervalo, priorizando comparacoes entre quadros de 66 pulsos.
struct Diagnostico {
  uint32_t compativeis = 0, comparacoes = 0;
  uint16_t anterior = 0, atual = 0, pausa = 0;
  uint16_t posicao = 0, antes = 0, depois = 0;
  int prioridade = 0;

  void observar(const Quadro &a, const Quadro &b, uint16_t diferenca) {
    if (b.perfilVentilador()) ++compativeis;
    if (a.tamanho) ++comparacoes;
    const int peso = (a.tamanho ? 4 : 0) + (b.tamanho == PULSOS_VENTILADOR ? 2 : 0) +
                     (a.tamanho == b.tamanho ? 1 : 0);
    if (atual && peso < prioridade) return;
    prioridade = peso;
    anterior = a.tamanho;
    atual = b.tamanho;
    pausa = b.us[atual - 1];
    posicao = diferenca;
    if (posicao) {
      antes = a.us[posicao - 1];
      depois = b.us[posicao - 1];
    }
  }
};

class Captura {
  Quadro atual{}, anterior{};
  Quadro ultimoVentilador{};
  uint32_t restanteUs = 0;
  bool sincronizada = false;

 public:
  uint32_t candidatos = 0;

  // Recebe o nivel que acabou de terminar e sua duracao.
  bool adicionar(bool alto, uint32_t us, Quadro &resultado, Diagnostico *diag = nullptr) {
    // Conta o tempo real dos pulsos, inclusive os descartados como ruido.
    // Zero sinaliza uma lacuna na fila, de duracao desconhecida.
    if (ultimoVentilador.tamanho) {
      if (!us || us > restanteUs) ultimoVentilador.tamanho = 0;
      else restanteUs -= us;
    }
    const bool pausa = !alto && us >= PAUSA_US;
    if (!sincronizada || us < MIN_US || us > MAX_US ||
        atual.tamanho == MAX_PULSOS || alto != (atual.tamanho % 2 == 0)) {
      atual.tamanho = anterior.tamanho = 0;
      sincronizada = pausa;
      return false;
    }

    atual.us[atual.tamanho++] = static_cast<uint16_t>(us);
    if (!pausa) return false;

    if (!atual.valido()) {
      atual.tamanho = anterior.tamanho = 0;
      return false;
    }
    ++candidatos;
    const bool perfil = atual.perfilVentilador();
    const bool compararPerfil = perfil && ultimoVentilador.tamanho;
    const Quadro &base = compararPerfil ? ultimoVentilador : anterior;
    const uint16_t diferenca = atual.primeiraDiferenca(base);
    if (diag) diag->observar(base, atual, diferenca);
    const bool repetido = compararPerfil ? mesmosDados(base.us, atual.us)
        : !perfil && atual.tamanho == base.tamanho && !diferenca && !base.perfilVentilador();
    const bool duplo = repetido && compararPerfil && finaisDistintos(base.us, atual.us);
    if (duplo) {
      // Preserva os dois finais e as duas pausas, sem calcular a media.
      resultado.tamanho = 2 * PULSOS_VENTILADOR;
      for (uint16_t i = 0; i < PULSOS_VENTILADOR; ++i) {
        resultado.us[i] = base.us[i];
        resultado.us[i + PULSOS_VENTILADOR] = atual.us[i];
      }
    } else if (repetido) {
      resultado.tamanho = atual.tamanho;
      for (uint16_t i = 0; i < atual.tamanho; ++i) {
        resultado.us[i] = (atual.us[i] + base.us[i] + 1) / 2;
      }
    }
    if (perfil) {
      // Um comando diferente substitui a referencia, sem combinar teclas.
      ultimoVentilador = atual;
      restanteUs = JANELA_VENTILADOR_US;
    }
    anterior = atual;
    atual.tamanho = 0;
    return repetido;
  }
};
}  // namespace rf
