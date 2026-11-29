// Salida real. TODO fase 2 y 3, los pines de los drivers no estan confirmados,
// asi que por ahora no se maneja ningun pin.
#ifndef SIM_MODE
#include "salida.h"
#include "log.h"

void salida_init()
{
}

void salida_motores(int mv_l, int mv_r, uint8_t flags, uint8_t nivel)
{
    // TODO PWM a los IFX007T
}

void salida_golpe(uint16_t kick_ms)
{
    LOG("golpe %u ms", kick_ms);    // TODO TB6612 al 70 por ciento con freno al final
}

void salida_calibrar()
{
    LOG("calibrar IMU");            // TODO mandar 0x43 por el UART de la IMU
}
#endif
