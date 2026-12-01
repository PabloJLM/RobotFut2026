#pragma once
#include "protocol.h"

// Control por Bluepad32, Steren GAM-200 o Xbox. Reemplaza al enlace ESP-NOW.
bool enlace_init();
// Llamar en cada vuelta del loop, atiende Bluepad32 y arma el paquete
void enlace_actualizar();
// Copia el ultimo paquete del control. t es millis de la ultima actualizacion.
// false si no hay control conectado.
bool enlace_ultimo(pkt_mando_t *p, uint32_t *t);
// No hay telemetria al control
void enlace_telemetria(const pkt_robot_t *p);
