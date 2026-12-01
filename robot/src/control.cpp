#include <stdlib.h>
#include <math.h>
#include "control.h"
#include "protocol.h"

// Porcentaje de velocidad maxima por nivel. TODO ajustar con el robot real
static const int pct[N_NIVELES] = {40, 60, 80, 100};

int nivel_pct(uint8_t nivel)
{
    if (nivel >= N_NIVELES) nivel = N_NIVELES - 1;
    return pct[nivel];
}

// Llanta interior en por ciento de la exterior, segun el angulo del joystick
// desde adelante, cada 22.5 grados. TODO ajustar con el robot real.
//   0 recto, 45 diagonal curva suave, 90 de lado gira en su lugar
#define N_CURVA  5
static const float k_fuerte[N_CURVA] = {100.0f, 85.0f, 60.0f, 15.0f, -100.0f};
// Curva suave, es la normal. La llanta interior nunca baja de 30 por ciento,
// asi no hay giros diferenciales bruscos ni giro en su lugar.
static const float k_suave[N_CURVA]  = {100.0f, 92.0f, 78.0f, 55.0f, 30.0f};

// Interpola la tabla para th entre 0 y 90 grados
static float interior(float th, bool fuerte)
{
    const float *k_int = fuerte ? k_fuerte : k_suave;
    float p = th / 22.5f;
    int i = (int)p;
    if (i >= N_CURVA - 1) return k_int[N_CURVA - 1];
    float f = p - i;
    return k_int[i] + (k_int[i + 1] - k_int[i]) * f;
}

// 1. th es el angulo del joystick desde el eje adelante atras, 0 a 90 grados,
//    y mag su largo, 0 a 127. La rapidez sale de mag, la curva sale de th.
// 2. La llanta exterior va a mag y la interior a mag * k_int(th).
// 3. Adelante con x a la derecha la interior es la derecha. Atras con x a la
//    derecha la interior es la izquierda, igual que la mezcla y + x, y - x.
//    Con y = 0 queda l = x, r = -x, giro en su lugar.
// Ninguna llanta pasa de mag, asi que no hace falta escalar.
// Probado en el robot, el giro y las curvas salian al reves, por eso se invierte x
#define INV_GIRO  1

void mezcla(int8_t x, int8_t y, uint8_t nivel, bool fuerte, int *sp_l, int *sp_r)
{
    if (INV_GIRO) x = (x == -128) ? 127 : -x;
    float mag = sqrtf((float)x * x + (float)y * y);
    if (mag < 1.0f) {
        *sp_l = 0;
        *sp_r = 0;
        return;
    }
    if (mag > 127.0f) mag = 127.0f;
    float th = atan2f(fabsf((float)x), fabsf((float)y)) * 180.0f / (float)M_PI;
    float ext = mag;
    float in = mag * interior(th, fuerte) / 100.0f;
    float l, r;
    if (y >= 0) {
        l = (x >= 0) ? ext : in;
        r = (x >= 0) ? in : ext;
    } else {
        l = (x >= 0) ? -in : -ext;
        r = (x >= 0) ? -ext : -in;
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
