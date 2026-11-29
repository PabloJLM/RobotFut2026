#include <math.h>
#include <stdlib.h>
#include "cancha.h"
#include "control.h"

static bool reversa = false;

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
        return;
    }
    if (mag > 127.0f) mag = 127.0f;

    float sp_yaw = atan2f(-(float)x, (float)y) * 180.0f / (float)M_PI;
    float pv_yaw = yaw * 0.01f;
    float e = envolver(sp_yaw - pv_yaw);

    if (!reversa && fabsf(e) > E_REV_ON)  reversa = true;
    if (reversa && fabsf(e) < E_REV_OFF)  reversa = false;
    if (reversa) e = envolver(e + 180.0f);

    float mv_turn = KP_RUMBO * e - KD_RUMBO * (gz * 0.1f);
    float c = cosf(e * (float)M_PI / 180.0f);
    float v = mag / 127.0f * MV_MAX * (c > 0.0f ? c : 0.0f);
    if (reversa) v = -v;

    // Giro positivo es antihorario, la llanta derecha va mas rapido
    float l = v - mv_turn;
    float r = v + mv_turn;
    float m = fabsf(l) > fabsf(r) ? fabsf(l) : fabsf(r);
    if (m > MV_MAX) {
        l = l * MV_MAX / m;
        r = r * MV_MAX / m;
    }
    *sp_l = (int)(l * nivel_pct(nivel) / 100.0f);
    *sp_r = (int)(r * nivel_pct(nivel) / 100.0f);
}
