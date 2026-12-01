#include <Arduino.h>
#include <Preferences.h>
#include "protocol.h"
#include "trim.h"
#include "log.h"

static Preferences prefs;
static int8_t t_adel = 0, t_atras = 0;

static int limitar(int v) { return v < -TRIM_MAX ? -TRIM_MAX : (v > TRIM_MAX ? TRIM_MAX : v); }

void trim_init()
{
    prefs.begin("trim", false);
    t_adel  = limitar(prefs.getChar("adel", 0));
    t_atras = limitar(prefs.getChar("atras", 0));
    LOG("trim adel %d atras %d", t_adel, t_atras);
}

int8_t trim_adel()  { return t_adel; }
int8_t trim_atras() { return t_atras; }

void trim_poner(int adel, int atras)
{
    t_adel = limitar(adel);
    t_atras = limitar(atras);
    prefs.putChar("adel", t_adel);
    prefs.putChar("atras", t_atras);
    LOG("trim adel %d atras %d", t_adel, t_atras);
}

void trim_comando(uint8_t cmd, int8_t v_adel, int8_t v_atras)
{
    switch (cmd) {
    case TRIM_ADEL_IZQ:  trim_poner(t_adel + TRIM_PASO, t_atras); break;
    case TRIM_ADEL_DER:  trim_poner(t_adel - TRIM_PASO, t_atras); break;
    case TRIM_ATRAS_IZQ: trim_poner(t_adel, t_atras + TRIM_PASO); break;
    case TRIM_ATRAS_DER: trim_poner(t_adel, t_atras - TRIM_PASO); break;
    case TRIM_CERO:      trim_poner(0, 0); break;
    case TRIM_PONER:     trim_poner(v_adel, v_atras); break;
    }
}

// Cada llanta usa el trim del sentido en que gira ella. Frenar la izquierda
// lleva la trayectoria a la izquierda tanto adelante como atras.
static int frenar(int mv, int t, bool izq)
{
    if (izq && t > 0)  return mv * (100 - t) / 100;
    if (!izq && t < 0) return mv * (100 + t) / 100;
    return mv;
}

void trim_aplicar(int *mv_l, int *mv_r)
{
    *mv_l = frenar(*mv_l, *mv_l > 0 ? t_adel : t_atras, true);
    *mv_r = frenar(*mv_r, *mv_r > 0 ? t_adel : t_atras, false);
}
