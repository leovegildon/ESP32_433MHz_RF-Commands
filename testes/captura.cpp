#include <cassert>
#include <cstdio>
#include <initializer_list>
#include "../Controles.h"
#include "../Funcoes.h"
#include "../Historico.h"
#include "../Configuracao.h"
#include "../Pulsos.h"

using namespace rf;

static void testarConfiguracao() {
  painel::Botao boot;
  assert(!boot.atualizar(true, 10));
  assert(!boot.atualizar(true, 3009));
  assert(boot.atualizar(true, 3010));
  assert(!boot.atualizar(true, 6100));
  assert(!boot.atualizar(false, 6110));
  assert(!boot.atualizar(true, 6120));  // Rebote.
  assert(!boot.atualizar(false, 6200));
  assert(!boot.atualizar(true, 6300));
  assert(!boot.atualizar(false, 6400));  // Toque curto.
  assert(!boot.atualizar(true, 0xfffffff0U));
  assert(boot.atualizar(true, 2984));  // Rollover em millis().
  assert(!strcmp(painel::hostNtp("ntp://br.pool.ntp.org"), painel::NTP_PADRAO));
  assert(painel::hostNtp("192.168.0.5") && painel::hostNtp("ntp-1.casa"));
  for (const char *s : {"", "ntp://", "http://servidor", "ntp://host:123", "a..b",
                       "host /", "-host.ntp", "a-.b", "1.2.3.256", "1.2.3", "1.02.3.4"})
    assert(!painel::hostNtp(s));
}

static void testarHistorico() {
  Historico h;
  Catalogo rx;
  Estado estados[CONTROLES];
  assert(h.inicio() == h.fim() && !h.consultar(0));
  Quadro quadros[CONTROLES][TECLAS]{};
  for (int c = 1; c <= CONTROLES; ++c) {
    for (int t = 1; t <= TECLAS; ++t) {
      Quadro &q = quadros[c-1][t-1];
      q.tamanho = 66;
      const uint32_t codigo = 0xABCD0000U | (c << 8) | t;
      for (int bit = 0; bit < 32; ++bit) {
        const bool um = (codigo >> (31 - bit)) & 1;
        q.us[2 * bit] = um ? 680 : 280;
        q.us[2 * bit + 1] = um ? 330 : 720;
      }
      q.us[64] = 280;
      q.us[65] = 7840;
      assert(q.valido());
      rx.registrar({c, t}, q);
    }
  }
  uint32_t agora = 0;
  for (int c = 1; c <= CONTROLES; ++c) {
    for (int t = 1; t <= TECLAS; ++t) {
      const Quadro &q = quadros[c-1][t-1];
      const uint32_t antes = h.fim();
      for (int repeticao = 0; repeticao < 6; ++repeticao) {
        agora += 40;
        for (int i = 0; i < q.tamanho; ++i) {
          Tecla tecla = rx.receber(i % 2 == 0, q.us[i], agora);
          if (!tecla.controle) continue;
          assert(tecla.controle == c && tecla.numero == t);
          Estado &e = estados[tecla.controle-1];
          e.aplicar(tecla.numero);
          h.adicionar(agora / 1000, "RX controle", tecla, e);
        }
      }
      assert(h.fim() == antes + 1 && !h.consultar(h.fim()));
      const Registro *r = h.consultar(antes, c);
      assert(r && r->estado.luz == (t != 11));
      const int velocidadeEsperada[] = {0, 0, 1, 1, 0, 1, 2, 3, 4, 5, 6, 0};
      assert(r->estado.velocidade == velocidadeEsperada[t]);
      assert(r->estado.exaustor == (t >= 3));
      assert(!h.consultar(antes, c % 3 + 1));
    }
  }
  assert(h.inicio() == 3 && h.fim() == 33 && !h.consultar(2));
  assert(h.consultar(3)->tecla.numero == 4 && h.consultar(3)->estado.luz);
  assert(h.consultar(31)->estado.velocidade == 6 && !h.consultar(32)->estado.luz);
  estados[0].aplicar(1);
  estados[1].aplicar(2);
  estados[1].aplicar(8);
  estados[2].aplicar(5);
  estados[2].aplicar(4);
  const uint32_t valor = codificarEstados(estados);
  Estado copia[CONTROLES];
  assert(!restaurarEstados(0, copia));
  assert(!restaurarEstados(valor | 0xff0000U, copia) && !copia[0].luz);
  assert(restaurarEstados(valor, copia));
  assert(copia[0].luz && copia[0].exaustor && !copia[0].velocidade);
  assert(!copia[1].luz && !copia[1].exaustor && copia[1].velocidade == 4);
  assert(!copia[2].velocidade && copia[2].selecionar(MOTOR, 1) == 5);
  assert(codificarEstados(copia) == valor);
  copia[0].aplicar(2);
  copia[2].aplicar(3);
  assert(copia[0].velocidade == 6 && !copia[0].exaustor && copia[0].luz);
  assert(copia[1].velocidade == 4 && !copia[1].exaustor);
  assert(copia[2].velocidade == 1 && copia[2].exaustor && !copia[2].luz);
}

