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
#include "robots.h"
#include "buscar.h"

#define T_COMBO_MS  1000    // UP y DOWN juntos para entrar o salir del menu
#define T_OLED_MS   100
#define T_TELEM_MS  600     // tres paquetes de telemetria perdidos

typedef enum { MODO_JUEGO, MODO_MENU, MODO_BUSCAR, MODO_OTA, MODO_TRIM, MODO_AUTO } modo_t;

static modo_t      modo = MODO_JUEGO;
static config_t    cfg;
static pkt_mando_t tx = {};
static entradas_t  ent = {}, ent_ant = {};

static pkt_robot_t telem = {};            // ultima telemetria del robot activo
static uint32_t    t_telem = 0;
static bool        hay_telem = false;

static bool     yugo_on = false;          // el yugo se enciende y apaga con UP
static bool     giro_con_down = false;    // se giro con DOWN sostenido, no cambia el nivel
static uint32_t t_tx = 0, t_oled = 0, t_combo = 0;
static bool     combo_activo = false;
static bool     combo_usado = false;     // el combo ya actuo, espera soltar los dos
static bool     down_cancelado = false;  // UP se presiono mientras DOWN estaba abajo
static bool     up_sucio = false;        // el otro boton se toco durante la pulsacion
static bool     down_sucio = false;
static bool     trim_adel_sel = true;    // ajuste manual, true corrige adelante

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
            } else if (modo == MODO_BUSCAR || modo == MODO_TRIM || modo == MODO_AUTO) {
                modo = MODO_MENU;           // al salir de auto el robot se detiene solo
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
    if (ent.down && !ent_ant.down) {
        down_cancelado = ent.up;
        giro_con_down = false;
    }
    if (ent.down && (ent.x != 0 || ent.y != 0)) giro_con_down = true;
    if (ent.up && ent.down) down_cancelado = true;
    if (modo != MODO_JUEGO || combo_usado) return;

    if (ent.up && !ent_ant.up && !ent.down) {
        yugo_on = !yugo_on;
    }
    if (!ent.down && ent_ant.down) {
        if (!down_cancelado && !giro_con_down) {
            cfg.nivel = (cfg.nivel + 1) % N_NIVELES;
            config_guardar(&cfg);
        }
        down_cancelado = false;
    }
}

// Pulsacion corta. Un boton que se suelta sin que el otro se haya tocado
// mientras estaba presionado. Asi el combo UP y DOWN no cuenta como corta.
static void botones_cortos(bool *up_corto, bool *down_corto)
{
    if (ent.up && !ent_ant.up)     up_sucio = ent.down;
    if (ent.down && !ent_ant.down) down_sucio = ent.up;
    if (ent.up && ent.down) {
        up_sucio = true;
        down_sucio = true;
    }
    *up_corto   = !ent.up && ent_ant.up && !up_sucio;
    *down_corto = !ent.down && ent_ant.down && !down_sucio;
}

// Ajuste manual. El sentido a corregir es el ultimo en que se movio el robot.
// UP lleva la trayectoria a la izquierda y DOWN a la derecha, TRIM_PASO por pulsacion.
static void botones_trim(bool up_corto, bool down_corto)
{
    if (tx.y > 0) trim_adel_sel = true;
    if (tx.y < 0) trim_adel_sel = false;
    uint8_t cmd = 0;
    if (up_corto)   cmd = trim_adel_sel ? TRIM_ADEL_IZQ : TRIM_ATRAS_IZQ;
    if (down_corto) cmd = trim_adel_sel ? TRIM_ADEL_DER : TRIM_ATRAS_DER;
    if (cmd) {
        tx.trim_cmd = cmd;
        tx.trim_id++;
    }
}

// Apunta el enlace al robot activo del diccionario
static void usar_robot_activo()
{
    int8_t act = robots_activo();
    enlace_set_robot(act < 0 ? NULL : robots_mac(act));
    hay_telem = false;
}

// Vacia la cola de recepcion. Solo la telemetria del robot activo cuenta
// para el enlace. En modo buscar todas las MAC van a la lista.
static void procesar_rx()
{
    rx_robot_t r;
    int8_t act = robots_activo();
    while (enlace_leer(&r)) {
        if (r.p.ver != PROTO_VER) continue;
        if (modo == MODO_BUSCAR) buscar_agregar(r.mac, r.rssi);
        if (act >= 0 && memcmp(r.mac, robots_mac(act), 6) == 0) {
            telem = r.p;
            t_telem = r.t;
            hay_telem = true;
        }
    }
}

