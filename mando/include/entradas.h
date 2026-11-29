#pragma once
#include <stdint.h>

typedef struct {
    bool   up;
    bool   down;
    int8_t x;       // -127 a 127, positivo a la derecha
    int8_t y;       // -127 a 127, positivo adelante
} entradas_t;

void entradas_init();
void entradas_leer(entradas_t *e);
void entradas_invertir(bool inv_x, bool inv_y);

// Navegacion con el joystick para menus. Convierte el empuje en pasos de
// -1, 0 o 1 con repeticion al mantenerlo. flanco es true en el primer paso.
typedef struct {
    int8_t   dx_ant, dy_ant;
    uint32_t t_rep;
} joy_nav_t;

bool joy_nav(joy_nav_t *j, const entradas_t *e, int8_t *dx, int8_t *dy, bool *flanco);
