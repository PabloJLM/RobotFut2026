#include <stdlib.h>
#include "control.h"
#include "protocol.h"

// Porcentaje de velocidad maxima por nivel. TODO ajustar con el robot real
static const int pct[N_NIVELES] = {40, 70, 100};

int nivel_pct(uint8_t nivel)
{
    if (nivel >= N_NIVELES) nivel = N_NIVELES - 1;
    return pct[nivel];
}

// Primero el avance le quita fuerza al giro, x_ef = x * (1 - kv * |y| / 127).
// Solo x gira en su lugar a fondo, solo y va recto y en diagonal hace una
// curva suave sin perder mucho avance.
// Luego izq = y + x_ef, der = y - x_ef. Si alguna pasa de 127 se escalan las
// dos por el maximo en vez de recortar, asi se conserva la relacion entre
// llantas y el robot no cambia de curva al saturar.
void mezcla(int8_t x, int8_t y, uint8_t nivel, int *sp_l, int *sp_r)
{
    int x_ef = x * (127 * 100 - KV_GIRO * abs(y)) / (127 * 100);
    int l = y + x_ef;
    int r = y - x_ef;
    int m = abs(l) > abs(r) ? abs(l) : abs(r);
    if (m > 127) {
        l = l * 127 / m;
        r = r * 127 / m;
    }
    *sp_l = l * MV_MAX / 127 * nivel_pct(nivel) / 100;
    *sp_r = r * MV_MAX / 127 * nivel_pct(nivel) / 100;
}

int rampa(int mv, int sp)
{
    if (sp > mv + PASO_RAMPA) return mv + PASO_RAMPA;
    if (sp < mv - PASO_RAMPA) return mv - PASO_RAMPA;
    return sp;
}