static void enviar(uint32_t ahora)
{
    if (ahora - t_tx < T_TX_MANDO_MS) return;
    t_tx = ahora;

    // En el ajuste manual se maneja igual que en juego
    bool juego = (modo == MODO_JUEGO || modo == MODO_TRIM);
    tx.ver    = PROTO_VER;
    tx.seq++;
    tx.x      = juego ? ent.x : 0;      // en el menu el robot queda quieto
    tx.y      = juego ? ent.y : 0;
    tx.btn    = (juego ? ((ent.up ? BTN_UP : 0) | (ent.down ? BTN_DOWN : 0)) : 0)
              | (yugo_on ? BTN_YUGO : 0);
    tx.t_kick = cfg.t_kick;
    tx.nivel  = cfg.nivel;
    tx.asist  = cfg.asist;
    tx.control = cfg.control;
    tx.trim_modo = (modo == MODO_TRIM) ? TRIM_MANUAL : (modo == MODO_AUTO) ? TRIM_AUTO : TRIM_NORMAL;
    enlace_enviar(&tx);
}

void setup()
{
    Serial.begin(115200);
    pinMode(PIN_LED1, OUTPUT);
    pinMode(PIN_LED2, OUTPUT);
    digitalWrite(PIN_LED1, LOW);
    digitalWrite(PIN_LED2, LOW);

    config_cargar(&cfg);
    entradas_init();
    entradas_invertir(cfg.inv_x, cfg.inv_y);
    if (!pantalla_init()) Serial.println("OLED no responde");
    if (!enlace_init())   Serial.println("error al iniciar ESP-NOW");
    robots_cargar();
    usar_robot_activo();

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
        bool up_corto, down_corto;
        botones_cortos(&up_corto, &down_corto);
        botones_juego();
        if (modo == MODO_MENU) {
            menu_accion_t acc = menu_actualizar(&ent, &cfg, up_corto, down_corto);
            entradas_invertir(cfg.inv_x, cfg.inv_y);
            if (acc == MENU_CAL) {
                tx.cal_id++;
            } else if (acc == MENU_ROBOT) {
                usar_robot_activo();
            } else if (acc == MENU_BUSCAR) {
                buscar_iniciar();
                modo = MODO_BUSCAR;
                up_corto = false;           // que la misma pulsacion no actue en buscar
                down_corto = false;
            } else if (acc == MENU_TRIM) {
                trim_adel_sel = true;
                modo = MODO_TRIM;
                up_corto = false;
                down_corto = false;
            } else if (acc == MENU_AUTO) {
                modo = MODO_AUTO;
            } else if (acc == MENU_OTA) {
                config_guardar(&cfg);
                ota_iniciar();
                modo = MODO_OTA;
            }
        }
        if (modo == MODO_BUSCAR) {
            buscar_accion_t acc = buscar_actualizar(&ent, up_corto, down_corto);
            if (acc == BUSCAR_GUARDAR) {
                robots_agregar(buscar_mac(buscar_sel()));
                usar_robot_activo();
                modo = MODO_MENU;
            } else if (acc == BUSCAR_SALIR) {
                modo = MODO_MENU;
            }
        }
        if (modo == MODO_TRIM) botones_trim(up_corto, down_corto);
        if (modo != MODO_OTA) {
            procesar_rx();
            enviar(ahora);
        }
    }

    if (ahora - t_oled >= T_OLED_MS) {
        t_oled = ahora;
        bool rf_ok = hay_telem && (millis() - t_telem < T_TELEM_MS);  // t_telem puede ser posterior a ahora
        if (modo == MODO_JUEGO)       pantalla_juego(rf_ok, &telem, &cfg, yugo_on);
        else if (modo == MODO_MENU)   pantalla_menu(menu_item(), &cfg, rf_ok, &telem, ent.x, ent.y);
        else if (modo == MODO_BUSCAR) pantalla_buscar();
        else if (modo == MODO_TRIM)   pantalla_trim(rf_ok, &telem, trim_adel_sel);
        else if (modo == MODO_AUTO)   pantalla_auto(rf_ok, &telem);
        else                          pantalla_ota();
    }

    ent_ant = ent;
}
