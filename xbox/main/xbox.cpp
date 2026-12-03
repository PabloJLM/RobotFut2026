// Firmware del robot con control Xbox (modelo 1914) por BLE con Bluepad32.
// No usa ESP-NOW ni el mando. Solo modo relativo, con asistencia de rumbo
// por IMU para ir recto sobre +y.
//
// Controles
//   RT        avance, 0 a 127 en y
//   LT        freno y reversa, se resta a RT, con la rampa frena y luego va atras
//   LX        giro, x
//   RB        golpe de T_KICK_MS
//   B         alterna el nivel de velocidad
//   Y         calibra la IMU
//   LB        alterna la asistencia de rumbo
//
// Failsafe. Sin control conectado los motores van a cero sin rampa.
#include "sdkconfig.h"
#include <Arduino.h>
#include <Bluepad32.h>
#include "protocol.h"
#include "log.h"
#include "control.h"
#include "cancha.h"
#include "salida.h"
#include "imu.h"
#include "deriva.h"
#include "trim.h"

#define T_CICLO_MS   20       // control a 50 Hz
#define T_LOG_MS     1000
#define T_KICK_MS    300      // igual que T_KICK_DEF_MS del mando. TODO ajustar
#define NIVEL_INI    1
#define ASIST_INI    1

// Rangos de Bluepad32. Ejes -511 a 512, gatillos 0 a 1023.
#define EJE_MAX      512
#define GAT_MAX      1023
#define ZM_EJE       13       // zona muerta de x en -127 a 127, la misma del mando
#define ZM_GAT       13       // zona muerta de cada gatillo en 0 a 127

static ControllerPtr pad = nullptr;
static bool     pad_nuevo = false;      // recien conectado, toma los botones como referencia
static uint16_t btn_ant = 0;

static uint8_t  nivel = NIVEL_INI;
static uint8_t  asist_hab = ASIST_INI;
static int8_t   pv_x = 0, pv_y = 0;
static int      mv_l = 0, mv_r = 0;
static bool     golpeando = false;
static uint32_t t_golpe = 0;
static bool     asist = false;
static uint32_t t_ciclo = 0, t_log = 0;

// Botones en una mascara propia, asi el flanco se saca con una resta de bits
#define B_RB  0x01
#define B_B   0x02
#define B_Y   0x04
#define B_LB  0x08

static void onConnected(ControllerPtr c)
{
    if (pad != nullptr) return;     // solo un control
    ControllerProperties p = c->getProperties();
    LOG("control conectado %s VID 0x%04x PID 0x%04x", c->getModelName().c_str(), p.vendor_id, p.product_id);
    pad = c;
    pad_nuevo = true;
}

static void onDisconnected(ControllerPtr c)
{
    if (pad == c) {
        LOG("control desconectado");
        pad = nullptr;
    }
}

// Escala v de 0 a v_max a 0 a 127, con zona muerta zm y reescalado para que no salte
static int escalar(int v, int v_max, int zm)
{
    int s = v < 0 ? -1 : 1;
    int o = abs(v) * 127 / v_max;
    if (o > 127) o = 127;
    if (o < zm) return 0;
    return s * (o - zm) * 127 / (127 - zm);
}

static uint16_t leer_botones(ControllerPtr c)
{
    return (c->r1() ? B_RB : 0) | (c->b() ? B_B : 0) | (c->y() ? B_Y : 0) | (c->l1() ? B_LB : 0);
}

