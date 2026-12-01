#include <Arduino.h>
#include <math.h>
#include "deriva.h"

static imu_t    sal;              // dato corregido
static bool     sal_ok = false;
static float    sesgo = 0.0f;     // 0.1 dps
static float    yaw_off = 0.0f;   // grados que se le restan al yaw de la IMU
static int16_t  yaw_ant = 0;
static bool     hay_ant = false;
static uint32_t t_quieto = 0;
static bool     quieto_ant = false;

static float envolver(float a)
{
    while (a > 180.0f)  a -= 360.0f;
    while (a < -180.0f) a += 360.0f;
    return a;
}

static void reiniciar()
{
    sesgo = 0.0f;
    yaw_off = 0.0f;
    hay_ant = false;
    quieto_ant = false;
}

// 1. Mientras la IMU calibra o no esta calibrada, todo vuelve a cero. Asi la
//    calibracion manual sigue poniendo el yaw en cero como antes.
// 2. Con los motores en cero por T_QUIETO_MS y gz chico, el robot esta quieto.
//    Ahi todo el cambio de yaw es deriva, se pasa entero a yaw_off y el yaw
//    corregido queda fijo. Ademas gz se filtra para estimar el sesgo.
// 3. En movimiento el yaw_off crece con el sesgo estimado, yaw_off += sesgo * dt,
//    asi la deriva se sigue restando aunque no se pueda medir.
void deriva_actualizar(bool quieto, float dt)
{
    imu_t im;
    if (!imu_leer(&im)) {
        sal_ok = false;
        hay_ant = false;
        return;
    }
    if (!(im.flags & IMU_CALIBRADA) || (im.flags & IMU_CALIBRANDO)) {
        reiniciar();
        sal = im;
        sal_ok = true;
        return;
    }

    uint32_t ahora = millis();
    if (quieto && !quieto_ant) t_quieto = ahora;
    quieto_ant = quieto;

    float d_yaw = hay_ant ? envolver((im.yaw - yaw_ant) * 0.01f) : 0.0f;
    yaw_ant = im.yaw;
    hay_ant = true;

    float gz_c = im.gz - sesgo;
    bool detenido = quieto && (ahora - t_quieto >= T_QUIETO_MS) && fabsf(gz_c) < GZ_QUIETO;

    if (detenido) {
        yaw_off += d_yaw;
        sesgo += (im.gz - sesgo) * dt / TAU_SESGO_S;
        if (sesgo > SESGO_MAX)  sesgo = SESGO_MAX;
        if (sesgo < -SESGO_MAX) sesgo = -SESGO_MAX;
        gz_c = 0.0f;
    } else {
        yaw_off += sesgo * 0.1f * dt;
    }
    yaw_off = envolver(yaw_off);

    sal = im;
    sal.gz = (int16_t)lroundf(gz_c);
    sal.yaw = (int16_t)lroundf(envolver(im.yaw * 0.01f - yaw_off) * 100.0f);
    sal_ok = true;
}

bool deriva_leer(imu_t *d)
{
    *d = sal;
    return sal_ok;
}

float deriva_sesgo()
{
    return sesgo;
}
