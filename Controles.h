#pragma once

namespace rf {
constexpr int CONTROLES = 3;
constexpr int TECLAS = 11;

inline const char *nomeControle(int controle) {
  static const char *const nomes[CONTROLES] = {"Contr. Sala", "Contr. Quarto", "Contr. Davi"};
  return controle >= 1 && controle <= CONTROLES ? nomes[controle - 1] : "Indefinido";
}

struct Tecla {
  int controle;
  int numero;

  const char *nome() const { return nomeControle(controle); }

  // Mantem rf1..rf11 do firmware anterior. rf12 fica reservado.
  int idMemoria() const {
    return controle == 1 ? numero : 100 * controle + numero;
  }
};

// O Monitor Serial ja remove os espacos nas extremidades da linha.
inline int lerNumero(const char *&texto) {
  while (*texto == ' ') ++texto;
  if (*texto < '1' || *texto > '9') return 0;
  int valor = 0;
  while (*texto >= '0' && *texto <= '9') {
    valor = valor * 10 + (*texto++ - '0');
    if (valor > TECLAS) return 0;
  }
  return valor;
}

inline int lerControle(const char *texto) {
  const int c = lerNumero(texto);
  return !*texto && c <= CONTROLES ? c : 0;
}

inline bool lerTecla(const char *texto, Tecla &destino) {
  const int primeiro = lerNumero(texto);
  if (!primeiro) return false;
  if (!*texto) {
    destino = {1, primeiro};  // Atalho antigo, sempre no controle 1.
    return true;
  }
  if (*texto != ' ' || primeiro > CONTROLES) return false;
  const int tecla = lerNumero(texto);
  if (!tecla || *texto) return false;
  destino = {primeiro, tecla};
  return true;
}
}  // namespace rf
