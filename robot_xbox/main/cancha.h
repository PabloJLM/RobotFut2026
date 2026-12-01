// Control relativo a la cancha. El joystick apunta hacia donde debe ir el
// robot en la cancha, con yaw 0 hacia arriba del joystick.
#pragma once
#include <stdint.h>

// TODO ajustar en el simulador y luego con el robot real
#define KP_RUMBO    12.0f   // mv por grado de error
#define KD_RUMBO    1.5f    // mv por grado por segundo de gz
#define KI_RUMBO    6.0f    // mv por grado por segundo de error acumulado, quita el error que deja kp
#define I_MAX       300.0f  // mv, limite del termino integral
#define E_I_MAX     20.0f   // grados, solo integra con error menor a esto
#define DT_CICLO    0.02f   // s, ciclo de control
#define E_REV_ON    100.0f  // grados, pasa a reversa si el error supera esto
#define E_REV_OFF   80.0f   // grados, vuelve a ir de frente si baja de esto

// x e y del joystick en -127 a 127, yaw en 0.01 grados, gz en 0.1 grados/s.
// Deja sp_l y sp_r en -MV_MAX a MV_MAX, ya con el nivel aplicado.
void cancha(int8_t x, int8_t y, uint8_t nivel, int16_t yaw, int16_t gz, int *sp_l, int *sp_r);
// Olvida el estado de reversa, al cambiar de modo o en failsafe
void cancha_reset();

// Asistencia de rumbo en relativo. Guarda sp_yaw al activarse y corrige con
// mv_turn = kp * e + ki * integral(e) - kd * gz, e = sp_yaw - pv_yaw.
// Suma el giro a sp_l y sp_r y escala por el maximo si satura.
void asistencia(int16_t yaw, int16_t gz, int *sp_l, int *sp_r);
// Olvida sp_yaw, se llama cuando la asistencia no aplica
void asistencia_reset();