static void testarRetomadaPorDirecao() {
  for (int velocidade = 1; velocidade <= 6; ++velocidade) {
    for (int parada : {4, 11}) {
      for (int sentido : {0, 1}) {
        Estado e;
        e.aplicar(1);
        e.aplicar(4 + velocidade);
        e.aplicar(parada);
        assert(!e.velocidade && e.ultima == velocidade);
        e.aplicar(e.selecionar(DIRECAO, sentido));
        assert(e.velocidade == velocidade && e.exaustor == bool(sentido));
        assert(e.luz == (parada == 4));
        e.aplicar(e.selecionar(DIRECAO, 1 - sentido));
        assert(e.velocidade == velocidade && e.exaustor != bool(sentido));
        assert(e.luz == (parada == 4));
      }
    }
  }
}

static void testarFuncoes() {
  Estado e[CONTROLES];
  for (int i = 0; i < CONTROLES; ++i) {
    Estado &v = e[i];
    assert(v.selecionar(MOTOR, 1) == 5);
    assert(v.selecionar(LUZ, 0) == 0 && v.selecionar(LUZ, 1) == 1);
    v.aplicar(1);
    assert(v.luz && v.selecionar(LUZ, 1) == 0 && v.selecionar(LUZ, 0) == 1);
    assert(v.selecionar(DIRECAO, 0) == 2 && v.selecionar(DIRECAO, 1) == 3);
    v.aplicar(3);
    assert(v.exaustor);
    for (int n = 0; n <= 6; ++n) {
      assert(v.selecionar(VELOCIDADE, n) == 4 + n);
      v.aplicar(4 + n);
      assert(v.velocidade == n && v.luz && v.exaustor);
    }
    assert(v.selecionar(MOTOR, 0) == 4);
    v.aplicar(4);
    assert(v.luz && !v.velocidade && v.selecionar(MOTOR, 1) == 10);
    v.aplicar(10);
    v.aplicar(2);
    assert(v.velocidade == 6 && !v.exaustor);
    assert(v.selecionar(GERAL, 0) == 0 && v.selecionar(GERAL, 1) == 11);
    v.aplicar(11);
    assert(!v.velocidade && !v.luz && v.ultima == 6);
    assert(v.selecionar(VELOCIDADE, 7) < 0 && v.selecionar(VELOCIDADE, -1) < 0);
    assert(v.selecionar(DIRECAO, 2) < 0);
  }
  e[1].aplicar(1);
  e[2].aplicar(7);
  assert(!e[0].luz && e[1].luz && !e[2].luz && !e[1].velocidade && e[2].velocidade == 3);
}

static void testarControles() {
  Tecla destino{};
  bool usadas[312]{};
  char args[16];
  int total = 0;
  for (int c = 1; c <= 3; ++c) {
    for (int t = 1; t <= 11; ++t) {
      snprintf(args, sizeof(args), "%d %d", c, t);
      assert(lerTecla(args, destino));
      assert(destino.controle == c && destino.numero == t);
      const int id = destino.idMemoria();
      assert(id > 0 && id < 312 && !usadas[id] && id != 12);
      usadas[id] = true;
      ++total;
      if (c == 1) {
        snprintf(args, sizeof(args), "%d", t);
        assert(lerTecla(args, destino) && destino.controle == 1 && destino.idMemoria() == id);
        assert(id == t);
      }
    }
  }
  assert(total == 33);
  assert(lerTecla("  3   11", destino) && destino.controle == 3 && destino.numero == 11);
  for (const char *invalido : {"", "0", "12", "0 1", "4 1", "1 0", "3 12", "1 2 3",
                               "-1 1", "2 -1", "01", "3x", "1 11x", "2222222222222"}) {
    assert(!lerTecla(invalido, destino));
  }
  assert(lerControle("1") == 1 && lerControle("  3") == 3);
  assert(!lerControle("4") && !lerControle("2 1") && !lerControle("2x"));
}

