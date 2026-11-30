#include <Arduino.h>
#include "menu.h"
#include "robots.h"
#include "protocol.h"

static uint8_t   item = 0;
static joy_nav_t nav = {};

void menu_entrar()
{
    item = 0;
    nav = {};
}

uint8_t menu_item()
{
    return item;
}

// Joystick. Y mueve el cursor, X ajusta el valor o ejecuta con derecha.
// Botones. UP pasa a la siguiente opcion, DOWN hace lo mismo que X a la
// derecha, y en los valores numericos da la vuelta al llegar al maximo.
// Las acciones (robot, buscar, calibrar, OTA) solo actuan en el flanco.
menu_accion_t menu_actualizar(const entradas_t *e, config_t *c, bool up_corto, bool down_corto)
{
    int8_t dx, dy;
    bool flanco;
    bool vuelta = false;
    bool joy = joy_nav(&nav, e, &dx, &dy, &flanco);

    if (up_corto) {
        item = (item + 1) % IT_N;
        return MENU_NADA;
    }
    if (down_corto) {
        dx = 1;
        dy = 0;
        flanco = true;
        vuelta = true;
    } else if (!joy) {
        return MENU_NADA;
    }

    if (dy != 0) {
        // joystick adelante sube el cursor
        item = (item + IT_N - dy) % IT_N;
        return MENU_NADA;
    }

    switch (item) {
    case IT_TKICK: {
        int t = c->t_kick + dx * T_KICK_PASO_MS;
        if (vuelta && t > T_KICK_MENU_MAX) t = T_KICK_MIN_MS;
        c->t_kick = constrain(t, T_KICK_MIN_MS, T_KICK_MENU_MAX);
        break;
    }
    case IT_NIVEL: {
        int n = c->nivel + dx;
        if (vuelta && n >= N_NIVELES) n = 0;
        c->nivel = constrain(n, 0, N_NIVELES - 1);
        break;
    }
    case IT_ASIST:
        if (flanco) c->asist = !c->asist;
        break;
    case IT_CONTROL:
        if (flanco) c->control = (c->control == CTRL_CANCHA) ? CTRL_RELATIVO : CTRL_CANCHA;
        break;
    case IT_ROBOT:
        if (flanco && robots_n() > 1) {
            robots_set_activo((robots_activo() + 1) % robots_n());
            return MENU_ROBOT;
        }
        break;
    case IT_BUSCAR:
        if (flanco && dx > 0) return MENU_BUSCAR;
        break;
    case IT_CAL:
        if (flanco && dx > 0) return MENU_CAL;
        break;
    case IT_TRIM:
        if (flanco && dx > 0) return MENU_TRIM;
        break;
    case IT_AUTO:
        if (flanco && dx > 0) return MENU_AUTO;
        break;
    case IT_INVX:
        if (flanco) c->inv_x = !c->inv_x;
        break;
    case IT_INVY:
        if (flanco) c->inv_y = !c->inv_y;
        break;
    case IT_OTA:
        if (flanco && dx > 0) return MENU_OTA;
        break;
    }
    return MENU_NADA;
}
