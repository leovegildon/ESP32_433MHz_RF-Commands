#pragma once
#include "Funcoes.h"

namespace visor {
void iniciar();
void aguardar();
void acesso(const char *rede, const char *senha);
void pareamento(const char *servico);
void fixa(const char *titulo, const char *formato, ...)
    __attribute__((format(printf, 2, 3)));
void mensagem(const char *titulo, const char *formato, ...)
    __attribute__((format(printf, 2, 3)));
void comando(const char *origem, rf::Tecla tecla, const rf::Estado &estado);
void resumo(const rf::Estado *estados);
void atualizar();
}
