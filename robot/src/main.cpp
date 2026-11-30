// Firmware del robot Robofut 2026, PCB de control ESP32-S3
// Enlace con failsafe, llantas, golpe, IMU, asistencia de rumbo, control de
// cancha y ajuste de llantas desde el mando, manual o automatico.
#include <Arduino.h>
#include <WiFi.h>
#include "protocol.h"
#include "log.h"
#include "enlace.h"
#include "control.h"
#include "salida.h"
#include "imu.h"
#include "cancha.h"
#include "deriva.h"
#include "trim.h"
#include "autotrim.h"
#include "ble.h"

#define T_CICLO_MS  20      // control a 50 Hz
#define T_LOG_MS    1000
#define TAU_GZ_TEL  0.3f    // s, filtro del gz que se manda al mando

static pkt_robot_t tel = {};
static int      mv_l = 0, mv_r = 0;
static bool     failsafe = true;
static uint8_t  kick_ref = 0, cal_ref = 0, trim_ref = 0;
static uint8_t  trim_modo_ant = TRIM_NORMAL;
static float    gz_tel = 0.0f;
static bool     ajustando = false;   // el mando esta en ajuste de llantas, telemetria mas rapida
static bool     golpeando = false;
static uint32_t t_golpe = 0, t_kick = 0;
static uint32_t t_ciclo = 0, t_tel = 0, t_log = 0, t_ble = 0;
static int8_t   log_x = 0, log_y = 0;
static uint8_t  log_ctrl = 0, log_asist = 0;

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
    if (c->trim_id != trim_ref) {
        trim_ref = c->trim_id;
        trim_comando(c->trim_cmd, c->trim_v_adel, c->trim_v_atras);
    }
}

static void ciclo(uint32_t ahora)
{
    pkt_mando_t c;
    uint32_t t_rx;
    bool hay = enlace_ultimo(&c, &t_rx);
    // millis() y no ahora, porque t_rx puede ser posterior a ahora
    bool ok_mando = hay && (c.ver == PROTO_VER) && (millis() - t_rx < T_FAILSAFE_MS);
    if (!ok_mando) failsafe = true;     // asi al volver el mando toma sus contadores de referencia

    // PC por BLE, ajuste de llantas sin mando. Siempre relativo y sin asistencia.
    // El mando con el joystick fuera del centro le gana a la PC.
    int8_t bx, by;
    uint8_t bniv, bmodo;
    bool pc = ble_mando(&bx, &by, &bniv, &bmodo) && !(ok_mando && (c.x != 0 || c.y != 0));
    if (pc) {
        if (!ok_mando) memset(&c, 0, sizeof(c));
        c.x = bx;
        c.y = by;
        c.nivel = bniv;
        c.trim_modo = bmodo;
        c.asist = 0;
        c.control = CTRL_RELATIVO;
    }
    uint8_t bc;
    int8_t ba, br;
    if (ble_trim(&bc, &ba, &br)) trim_comando(bc, ba, br);
    bool ok = ok_mando || pc;

    // Motores en cero en el ciclo anterior, la deriva se mide con el robot quieto
    deriva_actualizar(mv_l == 0 && mv_r == 0, T_CICLO_MS * 0.001f);

    bool en_cancha = false, asist = false;
    if (!ok) {
        failsafe = true;
        mv_l = 0;                   // failsafe, a cero sin rampa
        mv_r = 0;
        cancha_reset();
        asistencia_reset();
        autotrim_parar();
        trim_modo_ant = TRIM_NORMAL;
        ajustando = false;
    } else {
        // Los eventos (golpe, calibrar, trim) solo vienen del mando
        if (ok_mando) {
            if (failsafe) {
                kick_ref = c.kick_id;
                cal_ref = c.cal_id;
                trim_ref = c.trim_id;
                failsafe = false;
            }
            eventos(&c, ahora);
        }
        log_x = c.x;
        log_y = c.y;
        log_ctrl = c.control;
        log_asist = c.asist;
        imu_t im;
        bool imu_ok = deriva_leer(&im) && (im.flags & IMU_CALIBRADA);
        int sp_l, sp_r;

        // El auto ajuste arranca al entrar el mando en TRIM_AUTO y se cancela al salir
        if (c.trim_modo == TRIM_AUTO && trim_modo_ant != TRIM_AUTO) autotrim_iniciar();
        if (c.trim_modo != TRIM_AUTO && trim_modo_ant == TRIM_AUTO) autotrim_parar();
        trim_modo_ant = c.trim_modo;
        ajustando = (c.trim_modo != TRIM_NORMAL);

        if (c.trim_modo == TRIM_AUTO) {
            cancha_reset();
            asistencia_reset();
            autotrim_ciclo(imu_ok, im.gz, &sp_l, &sp_r);
        } else {
            // Modo cancha solo con la IMU calibrada, si no cae a relativo.
            // En ajuste manual siempre relativo, para ver el robot en lazo abierto.
            en_cancha = (c.control == CTRL_CANCHA) && imu_ok && c.trim_modo == TRIM_NORMAL;
            if (en_cancha) {
                cancha(c.x, c.y, c.nivel, im.yaw, im.gz, &sp_l, &sp_r);
            } else {
                cancha_reset();
                mezcla(c.x, c.y, c.nivel, &sp_l, &sp_r);
            }
            // Asistencia en relativo con el toggle del mando y la IMU calibrada.
            // Solo con Y distinta de cero y X en zona muerta, el mando ya aplica
            // la zona muerta, asi que X en zona muerta es x == 0.
            // En cancha el rumbo ya lo controla cancha() con la IMU.
            // En ajuste manual va apagada para ver el robot sin correccion.
            asist = c.asist && c.trim_modo == TRIM_NORMAL && imu_ok && !en_cancha
                    && c.y != 0 && c.x == 0;
            if (asist) asistencia(im.yaw, im.gz, &sp_l, &sp_r);
            else       asistencia_reset();
        }
        mv_l = rampa(mv_l, sp_l);
        mv_r = rampa(mv_r, sp_r);
    }

    uint8_t flags = (asist ? SF_ASIST : 0) | (ok ? SF_ENLACE : 0) | (!ok ? SF_FAILSAFE : 0);
    salida_motores(mv_l, mv_r, flags, ok ? c.nivel : 0);
    tel.flags = (ok ? RF_ENLACE : 0) | (en_cancha ? RF_CANCHA : 0) | (asist ? RF_ASIST : 0);

    imu_t im;
    if (deriva_leer(&im)) gz_tel += (im.gz - gz_tel) * (T_CICLO_MS * 0.001f) / TAU_GZ_TEL;
    else                  gz_tel = 0.0f;
}

