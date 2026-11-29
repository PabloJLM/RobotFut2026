#include <Arduino.h>
#include "menu.h"
#include "protocol.h"

#define JOY_UMBRAL  64      // fraccion del recorrido que cuenta como empuje
#define T_REP_MS    250     // repeticion al mantener el joystick

static uint8_t  item = 0;
static int8_t   dx_ant = 0, dy_ant = 0;
static uint32_t t_rep = 0;

static int8_t dir(int8_t v)
{
    if (v > JOY_UMBRAL) return 1;
    if (v < -JOY_UMBRAL) return -1;
    return 0;
}

void menu_entrar()
{
    item = 0;
    dx_ant = 0;
    dy_ant = 0;
}

uint8_t menu_item()
{
    return item;
}

// Y mueve el cursor, X ajusta el valor. Las acciones (calibrar, OTA)
// se ejecutan con X a la derecha y solo en el flanco, sin repeticion.
menu_accion_t menu_actualizar(const entradas_t *e, config_t *c)
{
    int8_t dx = dir(e->x);
    int8_t dy = dir(e->y);
    uint32_t ahora = millis();
    bool flanco = (dx != dx_ant) || (dy != dy_ant);
    dx_ant = dx;
    dy_ant = dy;

    if (dx == 0 && dy == 0) return MENU_NADA;
    if (!flanco && (ahora - t_rep < T_REP_MS)) return MENU_NADA;
    t_rep = ahora;

    if (dy != 0) {
        // joystick adelante sube el cursor
        item = (item + IT_N - dy) % IT_N;
        return MENU_NADA;
    }

    switch (item) {
    case IT_TKICK: {
        int t = c->t_kick + dx * T_KICK_PASO_MS;
        c->t_kick = constrain(t, T_KICK_MIN_MS, T_KICK_MAX_MS);
        break;
    }
    case IT_NIVEL: {
        int n = c->nivel + dx;
        c->nivel = constrain(n, 0, N_NIVELES - 1);
        break;
    }
    case IT_ASIST:
        if (flanco) c->asist = !c->asist;
        break;
    case IT_CAL:
        if (flanco && dx > 0) return MENU_CAL;
        break;
    case IT_OTA:
        if (flanco && dx > 0) return MENU_OTA;
        break;
    }
    return MENU_NADA;
}
