#include <Arduino.h>
#include <math.h>
#include "protocol.h"
#include "autotrim.h"
#include "trim.h"
#include "log.h"

typedef struct {
    float c_ant, r_ant;     // vuelta anterior, trim y giro medido
    bool  hay_ant;
    bool  listo;
    float pend;
    int   mejor;            // trim con el menor giro visto
    float r_mejor;
} sentido_t;

static uint8_t   est = AUTO_LIBRE;
static uint8_t   iter = 0;
static bool      en_pausa = false;
static uint32_t  t_ini = 0;
static float     suma = 0.0f;
static int       n = 0;
static sentido_t s_adel, s_atras;

static void sentido_ini(sentido_t *s)
{
    s->hay_ant = false;
    s->listo = false;
    s->pend = PEND_INI;
    s->r_mejor = 1e9f;
}

void autotrim_iniciar()
{
    sentido_ini(&s_adel);
    sentido_ini(&s_atras);
    s_adel.mejor = trim_adel();
    s_atras.mejor = trim_atras();
    iter = 0;
    est = AUTO_ADEL;
    en_pausa = true;            // empieza con una pausa para que el robot este quieto
    t_ini = millis();
    LOG("auto trim inicia, adel %d atras %d", trim_adel(), trim_atras());
}

void autotrim_parar()
{
    if (est == AUTO_ADEL || est == AUTO_ATRAS) LOG("auto trim cancelado");
    est = AUTO_LIBRE;
}

uint8_t autotrim_estado() { return est; }
uint8_t autotrim_iter()   { return iter; }

// r es el giro de la trayectoria hacia la izquierda en grados/s, y crece con
// el trim. Se busca r = 0 con el metodo de la secante.
//   adelante, trayectoria a la izquierda es giro antihorario, r = gz
//   atras, trayectoria a la izquierda es giro horario, r = -gz
// La pendiente se estima con las dos ultimas vueltas, si sale rara se usa PEND_INI.
static int corregir(sentido_t *s, int c, float r)
{
    if (fabsf(r) < s->r_mejor) {
        s->r_mejor = fabsf(r);
        s->mejor = c;
    }
    if (fabsf(r) < GIRO_OK) {
        s->listo = true;
        return c;
    }
    if (s->hay_ant && fabsf(c - s->c_ant) >= 1.0f) {
        float p = (r - s->r_ant) / (c - s->c_ant);
        if (p > 0.3f && p < 6.0f) s->pend = p;
    }
    s->c_ant = c;
    s->r_ant = r;
    s->hay_ant = true;
    float paso = -r / s->pend;
    if (paso > PASO_MAX_AUTO)  paso = PASO_MAX_AUTO;
    if (paso < -PASO_MAX_AUTO) paso = -PASO_MAX_AUTO;
    int d = (int)lroundf(paso);
    if (d == 0) d = (r > 0) ? -1 : 1;
    return c + d;
}

static void terminar()
{
    bool ok = s_adel.listo && s_atras.listo;
    // Sin converger se queda con el mejor valor que se midio
    trim_poner(s_adel.listo ? trim_adel() : s_adel.mejor,
               s_atras.listo ? trim_atras() : s_atras.mejor);
    est = ok ? AUTO_OK : AUTO_NO_CONV;
    LOG("auto trim %s, adel %d atras %d", ok ? "ok" : "sin converger", trim_adel(), trim_atras());
}

// Secuencia. pausa, adelante, pausa, atras, y otra vuelta. Ir y volver deja
// al robot mas o menos en el mismo lugar. Un sentido que ya va recto se
// sigue recorriendo para regresar, pero ya no se corrige.
void autotrim_ciclo(bool imu_ok, int16_t gz, int *sp_l, int *sp_r)
{
    *sp_l = 0;
    *sp_r = 0;
    if (est != AUTO_ADEL && est != AUTO_ATRAS) return;
    if (!imu_ok) {
        est = AUTO_SIN_IMU;
        LOG("auto trim sin IMU");
        return;
    }

    uint32_t t = millis() - t_ini;
    if (en_pausa) {
        if (t >= T_PAUSA_MS) {
            en_pausa = false;
            t_ini = millis();
            suma = 0.0f;
            n = 0;
        }
        return;
    }

    bool adel = (est == AUTO_ADEL);
    int mv = adel ? MV_AUTO : -MV_AUTO;
    *sp_l = mv;
    *sp_r = mv;
    if (t >= T_ARRANQUE_MS) {
        suma += gz * 0.1f;
        n++;
    }
    if (t < T_FASE_MS) return;

    // Fin del tramo
    float gz_m = n > 0 ? suma / n : 0.0f;
    if (adel) {
        if (!s_adel.listo) {
            int c = corregir(&s_adel, trim_adel(), gz_m);
            trim_poner(c, trim_atras());
        }
        LOG("auto %u adel gz %.2f trim %d", iter, gz_m, trim_adel());
        est = AUTO_ATRAS;
    } else {
        if (!s_atras.listo) {
            int c = corregir(&s_atras, trim_atras(), -gz_m);
            trim_poner(trim_adel(), c);
        }
        LOG("auto %u atras gz %.2f trim %d", iter, gz_m, trim_atras());
        iter++;
        est = AUTO_ADEL;
        if ((s_adel.listo && s_atras.listo) || iter >= N_ITER_AUTO) {
            terminar();
            *sp_l = 0;
            *sp_r = 0;
            return;
        }
    }
    en_pausa = true;
    t_ini = millis();
    *sp_l = 0;
    *sp_r = 0;
}
