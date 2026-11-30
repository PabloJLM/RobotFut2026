// Salida real a los drivers. Pines en pines.h.
// Llantas con IFX007T, cada header maneja dos medios puentes.
//   adelante  IN1 = PWM, IN2 = 0
//   atras     IN1 = 0,   IN2 = PWM
//   INH en alto habilita el puente. En failsafe INH baja y el motor queda libre.
// Golpe con el canal K del TB6612, un solo sentido, por tiempo y freno al final.
#ifndef SIM_MODE
#include <Arduino.h>
#include "salida.h"
#include "control.h"
#include "pines.h"
#include "log.h"
#include "imu.h"
#include "trim.h"

#define F_PWM_RUEDA   20000     // Hz, arriba del rango audible
#define F_PWM_KICK    20000
#define RES_PWM       10        // bits, duty 0 a 1023
#define DUTY_MAX      ((1 << RES_PWM) - 1)

// Zona muerta del motor. Abajo de PCT_MIN la llanta no arranca, asi que
// cualquier mv distinto de cero se lleva al rango DUTY_MIN a DUTY_MAX.
// Sin esto la llanta lenta de una curva se queda quieta y el robot pivotea.
// En el simulador no hace falta porque el motor virtual no tiene zona muerta.
#define PCT_MIN       25        // TODO medir el duty donde arranca cada llanta
#define DUTY_MIN      (DUTY_MAX * PCT_MIN / 100)

// Si una llanta gira al reves, poner su INV en 1
#define INV_L         0
#define INV_R         1

// Canal del TB6612 para el yugo, B (U3). TODO confirmar en el robot
#define PIN_K_PWM     PIN_PWMB
#define PIN_K_IN1     PIN_BIN1
#define PIN_K_IN2     PIN_BIN2
#define PCT_KICK      70        // PWM maximo del motor TT

static bool     pateando = false;
static uint32_t t_ini_kick = 0, t_kick = 0;

static void rueda(uint8_t pin_in1, uint8_t pin_in2, uint8_t pin_inh, int mv, bool hab)
{
    if (mv > MV_MAX)  mv = MV_MAX;
    if (mv < -MV_MAX) mv = -MV_MAX;
    uint32_t duty = DUTY_MIN + (uint32_t)abs(mv) * (DUTY_MAX - DUTY_MIN) / MV_MAX;

    digitalWrite(pin_inh, hab ? HIGH : LOW);
    if (!hab || mv == 0) {
        ledcWrite(pin_in1, 0);      // los dos lados bajos, freno si INH esta en alto
        ledcWrite(pin_in2, 0);
    } else if (mv > 0) {
        ledcWrite(pin_in2, 0);
        ledcWrite(pin_in1, duty);
    } else {
        ledcWrite(pin_in1, 0);
        ledcWrite(pin_in2, duty);
    }
}

// Freno corto del TB6612, IN1 = IN2 = 1
static void kick_freno()
{
    ledcWrite(PIN_K_PWM, 0);
    digitalWrite(PIN_K_IN1, HIGH);
    digitalWrite(PIN_K_IN2, HIGH);
    pateando = false;
}

void salida_init()
{
    pinMode(PIN_M1_INH, OUTPUT);
    pinMode(PIN_M2_INH, OUTPUT);
    digitalWrite(PIN_M1_INH, LOW);
    digitalWrite(PIN_M2_INH, LOW);
    ledcAttach(PIN_M1_IN1, F_PWM_RUEDA, RES_PWM);
    ledcAttach(PIN_M1_IN2, F_PWM_RUEDA, RES_PWM);
    ledcAttach(PIN_M2_IN1, F_PWM_RUEDA, RES_PWM);
    ledcAttach(PIN_M2_IN2, F_PWM_RUEDA, RES_PWM);
    ledcWrite(PIN_M1_IN1, 0);
    ledcWrite(PIN_M1_IN2, 0);
    ledcWrite(PIN_M2_IN1, 0);
    ledcWrite(PIN_M2_IN2, 0);

    pinMode(PIN_K_IN1, OUTPUT);
    pinMode(PIN_K_IN2, OUTPUT);
    ledcAttach(PIN_K_PWM, F_PWM_KICK, RES_PWM);
    kick_freno();
    pinMode(PIN_STBY, OUTPUT);
    digitalWrite(PIN_STBY, HIGH);
}

// Se llama cada 20 ms, asi que el golpe dura t_kick con unos 20 ms de error
void salida_motores(int mv_l, int mv_r, uint8_t flags, uint8_t nivel)
{
    bool hab = !(flags & SF_FAILSAFE);
    // Trim por llanta y sentido (trim.h), antes de invertir el cableado.
    // Va aqui y no en la mezcla para que corrija en relativo, en cancha y en
    // el auto ajuste, y para que el simulador siga igual.
    trim_aplicar(&mv_l, &mv_r);
    if (INV_L) mv_l = -mv_l;
    if (INV_R) mv_r = -mv_r;
    rueda(PIN_M1_IN1, PIN_M1_IN2, PIN_M1_INH, mv_l, hab);
    rueda(PIN_M2_IN1, PIN_M2_IN2, PIN_M2_INH, mv_r, hab);

    // El golpe se corta al cumplir el tiempo o si se pierde el enlace
    if (pateando && (!hab || millis() - t_ini_kick >= t_kick)) {
        kick_freno();
    }
}

void salida_golpe(uint16_t kick_ms)
{
    LOG("golpe %u ms", kick_ms);
    t_kick = kick_ms;
    t_ini_kick = millis();
    pateando = true;
    digitalWrite(PIN_K_IN1, HIGH);
    digitalWrite(PIN_K_IN2, LOW);
    ledcWrite(PIN_K_PWM, DUTY_MAX * PCT_KICK / 100);
}

void salida_calibrar()
{
    LOG("calibrar IMU");
    imu_calibrar();
}
#endif
