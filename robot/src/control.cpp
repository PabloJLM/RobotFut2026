#include <stdlib.h>
#include "control.h"
#include "protocol.h"

// Porcentaje de velocidad maxima por nivel. TODO ajustar con el robot real
static const int nivel_pct[N_NIVELES] = {40, 70, 100};

// izq = y + x, der = y - x. Si alguna pasa de 127 se escalan las dos por el
// maximo en vez de recortar, asi se conserva la relacion entre llantas y el
// robot no cambia de curva al saturar.
void mezcla(int8_t x, int8_t y, uint8_t nivel, int *sp_l, int *sp_r)
{
    int l = y + x;
    int r = y - x;
    int m = abs(l) > abs(r) ? abs(l) : abs(r);
    if (m > 127) {
        l = l * 127 / m;
        r = r * 127 / m;
    }
    if (nivel >= N_NIVELES) nivel = N_NIVELES - 1;
    *sp_l = l * MV_MAX / 127 * nivel_pct[nivel] / 100;
    *sp_r = r * MV_MAX / 127 * nivel_pct[nivel] / 100;
}

int rampa(int mv, int sp)
{
    if (sp > mv + PASO_RAMPA) return mv + PASO_RAMPA;
    if (sp < mv - PASO_RAMPA) return mv - PASO_RAMPA;
    return sp;
}
