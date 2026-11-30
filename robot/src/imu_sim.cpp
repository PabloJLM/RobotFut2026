// Fuente de IMU en robot_sim, lineas I,flags,gz,yaw,ax,ay por el USB serial
#ifdef SIM_MODE
#include <Arduino.h>
#include "imu.h"

#define N_LINEA  48

static char     linea[N_LINEA];
static uint8_t  n = 0;
static imu_t    dato;
static uint32_t t_dato = 0;
static bool     hay = false;

static void procesar()
{
    int f, gz, yaw, ax, ay;
    if (sscanf(linea, "I,%d,%d,%d,%d,%d", &f, &gz, &yaw, &ax, &ay) != 5) return;
    dato.flags = f;
    dato.gz = gz;
    dato.yaw = yaw;
    dato.ax = ax;
    dato.ay = ay;
    t_dato = millis();
    hay = true;
}

void imu_actualizar()
{
    while (Serial.available()) {
        char c = Serial.read();
        if (c == '\n') {
            linea[n] = 0;
            procesar();
            n = 0;
        } else if (c != '\r') {
            if (n < N_LINEA - 1) linea[n++] = c;
            else n = 0;             // linea demasiado larga, se descarta
        }
    }
}

bool imu_leer(imu_t *d)
{
    *d = dato;
    return hay && (millis() - t_dato < T_IMU_MS);
}
void imu_calibrar()
{
}
#endif
