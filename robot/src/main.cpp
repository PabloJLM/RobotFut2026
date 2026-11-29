// Firmware del robot Robofut 2026, PCB de control ESP32-S3
// Fase 1, enlace con failsafe. Mezcla y rampa calculadas, sin manejar drivers.
#include <Arduino.h>
#include <WiFi.h>
#include "protocol.h"
#include "log.h"
#include "enlace.h"
#include "control.h"
#include "salida.h"
#include "imu.h"
#include "cancha.h"

#define T_CICLO_MS  20      // control a 50 Hz
#define T_LOG_MS    1000

static pkt_robot_t tel = {};
static int      mv_l = 0, mv_r = 0;
static bool     failsafe = true;
static uint8_t  kick_ref = 0, cal_ref = 0;
static bool     golpeando = false;
static uint32_t t_golpe = 0, t_kick = 0;
static uint32_t t_ciclo = 0, t_tel = 0, t_log = 0;

// Al salir del failsafe toma los contadores de eventos como referencia,
// asi no golpea ni calibra solo por vincularse o reconectarse.
static void eventos(const pkt_mando_t *c, uint32_t ahora)
{
    if (golpeando && (ahora - t_golpe >= t_kick)) {
        golpeando = false;
    }
    if (c->kick_id != kick_ref) {
        kick_ref = c->kick_id;
        if (!golpeando) {           // otro golpe durante uno se ignora
            t_kick = c->t_kick > T_KICK_MAX_MS ? T_KICK_MAX_MS : c->t_kick;
            t_golpe = ahora;
            golpeando = true;
            salida_golpe(t_kick);
        }
    }
    if (c->cal_id != cal_ref) {
        cal_ref = c->cal_id;
        salida_calibrar();
    }
}

static void ciclo(uint32_t ahora)
{
    pkt_mando_t c;
    uint32_t t_rx;
    bool hay = enlace_ultimo(&c, &t_rx);
    // millis() y no ahora, porque t_rx puede ser posterior a ahora
    bool ok = hay && (c.ver == PROTO_VER) && (millis() - t_rx < T_FAILSAFE_MS);

    bool en_cancha = false;
    if (!ok) {
        failsafe = true;
        mv_l = 0;                   // failsafe, a cero sin rampa
        mv_r = 0;
        cancha_reset();
    } else {
        if (failsafe) {
            kick_ref = c.kick_id;
            cal_ref = c.cal_id;
            failsafe = false;
        }
        eventos(&c, ahora);
        // Modo cancha solo con la IMU calibrada, si no cae a relativo
        imu_t im;
        en_cancha = (c.control == CTRL_CANCHA) && imu_leer(&im) && (im.flags & IMU_CALIBRADA);
        int sp_l, sp_r;
        if (en_cancha) {
            cancha(c.x, c.y, c.nivel, im.yaw, im.gz, &sp_l, &sp_r);
        } else {
            cancha_reset();
            mezcla(c.x, c.y, c.nivel, &sp_l, &sp_r);
        }
        mv_l = rampa(mv_l, sp_l);
        mv_r = rampa(mv_r, sp_r);
    }

    uint8_t flags = (ok ? SF_ENLACE : 0) | (failsafe ? SF_FAILSAFE : 0);
    salida_motores(mv_l, mv_r, flags, ok ? c.nivel : 0);
    tel.flags = (ok ? RF_ENLACE : 0) | (en_cancha ? RF_CANCHA : 0);
}

void setup()
{
    Serial.begin(115200);
    salida_init();
    bool ok = enlace_init();
    LOG("robot listo, MAC %s, canal %u, esp-now %s",
        WiFi.macAddress().c_str(), WIFI_CANAL, ok ? "ok" : "ERROR");
    tel.ver = PROTO_VER;
}

void loop()
{
    uint32_t ahora = millis();
    imu_actualizar();

    if (ahora - t_ciclo >= T_CICLO_MS) {
        t_ciclo = ahora;
        ciclo(ahora);
    }

    if (ahora - t_tel >= T_TX_ROBOT_MS) {
        t_tel = ahora;
        tel.seq++;
        imu_t im;
        uint8_t f = tel.flags & (RF_ENLACE | RF_CANCHA);
        if (imu_leer(&im)) {
            tel.yaw = im.yaw;
            if (im.flags & IMU_CALIBRADA)  f |= RF_IMU_OK;
            if (im.flags & IMU_CALIBRANDO) f |= RF_CALIBRANDO;
        } else {
            tel.yaw = 0;
        }
        tel.flags = f;
        enlace_telemetria(&tel);
    }

    if (ahora - t_log >= T_LOG_MS) {
        t_log = ahora;
        LOG("MAC %s rf %d mv_l %d mv_r %d", WiFi.macAddress().c_str(),
            !failsafe, mv_l, mv_r);
    }
}
