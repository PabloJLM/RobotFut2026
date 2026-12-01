#include <math.h>
#include <stdlib.h>
#include "cancha.h"
#include "control.h"

static bool  reversa = false;
static float i_cancha = 0.0f;

// Termino integral con anti windup, solo integra cerca del setpoint
static float integrar(float i, float e)
{
    if (fabsf(e) < E_I_MAX) i += KI_RUMBO * e * DT_CICLO;
    if (i > I_MAX)  i = I_MAX;
    if (i < -I_MAX) i = -I_MAX;
    return i;
}

// Escala l y r por el maximo para no perder la diferencia entre llantas
static void saturar(float *l, float *r)
{
    float m = fabsf(*l) > fabsf(*r) ? fabsf(*l) : fabsf(*r);
    if (m > MV_MAX) {
        *l = *l * MV_MAX / m;
        *r = *r * MV_MAX / m;
    }
}

// Lleva un angulo en grados a -180 a 180
static float envolver(float a)
{
    while (a > 180.0f)  a -= 360.0f;
    while (a < -180.0f) a += 360.0f;
    return a;
}

void cancha_reset()
{
    reversa = false;
    i_cancha = 0.0f;
}

// 1. El joystick da el rumbo deseado sp_yaw y la magnitud de avance.
//    Arriba es yaw 0 y yaw crece antihorario, asi que derecha es -90 grados.
// 2. Si el rumbo deseado queda atras del robot, se maneja en reversa con la
//    parte de atras como frente, en vez de dar media vuelta. Hay histeresis
//    entre E_REV_OFF y E_REV_ON para que no alterne en 90 grados.
// 3. Giro con PD, mv_turn = kp * e - kd * gz, e = sp_yaw - pv_yaw.
// 4. Avance proporcional a cos(e), solo avanza cuando ya mira hacia alla.
void cancha(int8_t x, int8_t y, uint8_t nivel, int16_t yaw, int16_t gz, int *sp_l, int *sp_r)
{
    float mag = sqrtf((float)x * x + (float)y * y);
    if (mag < 1.0f) {
        *sp_l = 0;
        *sp_r = 0;
        i_cancha = 0.0f;
        return;
    }
    if (mag > 127.0f) mag = 127.0f;

    float sp_yaw = atan2f(-(float)x, (float)y) * 180.0f / (float)M_PI;
    float pv_yaw = yaw * 0.01f;
    float e = envolver(sp_yaw - pv_yaw);

    if (!reversa && fabsf(e) > E_REV_ON)  reversa = true;
    if (reversa && fabsf(e) < E_REV_OFF)  reversa = false;
    if (reversa) e = envolver(e + 180.0f);

    i_cancha = integrar(i_cancha, e);
    float mv_turn = KP_RUMBO * e + i_cancha - KD_RUMBO * (gz * 0.1f);
    float c = cosf(e * (float)M_PI / 180.0f);
    float v = mag / 127.0f * MV_MAX * (c > 0.0f ? c : 0.0f);
    if (reversa) v = -v;

    // Giro positivo es antihorario, la llanta derecha va mas rapido
    float l = v - mv_turn;
    float r = v + mv_turn;
    saturar(&l, &r);
    *sp_l = (int)(l * nivel_pct(nivel) / 100.0f);
    *sp_r = (int)(r * nivel_pct(nivel) / 100.0f);
}

static bool  asist_on = false;
static float sp_yaw_asist = 0.0f;
static float i_asist = 0.0f;

void asistencia_reset()
{
    asist_on = false;
}

// Giro positivo es antihorario, la llanta derecha va mas rapido.
// Si el robot se desvia a la derecha, yaw baja, e sale positivo y corrige a la izquierda.
void asistencia(int16_t yaw, int16_t gz, int *sp_l, int *sp_r)
{
    float pv_yaw = yaw * 0.01f;
    if (!asist_on) {
        asist_on = true;
        sp_yaw_asist = pv_yaw;
        i_asist = 0.0f;
    }
    float e = envolver(sp_yaw_asist - pv_yaw);
    i_asist = integrar(i_asist, e);
    float mv_turn = KP_RUMBO * e + i_asist - KD_RUMBO * (gz * 0.1f);
    float l = *sp_l - mv_turn;
    float r = *sp_r + mv_turn;
    saturar(&l, &r);
    *sp_l = (int)l;
    *sp_r = (int)r;
}
