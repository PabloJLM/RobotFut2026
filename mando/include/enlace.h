#pragma once
#include "protocol.h"

bool enlace_init();
void enlace_enviar(const pkt_mando_t *p);
// Copia la ultima telemetria. true si es valida y reciente.
bool enlace_robot(pkt_robot_t *p);
void enlace_parar();