static bool transmitirQuadro(Captura &c, Quadro &q, int ajuste = 0,
                             bool outroBotao = false, int tamanho = 50) {
  for (int i = 0; i < tamanho - 1; ++i) {
    bool curto = (i % 4 == 0 || i % 4 == 3);
    if (outroBotao && i < 2) curto = !curto;
    assert(!c.adicionar(i % 2 == 0, (curto ? 300 : 900) + ajuste, q));
  }
  return c.adicionar(false, 9300 + ajuste, q);
}

// Trecho do Monitor Serial. Comeca e termina no meio de uma transmissao.
static void testarAmostraReal() {
  const uint16_t amostra[] = {
    515, 347, 665, 336, 110, 1060, 111, 725, 680, 330, 281, 724,
    280, 726, 680, 330, 676, 331, 283, 723, 280, 729, 278, 732,
    674, 336, 274, 726, 679, 328, 678, 332, 279, 726, 281, 728,
    276, 7844,
    680, 325, 686, 324, 679, 329, 678, 332, 278, 722, 684, 329,
    674, 325, 288, 729, 669, 337, 279, 724, 283, 727, 281, 726,
    278, 726, 286, 720, 682, 319, 688, 1337, 282, 720, 681, 328,
    286, 718, 285, 722, 683, 322, 686, 323, 287, 731, 273, 729,
    280, 727, 676, 337, 273, 722, 684, 324, 678, 336, 279, 730,
    279, 718, 671, 7854,
    685, 321, 685, 325, 683, 332, 675, 327, 285, 719, 687, 325,
    682, 326, 282, 720, 684, 329, 280, 723, 286, 727, 280, 722,
    284, 727, 279, 724, 684, 329, 675, 339, 670, 342, 269, 725,
    678, 351, 260, 749, 259, 745, 657, 348, 660, 346, 264, 738,
    271, 735, 268, 737, 670, 336, 272, 732, 675, 331, 678, 332,
    275, 728, 282, 724, 279, 7837,
    684, 327, 685, 322, 682, 328, 681, 322, 288, 724, 682, 328,
    677, 331, 282, 720, 684, 326, 282, 729, 281, 729, 279, 721,
    284, 725, 283, 724, 672, 336, 671, 339, 666, 341, 281, 723,
    672, 339, 282, 725, 280, 724, 678, 334, 675, 326, 289, 726,
    280, 726, 281, 722, 681, 329, 282, 722, 684, 324, 683, 328,
    282, 725, 283, 719, 684, 7837,
    684, 332, 674, 338, 671, 351, 659, 345, 263, 743, 661, 345,
    662, 344, 267, 738, 669, 337, 271, 733, 273, 734
  };
  Captura captura;
  Diagnostico diag;
  Quadro q{};
  bool gravou = false;
  for (size_t i = 0; i < sizeof(amostra) / sizeof(amostra[0]); ++i) {
    const bool reconhecido = captura.adicionar(i % 2 == 0, amostra[i], q, &diag);
    if (i == 101) {
      assert(!diag.compativeis && !diag.comparacoes);
      assert(!diag.anterior && diag.atual == 64 && diag.pausa == 7854);
    }
    if (i == 167) {
      assert(!reconhecido && diag.compativeis == 1 && diag.comparacoes == 1);
      assert(diag.anterior == 64 && diag.atual == 66 && diag.pausa == 7837);
      diag = Diagnostico{};  // Virada do segundo sem perder o quadro anterior.
    }
    if (reconhecido) {
      assert(i == 233);  // Descarta o quadro incompleto de 64 pulsos.
      assert(diag.compativeis == 1 && diag.comparacoes == 1);
      gravou = true;
      break;
    }
  }
  assert(gravou && q.valido() && q.tamanho == 132);
  // Um toque curto pode terminar no alto final, sem pausa mensuravel.
  Catalogo receptor;
  receptor.registrar({1, 1}, q);
  Estado sala;
  auto toque = [&](int inicio, uint32_t agora) {
    Tecla t{};
    for (int i = 0; i < 65; ++i) {
      t = receptor.receber(i % 2 == 0, amostra[inicio + i], agora);
      if (i < 64) assert(!t.controle);
    }
    if (t.controle) sala.aplicar(t.numero);
    return t.controle;
  };
  assert(toque(102, 100) == 1 && sala.luz);
  assert(sala.selecionar(LUZ, 1) == 0);
  receptor.receber(false, 7837, 110);
  assert(!toque(168, 160) && sala.luz);
  receptor.receber(false, 7837, 170);
  assert(toque(102, 950) == 1 && !sala.luz);
  assert(sala.selecionar(LUZ, 0) == 0);
  receptor.limparLeitura();
  for (int i = 0; i < 65; ++i) {
    const uint16_t us = i == 20 ? 0 : amostra[102 + i];
    assert(!receptor.receber(i % 2 == 0, us, 2000).controle);
  }
  receptor.registrar({2, 1}, q);
  receptor.limparLeitura();
  assert(!toque(168, 3000)); // Codigo duplicado, sem identificacao segura.
  assert(sala.selecionar(AJUSTE_LUZ, 1) == 0 && sala.selecionar(AJUSTE_LUZ, 0) == 0);
  Catalogo catalogo;
  catalogo.registrar({2, 1}, q);
  Tecla original = catalogo.reconhecer(q, 0);
  assert(original.controle == 2 && original.numero == 1);
  assert(!catalogo.reconhecer(q, 600).controle);
  assert(!catalogo.reconhecer(q, 1200).controle);
  assert(catalogo.reconhecer(q, 2300).controle == 2);
  catalogo.registrar({3, 1}, q);
  assert(!catalogo.reconhecer(q, 3400).controle);
  for (int i = 0; i < 132; ++i) assert(q.us[i] == amostra[102 + i]);
  assert(q.us[64] == 279 && q.us[130] == 684);
  assert(q.duplo() && q.pulsosPorQuadro() == 66);
  for (int r = 0; r < 6; ++r) {
    const uint16_t *p = q.pulsosDaRepeticao(r);
    for (int i = 0; i < 66; ++i) assert(p[i] == amostra[102 + 66 * (r % 2) + i]);
  }

  // O aprendizado pode comecar no quadro de final longo.
  Quadro inverso{};
  for (int i = 0; i < 66; ++i) {
    assert(captura.adicionar(i % 2 == 0, q.us[i], inverso) == (i == 65));
  }
  assert(inverso.valido() && inverso.us[64] == 684 && inverso.us[130] == 279);

  // Uma mudanca em qualquer par de dados impede a combinacao.
  for (int i = 0; i < 64; i += 2) {
    Quadro diferente = q;
    diferente.us[i] = q.us[i+1];
    diferente.us[i+1] = q.us[i];
    assert(!diferente.valido());
    Captura c;
    Diagnostico divergencia;
    assert(!c.adicionar(false, 7800, inverso));
    for (int j = 0; j < diferente.tamanho; ++j)
      assert(!c.adicionar(j % 2 == 0, diferente.us[j], inverso, &divergencia));
    assert(divergencia.compativeis == 2 && divergencia.comparacoes == 1);
    assert(divergencia.posicao == i + 1);
    assert(divergencia.antes == diferente.us[i] && divergencia.depois == diferente.us[66 + i]);
  }
  // Cinco quadros com ruido entre eles e espacamento de cerca de 200 ms.
  Captura isolados;
  Diagnostico d;
  for (int r = 0; r < 5; ++r) {
    assert(!isolados.adicionar(true, 40, inverso, &d));
    assert(!isolados.adicionar(false, 160000, inverso, &d));
    for (int j = 0; j < 66; ++j)
      assert(isolados.adicionar(j % 2 == 0, q.us[j], inverso, &d) == (r > 0 && j == 65));
  }
  assert(isolados.candidatos == 5 && d.compativeis == 5 && d.comparacoes == 4);
  assert(d.anterior == 66 && d.atual == 66 && d.pausa == 7837);
  assert(inverso.valido() && inverso.tamanho == 66);

  // O intervalo e contado entre finais de quadros, incluindo os pulsos invalidos.
  auto receber = [&](Captura &rx, const uint16_t *dados, uint32_t intervalo) {
    assert(!rx.adicionar(true, 40, inverso));
    assert(!rx.adicionar(false, intervalo, inverso));
    for (int i = 0; i < 65; ++i)
      assert(!rx.adicionar(i % 2 == 0, dados[i], inverso));
    return rx.adicionar(false, dados[65], inverso);
  };
  uint32_t duracao = 0;
  for (int i = 0; i < 66; ++i) duracao += q.us[i];
  const uint32_t limite = JANELA_VENTILADOR_US - duracao - 40;
  Captura rx;
  assert(!receber(rx, q.us, 7800));
  assert(!receber(rx, q.us, limite + 1));
  assert(receber(rx, q.us, limite));
  assert(!rx.adicionar(true, 0, inverso));  // Perda na fila.
  assert(!receber(rx, q.us, 7800));
  assert(!transmitirQuadro(rx, inverso, 0, false, 48));  // Candidato de outro formato.
  assert(receber(rx, q.us + 66, 200000));
  assert(inverso.duplo() && inverso.valido() && inverso.us[64] == 279 && inverso.us[130] == 684);

  Quadro outraTecla = q;
  outraTecla.us[0] = 280;
  outraTecla.us[1] = 720;
  assert(!receber(rx, outraTecla.us, 100000));
  assert(!receber(rx, q.us, 100000));  // A-B-A nao deve confirmar A.
  Quadro outraPausa = q;
  outraPausa.us[65] = 15000;
  assert(!receber(rx, outraPausa.us, 100000));
  assert(!receber(rx, q.us, 100000));
  Quadro variacao = q;
  variacao.us[0] = 590;
  variacao.us[1] = 420;
  assert(receber(rx, variacao.us, 100000));  // Mesmo simbolo, tempos diferentes.
  assert(inverso.tamanho == 66 && inverso.valido());
  q.us[131] = 16000;
  assert(!q.valido());
}

