#pragma once
#include "protocol.h"
#include "config.h"

bool pantalla_init();
void pantalla_juego(bool rf_ok, const pkt_robot_t *r, const config_t *c);
void pantalla_menu(uint8_t item, const config_t *c, bool rf_ok, const pkt_robot_t *r,
                   int8_t jx, int8_t jy);
void pantalla_buscar();
void pantalla_ota();
