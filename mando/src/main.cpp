// Firmware del mando Robofut 2026, Arduino Nano ESP32
#include <Arduino.h>
#include "protocol.h"
#include "pines.h"
#include "entradas.h"
#include "enlace.h"
#include "config.h"
#include "menu.h"
#include "pantalla.h"
#include "ota.h"

#define T_COMBO_MS  1000    // UP y DOWN juntos para entrar o salir del menu
#define T_OLED_MS   100

typedef enum { MODO_JUEGO, MODO_MENU, MODO_OTA } modo_t;

static modo_t      modo = MODO_JUEGO;
static config_t    cfg;
static pkt_mando_t tx = {};
static entradas_t  ent = {}, ent_ant = {};

static uint32_t t_tx = 0, t_oled = 0, t_combo = 0;
static bool     combo_activo = false;
static bool     combo_usado = false;     // el combo ya actuo, espera soltar los dos
static bool     down_cancelado = false;  // UP se presiono mientras DOWN estaba abajo

// UP y DOWN juntos por T_COMBO_MS. Actua una sola vez por pulsacion.
static void revisar_combo(uint32_t ahora)
{
    if (ent.up && ent.down) {
        if (!combo_activo) {
            combo_activo = true;
            t_combo = ahora;
        }
        if (!combo_usado && (ahora - t_combo >= T_COMBO_MS)) {
            combo_usado = true;
            if (modo == MODO_JUEGO) {
                menu_entrar();
                modo = MODO_MENU;
            } else if (modo == MODO_MENU) {
                config_guardar(&cfg);
                modo = MODO_JUEGO;
            } else {
                ESP.restart();          // salir de OTA es reiniciar
            }
        }
    } else {
        combo_activo = false;
        if (!ent.up && !ent.down) combo_usado = false;
    }
}

// UP golpea al presionar. DOWN cambia el nivel al soltar, y no lo cambia
// si en algun momento se presiono UP, para no chocar con el combo del menu.
static void botones_juego()
{
    if (ent.down && !ent_ant.down) down_cancelado = ent.up;
    if (ent.up && ent.down) down_cancelado = true;
    if (modo != MODO_JUEGO || combo_usado) return;

    if (ent.up && !ent_ant.up && !ent.down) {
        tx.kick_id++;
    }
    if (!ent.down && ent_ant.down) {
        if (!down_cancelado) {
            cfg.nivel = (cfg.nivel + 1) % N_NIVELES;
            config_guardar(&cfg);
        }
        down_cancelado = false;
    }
}

static void enviar(uint32_t ahora)
{
    if (ahora - t_tx < T_TX_MANDO_MS) return;
    t_tx = ahora;

    bool juego = (modo == MODO_JUEGO);
    tx.ver    = PROTO_VER;
    tx.seq++;
    tx.x      = juego ? ent.x : 0;      // en el menu el robot queda quieto
    tx.y      = juego ? ent.y : 0;
    tx.btn    = juego ? ((ent.up ? BTN_UP : 0) | (ent.down ? BTN_DOWN : 0)) : 0;
    tx.t_kick = cfg.t_kick;
    tx.nivel  = cfg.nivel;
    tx.asist  = cfg.asist;
    enlace_enviar(&tx);
}

void setup()
{
    Serial.begin(115200);
    pinMode(PIN_LED1, OUTPUT);
    pinMode(PIN_LED2, OUTPUT);
    digitalWrite(PIN_LED1, LOW);
    digitalWrite(PIN_LED2, LOW);

    entradas_init();
    config_cargar(&cfg);
    if (!pantalla_init()) Serial.println("OLED no responde");
    if (!enlace_init())   Serial.println("error al iniciar ESP-NOW");
    Serial.printf("mando listo, canal %u\n", WIFI_CANAL);
}

void loop()
{
    uint32_t ahora = millis();
    entradas_leer(&ent);
    revisar_combo(ahora);

    if (modo == MODO_OTA) {
        ota_loop();
    } else {
        botones_juego();
        if (modo == MODO_MENU) {
            menu_accion_t acc = menu_actualizar(&ent, &cfg);
            if (acc == MENU_CAL) {
                tx.cal_id++;
            } else if (acc == MENU_OTA) {
                config_guardar(&cfg);
                ota_iniciar();
                modo = MODO_OTA;
            }
        }
        if (modo != MODO_OTA) enviar(ahora);
    }

    if (ahora - t_oled >= T_OLED_MS) {
        t_oled = ahora;
        pkt_robot_t r;
        bool rf_ok = (modo != MODO_OTA) && enlace_robot(&r);
        if (modo == MODO_JUEGO)     pantalla_juego(rf_ok, &r, &cfg);
        else if (modo == MODO_MENU) pantalla_menu(menu_item(), &cfg, rf_ok, &r);
        else                        pantalla_ota();
    }

    ent_ant = ent;
}