void setup()
{
    Serial.begin(115200);
    trim_init();
    salida_init();
    imu_actualizar();               // en robot abre el UART de la IMU
    bool ok = enlace_init();
    ble_init();
    LOG("robot listo, MAC %s, canal %u, esp-now %s",
        WiFi.macAddress().c_str(), WIFI_CANAL, ok ? "ok" : "ERROR");
    tel.ver = PROTO_VER;
}

void loop()
{
    uint32_t ahora = millis();
    imu_actualizar();
    ble_actualizar();

    if (ahora - t_ciclo >= T_CICLO_MS) {
        t_ciclo = ahora;
        ciclo(ahora);
    }

    if (ahora - t_tel >= (ajustando ? T_TX_ROBOT_AJ_MS : T_TX_ROBOT_MS)) {
        t_tel = ahora;
        tel.seq++;
        imu_t im;
        uint8_t f = tel.flags & (RF_ENLACE | RF_CANCHA | RF_ASIST);
        if (deriva_leer(&im)) {
            tel.yaw = im.yaw;
            if (im.flags & IMU_CALIBRADA)  f |= RF_IMU_OK;
            if (im.flags & IMU_CALIBRANDO) f |= RF_CALIBRANDO;
        } else {
            tel.yaw = 0;
        }
        tel.flags = f;
        tel.trim_adel = trim_adel();
        tel.trim_atras = trim_atras();
        tel.auto_est = autotrim_estado();
        tel.auto_iter = autotrim_iter();
        tel.gz = (int16_t)lroundf(gz_tel);
        enlace_telemetria(&tel);
    }

    if (ble_conectado() && ahora - t_ble >= T_BLE_TEL_MS) {
        t_ble = ahora;
        imu_t im;
        bool hay_imu = deriva_leer(&im);
        char l[96];
        snprintf(l, sizeof(l), "T,%lu,%d,%d,%u,%d,%d,%u,%u,%d,%d", (unsigned long)ahora,
                 hay_imu ? im.yaw : 0, hay_imu ? im.gz : 0, hay_imu ? im.flags : 0,
                 trim_adel(), trim_atras(), autotrim_estado(), autotrim_iter(), mv_l, mv_r);
        ble_telem(l);
    }

    if (ahora - t_log >= T_LOG_MS) {
        t_log = ahora;
        imu_t im;
        bool hay_imu = deriva_leer(&im);
        LOG("rf %d x %d y %d ctrl %u asist %u flags %02X mv_l %d mv_r %d imu %d cal %d yaw %d gz %d sesgo %.1f trim %d %d auto %u",
            !failsafe, log_x, log_y, log_ctrl, log_asist, tel.flags, mv_l, mv_r,
            hay_imu, hay_imu ? im.flags : 0, hay_imu ? im.yaw : 0, hay_imu ? im.gz : 0,
            deriva_sesgo(), trim_adel(), trim_atras(), autotrim_estado());
    }
}
