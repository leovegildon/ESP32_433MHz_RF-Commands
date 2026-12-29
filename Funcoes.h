#pragma once
#include "Controles.h"
#include "Pulsos.h"

namespace rf {
enum Funcao { LUZ, MOTOR, DIRECAO, VELOCIDADE, GERAL, AJUSTE_LUZ };
struct Pedido {
  int controle;
  Funcao funcao;
  int valor;
};

inline const char *nomeTecla(int t) {
  static const char *const nomes[] = {"", "Luz", "Ventilador", "Exaustor",
      "Velocidade 0", "Velocidade 1", "Velocidade 2", "Velocidade 3",
      "Velocidade 4", "Velocidade 5", "Velocidade 6", "OFF ALL"};
  return t >= 1 && t <= TECLAS ? nomes[t] : "";
}

// Estimativa local. O receptor do ventilador nao confirma o estado.
struct Estado {
  bool luz = false;
  bool exaustor = false;
  int velocidade = 0;
  int ultima = 1;

  // Zero dispensa transmissao. Um valor negativo rejeita o pedido.
  int selecionar(Funcao funcao, int valor) const {
    if (valor < 0 || valor > (funcao == VELOCIDADE ? 6 : 1)) return -1;
    switch (funcao) {
      case LUZ: return luz == bool(valor) ? 0 : 1;
      case MOTOR: return valor ? 4 + ultima : 4;
      case DIRECAO: return valor ? 3 : 2;
      case VELOCIDADE: return 4 + valor;
      case GERAL: return valor ? 11 : 0;
      case AJUSTE_LUZ: return 0;  // Corrige apenas o estado exibido.
    }
    return -1;
  }

  void aplicar(int t) {
    if (t == 1) luz = !luz;
    if (t == 2 || t == 3) {
      exaustor = t == 3;
      if (velocidade == 0) velocidade = ultima;
    }
    if (t >= 4 && t <= 10) {
      velocidade = t - 4;
      if (velocidade) ultima = velocidade;
    }
    if (t == 11) {
      luz = false;
      velocidade = 0;
    }
  }
};

// Reconhece o controle original pelos 32 simbolos, sem depender do pulso final.
inline bool lerCodigo(const Quadro &q, uint32_t &codigo) {
  if (q.pulsosPorQuadro() != PULSOS_VENTILADOR) return false;
  codigo = 0;
  for (int i = 0; i < 64; i += 2) {
    const int bit = simbolo(q.us[i], q.us[i + 1]);
    if (bit < 0) return false;
    codigo = (codigo << 1) | bit;
  }
  return curto(q.us[64]) || longo(q.us[64]);
}

class Catalogo {
  struct Item { uint32_t codigo; bool ativo; };
  Item itens[CONTROLES][TECLAS]{};
  struct Pressao { int tecla; uint32_t instante; };
  Pressao pressoes[CONTROLES]{};
  uint32_t dados = 0;
  int pares = 0, altoUs = 0;

  Tecla identificar(uint32_t codigo, uint32_t agora) {
    Tecla encontrada{};
    for (int c = 0; c < CONTROLES; ++c) {
      for (int t = 0; t < TECLAS; ++t) {
        const Item &item = itens[c][t];
        if (!item.ativo || item.codigo != codigo) continue;
        if (encontrada.controle) return {};  // Codigo ambiguo.
        encontrada = {c + 1, t + 1};
      }
    }
    if (!encontrada.controle) return {};
    Pressao &p = pressoes[encontrada.controle - 1];
    const bool repetida = p.tecla == encontrada.numero && agora - p.instante < 650;
    p = {encontrada.numero, agora};
    return repetida ? Tecla{} : encontrada;
  }

 public:
  void registrar(Tecla tecla, const Quadro &q) {
    Item &item = itens[tecla.controle - 1][tecla.numero - 1];
    item.ativo = lerCodigo(q, item.codigo);
  }

  Tecla reconhecer(const Quadro &q, uint32_t agora) {
    uint32_t codigo;
    if (!lerCodigo(q, codigo)) return {};
    return identificar(codigo, agora);
  }

  void limparLeitura() {
    pares = altoUs = 0;
    dados = 0;
  }

  // Para um codigo ja cadastrado basta uma sequencia completa de 32 pares
  // e o alto final. Um toque curto pode acabar sem a proxima borda de subida.
  Tecla receber(bool alto, uint32_t us, uint32_t agora) {
    if (us > MAX_US || (!curto(us) && !longo(us))) {
      limparLeitura();
      return {};
    }
    if (alto) {
      if (altoUs) limparLeitura();
      altoUs = int(us);
      if (pares == 32) return identificar(dados, agora);
      return {};
    }
    const int valor = simbolo(altoUs, int(us));
    if (valor < 0) {
      limparLeitura();
      return {};
    }
    altoUs = 0;
    dados = (dados << 1) | valor;
    if (pares < 32) ++pares;
    return {};
  }
};
}  // namespace rf
