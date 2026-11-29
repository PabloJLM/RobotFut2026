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

#define ADC_MAX      4095
#define N_CENTRO     32     // muestras para medir el centro al arrancar
#define ZM           13     // zona muerta, 10 por ciento de 127
static int  centro_x = ADC_MAX / 2;
static int  centro_y = ADC_MAX / 2;
static bool inv_x = false, inv_y = false;    // se ajustan desde el menu

// Escala la lectura a -127 a 127 por separado a cada lado del centro,
// porque el centro real casi nunca esta a la mitad del ADC.
// Despues aplica zona muerta y reescala para que la salida no salte.
static int8_t eje(int crudo, int centro, bool inv)
{
    int v = crudo - centro;
    int span = (v >= 0) ? (ADC_MAX - centro) : centro;
    if (span < 1) span = 1;
    int o = v * 127 / span;
    if (inv) o = -o;

    if (o > -ZM && o < ZM) return 0;
    int s = (o > 0) ? 1 : -1;
    o = s * (abs(o) - ZM) * 127 / (127 - ZM);
    return constrain(o, -127, 127);
}

// Mide el centro con el joystick suelto, por eso hay que arrancar sin tocarlo
static void calibrar_centro()
{
    long sx = 0, sy = 0;
    for (int i = 0; i < N_CENTRO; i++) {
        sx += analogRead(PIN_X);
        sy += analogRead(PIN_Y);
        delay(2);
    }
    centro_x = sx / N_CENTRO;
    centro_y = sy / N_CENTRO;
}

// El joystick esta montado girado 90 grados. El potenciometro de PIN_X da
// arriba y abajo, y el de PIN_Y da izquierda y derecha. Por eso se cruzan
// aqui, y el resto del firmware ya ve x a la derecha e y adelante.
static void leer_joystick(int8_t *x, int8_t *y)
{
    *x = eje(analogRead(PIN_Y), centro_y, inv_x);
    *y = eje(analogRead(PIN_X), centro_x, inv_y);
}

void entradas_init()
{
    pinMode(PIN_UP, INPUT_PULLUP);
    pinMode(PIN_DOWN, INPUT_PULLUP);
    analogReadResolution(12);
    calibrar_centro();
}

void entradas_invertir(bool ix, bool iy)
{
    inv_x = ix;
    inv_y = iy;
}

void entradas_leer(entradas_t *e)
{
    uint32_t ahora = millis();
    e->up   = filtrar(0, digitalRead(PIN_UP) == LOW, ahora);
    e->down = filtrar(1, digitalRead(PIN_DOWN) == LOW, ahora);
    leer_joystick(&e->x, &e->y);
}

#define JOY_UMBRAL  64      // fraccion del recorrido que cuenta como empuje
#define T_REP_MS    250     // repeticion al mantener el joystick

static int8_t dir(int8_t v)
{
    if (v > JOY_UMBRAL) return 1;
    if (v < -JOY_UMBRAL) return -1;
    return 0;
}

bool joy_nav(joy_nav_t *j, const entradas_t *e, int8_t *dx, int8_t *dy, bool *flanco)
{
    uint32_t ahora = millis();
    *dx = dir(e->x);
    *dy = dir(e->y);
    *flanco = (*dx != j->dx_ant) || (*dy != j->dy_ant);
    j->dx_ant = *dx;
    j->dy_ant = *dy;

    if (*dx == 0 && *dy == 0) return false;
    if (!*flanco && (ahora - j->t_rep < T_REP_MS)) return false;
    j->t_rep = ahora;
    return true;
}