int main() {
  testarConfiguracao();
  testarHistorico();
  testarRetomadaPorDirecao();
  testarFuncoes();
  testarControles();
  testarAmostraReal();
  Captura c;
  Quadro q{};
  assert(!q.valido());
  assert(!c.adicionar(true, 170, q));
  assert(!c.adicionar(false, 50000, q));  // Sincroniza apos o repouso.
  assert(!transmitirQuadro(c, q));
  assert(transmitirQuadro(c, q, 30));
  assert(c.candidatos == 2 && q.valido() && q.tamanho == 50);
  assert(q.us[0] == 315 && q.us[1] == 915 && q.us[49] == 9315);
  assert(!q.duplo() && q.pulsosPorQuadro() == 50 && q.pulsosDaRepeticao(1) == q.us);
  assert(!transmitirQuadro(c, q, 0, true));
  assert(!transmitirQuadro(c, q, 0, false, 48));
  assert(!transmitirQuadro(c, q, 0, false, 12));
  assert(!transmitirQuadro(c, q, 0, false, 48));

  for (uint32_t ruido : {0U, 40U, 40000U}) {
    assert(!c.adicionar(true, ruido, q));
    assert(!c.adicionar(false, 9300, q));
    assert(!transmitirQuadro(c, q));
    assert(transmitirQuadro(c, q));
  }
  assert(!transmitirQuadro(c, q, 0, false, MAX_PULSOS + 2));
  assert(!transmitirQuadro(c, q, 0, false, MAX_PULSOS));
  assert(transmitirQuadro(c, q, 0, false, MAX_PULSOS));
  assert(q.valido());
  q.us[1] = PAUSA_US;
  assert(!q.valido());
  q.us[1] = 900;
  q.us[q.tamanho - 1] = 100;
  assert(!q.valido());
  puts("Testes dos 33 comandos, captura, historico e restauracao passaram.");
}
