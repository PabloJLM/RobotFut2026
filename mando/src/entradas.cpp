#include "entradas.h"
#include "pines.h"

#define T_REBOTE_MS  20

static bool     est[2];         // estado filtrado
static bool     crudo_ant[2];
static uint32_t t_cambio[2];

// Acepta el nuevo valor solo si se mantiene estable T_REBOTE_MS
static bool filtrar(uint8_t i, bool crudo, uint32_t ahora)
{
    if (crudo != crudo_ant[i]) {
        crudo_ant[i] = crudo;
        t_cambio[i] = ahora;
    } else if (ahora - t_cambio[i] >= T_REBOTE_MS) {
        est[i] = crudo;
    }
    return est[i];
}

// TODO lectura del joystick, la escribes tu.
// Debe dejar x e y en -127 a 127, con 0 en el centro y zona muerta aplicada.
// x positivo a la derecha, y positivo adelante.
static void leer_joystick(int8_t *x, int8_t *y)
{
    *x = 0;
    *y = 0;
}

void entradas_init()
{
    pinMode(PIN_UP, INPUT_PULLUP);
    pinMode(PIN_DOWN, INPUT_PULLUP);
    analogReadResolution(12);
}

void entradas_leer(entradas_t *e)
{
    uint32_t ahora = millis();
    e->up   = filtrar(0, digitalRead(PIN_UP) == LOW, ahora);
    e->down = filtrar(1, digitalRead(PIN_DOWN) == LOW, ahora);
    leer_joystick(&e->x, &e->y);
}
