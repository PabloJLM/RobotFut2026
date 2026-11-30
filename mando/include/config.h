#pragma once
#include <stdint.h>

#define T_KICK_DEF_MS   300
#define T_KICK_PASO_MS  10
#define T_KICK_MENU_MAX 500     // tope del menu, el robot recorta aparte a T_KICK_MAX_MS

typedef struct {
    uint16_t t_kick;    // ms
    uint8_t  nivel;     // 0 a N_NIVELES - 1
    uint8_t  asist;     // 1 habilitada
    uint8_t  inv_x;     // 1 invierte el eje X del joystick
    uint8_t  inv_y;     // 1 invierte el eje Y del joystick
    uint8_t  control;   // CTRL_RELATIVO o CTRL_CANCHA
} config_t;

void config_cargar(config_t *c);
void config_guardar(const config_t *c);
