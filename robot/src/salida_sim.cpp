// Salida al simulador por USB serial, docs/sim_protocol.md.
// Los pines de los drivers no se configuran y quedan como estan al arrancar.
#ifdef SIM_MODE
#include <Arduino.h>
#include "salida.h"

static uint8_t seq = 0;

void salida_init()
{
}

void salida_motores(int mv_l, int mv_r, uint8_t flags, uint8_t nivel)
{
    Serial.printf("S,%u,%d,%d,%u,%u\n", seq++, mv_l, mv_r, flags, nivel);
}

void salida_golpe(uint16_t kick_ms)
{
    Serial.printf("K,%u\n", kick_ms);
}

void salida_calibrar()
{
    Serial.print("C\n");
}
#endif
