#include <Arduino.h>
#include <string.h>
#include "buscar.h"

static uint8_t   macs[N_BUSCAR][6];
static int8_t    rssi[N_BUSCAR];
static uint8_t   n = 0, sel = 0;
static joy_nav_t nav = {};

void buscar_iniciar()
{
    n = 0;
    sel = 0;
    nav = {};
}

// Agrega la MAC si es nueva, si ya estaba actualiza su RSSI
void buscar_agregar(const uint8_t *mac, int8_t r)
{
    for (uint8_t i = 0; i < n; i++) {
        if (memcmp(macs[i], mac, 6) == 0) {
            rssi[i] = r;
            return;
        }
    }
    if (n >= N_BUSCAR) return;
    memcpy(macs[n], mac, 6);
    rssi[n] = r;
    n++;
}

// Joystick. Y elige, X derecha guarda, X izquierda sale.
// Botones. UP elige la siguiente, DOWN guarda.
buscar_accion_t buscar_actualizar(const entradas_t *e, bool up_corto, bool down_corto)
{
    int8_t dx, dy;
    bool flanco;
    if (up_corto && n > 0) {
        sel = (sel + 1) % n;
        return BUSCAR_NADA;
    }
    if (down_corto && n > 0) return BUSCAR_GUARDAR;
    if (!joy_nav(&nav, e, &dx, &dy, &flanco)) return BUSCAR_NADA;

    if (dy != 0 && n > 0) {
        sel = (sel + n - dy) % n;
        return BUSCAR_NADA;
    }
    if (flanco && dx > 0 && n > 0) return BUSCAR_GUARDAR;
    if (flanco && dx < 0) return BUSCAR_SALIR;
    return BUSCAR_NADA;
}

uint8_t buscar_n()                  { return n; }
uint8_t buscar_sel()                { return sel; }
const uint8_t *buscar_mac(uint8_t i) { return macs[i]; }
int8_t buscar_rssi(uint8_t i)       { return rssi[i]; }
