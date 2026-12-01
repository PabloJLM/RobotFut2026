#include <stdlib.h>
#include <math.h>
#include "control.h"
#include "protocol.h"
#include <Arduino.h>

// Porcentaje de velocidad maxima por nivel. TODO ajustar con el robot real
static const int pct[N_NIVELES] = {40, 60, 80, 100};

int nivel_pct(uint8_t nivel)
{
    if (nivel >= N_NIVELES) nivel = N_NIVELES - 1;
    return pct[nivel];
}

// Mezcla del control Xbox, la de los companeros. y es la velocidad que dan los
// gatillos, -127 a 127, y x el stick, -127 a 127. El giro no cambia la velocidad base.
//   suave   la llanta de afuera sube 40 por ciento y la de adentro baja 50 al tope,
//           ninguna cambia de sentido
//   cerrado (fuerte) l = y + x, r = y - x, al tope gira sobre su eje
// Si el giro sale al reves, cambiar INV_GIRO a 0 o 1.
#define INV_GIRO     0
#define AUM_EXT      40
#define RED_INT      50

void mezcla(int8_t x, int8_t y, uint8_t nivel, bool fuerte, int *sp_l, int *sp_r)
{
    int xx = INV_GIRO ? -x : x;
    float base = y, l, r;
    float t = fminf(fabsf((float)xx), 127.0f) / 127.0f;
    if (fuerte) {
        l = base + xx;
        r = base - xx;
        float m = fmaxf(fabsf(l), fabsf(r));
        if (m > 127.0f) { l *= 127.0f / m; r *= 127.0f / m; }
    } else {
        float rapida = base + base * AUM_EXT / 100.0f * t;
        float lenta  = base - base * RED_INT / 100.0f * t;
        bool izq_rapida = (xx > 0) == (base >= 0);
        l = izq_rapida ? rapida : lenta;
        r = izq_rapida ? lenta : rapida;
        l = constrain(l, -127.0f, 127.0f);
        r = constrain(r, -127.0f, 127.0f);
    }
    float k = (float)MV_MAX / 127.0f * nivel_pct(nivel) / 100.0f;
    *sp_l = (int)lroundf(l * k);
    *sp_r = (int)lroundf(r * k);
}

int rampa(int mv, int sp)
{
    if (sp > mv + PASO_RAMPA) return mv + PASO_RAMPA;
    if (sp < mv - PASO_RAMPA) return mv - PASO_RAMPA;
    return sp;
}
