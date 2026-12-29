#pragma once
#include "Funcoes.h"

namespace nuvem {
bool iniciar(const rf::Estado *estados);
bool proximo(rf::Pedido &pedido);
void informar(int controle, const rf::Estado &estado);
void mostrarQR();
void redefinirWiFi();
}
