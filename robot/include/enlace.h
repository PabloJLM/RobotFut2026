#pragma once
#include "protocol.h"

bool enlace_init();
// Copia el ultimo paquete del mando. t es millis al recibirlo. false si nunca llego.
bool enlace_ultimo(pkt_mando_t *p, uint32_t *t);
// Manda la telemetria por broadcast
void enlace_telemetria(const pkt_robot_t *p);