// Flancos de los botones. Al conectar toma los botones como referencia,
// asi un boton apretado al vincular no golpea ni calibra.
static void eventos(uint16_t btn, uint32_t ahora)
{
    if (pad_nuevo) {
        btn_ant = btn;
        pad_nuevo = false;
    }
    uint16_t sube = btn & ~btn_ant;
    btn_ant = btn;

    // El yugo se apaga al cumplir T_KICK_MS, limitado a T_KICK_MAX_MS
    uint32_t t_kick = T_KICK_MS > T_KICK_MAX_MS ? T_KICK_MAX_MS : T_KICK_MS;
    if (golpeando && (ahora - t_golpe >= t_kick)) {
        golpeando = false;
        salida_yugo(false);
    }
    if ((sube & B_RB) && !golpeando) {          // otro golpe durante uno se ignora
        golpeando = true;
        t_golpe = ahora;
        salida_yugo(true);
    }
    if (sube & B_B) {
        nivel = (nivel + 1) % N_NIVELES;
        LOG("nivel %u", nivel);
    }
    if (sube & B_Y) salida_calibrar();
    if (sube & B_LB) {
        asist_hab = !asist_hab;
        LOG("asistencia %u", asist_hab);
    }
}

static void ciclo(uint32_t ahora)
{
    bool ok = pad && pad->isConnected();

    // Motores en cero en el ciclo anterior, la deriva se mide con el robot quieto
    deriva_actualizar(mv_l == 0 && mv_r == 0, T_CICLO_MS * 0.001f);

    if (!ok) {
        pv_x = 0;
        pv_y = 0;
        mv_l = 0;                   // failsafe, a cero sin rampa
        mv_r = 0;
        asist = false;
        asistencia_reset();
        if (golpeando) {            // sin control el yugo se apaga
            golpeando = false;
            salida_yugo(false);
        }
        salida_motores(0, 0, SF_FAILSAFE, 0);
        return;
    }

    eventos(leer_botones(pad), ahora);
    // y = RT - LT, cada gatillo con su zona muerta
    int y = escalar(pad->throttle(), GAT_MAX, ZM_GAT) - escalar(pad->brake(), GAT_MAX, ZM_GAT);
    if (y > 127)  y = 127;
    if (y < -127) y = -127;
    pv_y = (int8_t)y;
    pv_x = (int8_t)escalar(pad->axisX(), EJE_MAX, ZM_EJE);

    int sp_l, sp_r;
    mezcla(pv_x, pv_y, nivel, pad->b(), &sp_l, &sp_r);   // B sostenido es fuerte, como DOWN en el mando

    // Asistencia solo con y distinta de cero, x en zona muerta y la IMU calibrada
    imu_t im;
    bool imu_ok = deriva_leer(&im) && (im.flags & IMU_CALIBRADA);
    asist = asist_hab && imu_ok && pv_y != 0 && pv_x == 0;
    if (asist) asistencia(im.yaw, im.gz, &sp_l, &sp_r);
    else       asistencia_reset();

    mv_l = rampa(mv_l, sp_l);
    mv_r = rampa(mv_r, sp_r);
    salida_motores(mv_l, mv_r, (asist ? SF_ASIST : 0) | SF_ENLACE, nivel);
}

void setup()
{
    trim_init();
    salida_init();
    imu_actualizar();               // abre el UART de la IMU
    BP32.setup(&onConnected, &onDisconnected, true);
    BP32.enableVirtualDevice(false);
    BP32.enableBLEService(false);
    LOG("robot xbox listo, BT %s", BP32.localBdAddress() ? "ok" : "ERROR");
}

void loop()
{
    uint32_t ahora = millis();
    BP32.update();
    imu_actualizar();

    if (ahora - t_ciclo >= T_CICLO_MS) {
        t_ciclo = ahora;
        ciclo(ahora);
    }

    if (ahora - t_log >= T_LOG_MS) {
        t_log = ahora;
        imu_t im;
        bool hay_imu = deriva_leer(&im);
        LOG("pad %d x %d y %d nivel %u asist %u/%u mv_l %d mv_r %d imu %d cal %d yaw %d gz %d",
            pad != nullptr, pv_x, pv_y, nivel, asist_hab, asist, mv_l, mv_r,
            hay_imu, hay_imu ? im.flags : 0, hay_imu ? im.yaw : 0, hay_imu ? im.gz : 0);
    }
    delay(1);                       // cede el CPU a las otras tareas
}
