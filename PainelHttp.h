#pragma once
#include <cJSON.h>

namespace painel {
bool abrirHttp();
void fecharHttp();
void atenderHttp();
cJSON *processar(cJSON *pedido);
}
