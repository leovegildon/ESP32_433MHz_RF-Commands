#pragma once
#include <stdint.h>
#include "Controles.h"

class Preferences;
void iniciarCaptura(rf::Tecla tecla);
void pararCaptura();

namespace painel {
void iniciar(Preferences &memoria);
void atualizar();
void gravada(rf::Tecla tecla);
void inicioCaptura(rf::Tecla tecla);
void fimCaptura(const char *resultado);
void atividade(uint32_t bordas, uint32_t candidatos, bool repetido);
}
