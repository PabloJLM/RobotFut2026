// Fuente de IMU en el robot real, trama binaria de 12 bytes por UART.
// TODO fase 5, pines del UART sin confirmar.
#ifndef SIM_MODE
#include "imu.h"

void imu_actualizar()
{
}

bool imu_leer(imu_t *d)
{
    return false;
}
#endif
