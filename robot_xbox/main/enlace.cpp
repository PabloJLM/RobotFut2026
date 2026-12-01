// Enlace con el control por Bluepad32, sin ESP-NOW.
// Sirve el Steren GAM-200 o un Xbox, Bluepad32 los normaliza al mismo ControllerPtr.
// Arma un pkt_mando_t igual al del mando, asi el resto del firmware no cambia.
//
// Esquema, Halo Reach en vehiculo:
//   RT               avanza, analogico (si el control lo manda como boton, a tope)
//   LT               reversa, igual
//   stick izquierdo  gira, solo el eje X
//   RB               cambia giro suave o cerrado
//   B                enciende o apaga el yugo
//   A                siguiente nivel de velocidad
//   Y                calibrar IMU
// Los nombres a, b, x, y son por posicion, como en un Xbox.
#include <Arduino.h>
#include <Bluepad32.h>
#include "enlace.h"
#include <Preferences.h>
#include <uni.h>
#include "log.h"
#include "config_control.h"

#define ZM_STICK   30       // zona muerta del stick, de 512
#define ZG_GATILLO 40       // zona muerta de gatillos, de 1023
#define CTRL_DEBUG 1        // 1 imprime los valores crudos cada 200 ms

static ControllerPtr pad = nullptr;
static pkt_mando_t   tx = {};
static uint32_t      t_ult = 0;
static bool          yugo_on = false, giro_cerrado = false;
static uint8_t       nivel = 2, cal_id = 0, seq = 0;
static bool          a_ant = false, b_ant = false, y_ant = false, rb_ant = false;

// MACs vistas, las ultimas N_MACS, la mas nueva primero. Se guardan en NVS para
// poder escoger despues cual se fija en MAC_PERMITIDA.
#define N_MACS 6
static void mac_texto(const uint8_t *m, char *s)
{
    sprintf(s, "%02X:%02X:%02X:%02X:%02X:%02X", m[0], m[1], m[2], m[3], m[4], m[5]);
}

static void mac_guardar(const char *mac)
{
    Preferences pr;
    pr.begin("macs", false);
    String viejo = pr.getString("lista", "");
    String nuevo = String(mac);
    int n = 1, ini = 0;
    while (ini < (int)viejo.length() && n < N_MACS) {
        int fin = viejo.indexOf(',', ini);
        if (fin < 0) fin = viejo.length();
        String m = viejo.substring(ini, fin);
        if (m.length() && !m.equalsIgnoreCase(mac)) { nuevo += "," + m; n++; }
        ini = fin + 1;
    }
    pr.putString("lista", nuevo);
    pr.end();
}

static void mac_listar()
{
    Preferences pr;
    pr.begin("macs", true);
    String l = pr.getString("lista", "(ninguna)");
    pr.end();
    LOG("MACs vistas: %s", l.c_str());
}

static bool mac_permitida(const uint8_t *m)
{
    if (strlen(MAC_PERMITIDA) == 0) return true;
    char s[18];
    mac_texto(m, s);
    return strcasecmp(s, MAC_PERMITIDA) == 0;
}

static void on_conectado(ControllerPtr c)
{
    ControllerProperties p = c->getProperties();
    char mac[18];
    mac_texto(p.btaddr, mac);
    LOG("control %s: %s MAC %s VID=%04x PID=%04x gamepad=%d", CONTROL_NOMBRE, c->getModelName().c_str(), mac,
        p.vendor_id, p.product_id, c->isGamepad());
    if (!mac_permitida(p.btaddr)) {
        LOG("MAC no permitida, se desconecta (solo %s)", MAC_PERMITIDA);
        c->disconnect();
        return;
    }
    mac_guardar(mac);
    LOG("MAC %s guardada", mac);
    if (pad != nullptr) return;                 // un solo control
    pad = c;
}

static void on_desconectado(ControllerPtr c)
{
    if (pad == c) {
        LOG("control desconectado");
        pad = nullptr;
        yugo_on = false;
    }
}

static int8_t eje_x(int32_t v)
{
    if (v > -ZM_STICK && v < ZM_STICK) return 0;
    v = v > 0 ? (v - ZM_STICK) * 127 / (512 - ZM_STICK) : (v + ZM_STICK) * 127 / (512 - ZM_STICK);
    return (int8_t)constrain(v, -127, 127);
}

// Gatillo a 0..127. Si el control lo manda como boton, vale 127
static int gatillo(int32_t analogico, bool boton)
{
    int v = analogico > ZG_GATILLO ? (int)(analogico * 127 / 1023) : 0;
    if (boton && v < 127) v = 127;
    return v > 127 ? 127 : v;
}

static void armar(ControllerPtr c)
{
    bool a = c->a(), b = c->b(), y = c->y(), rb = c->r1();
    if (b && !b_ant)   yugo_on = !yugo_on;
    if (a && !a_ant)   nivel = (nivel + 1) % N_NIVELES;
    if (y && !y_ant)   cal_id++;
    if (rb && !rb_ant) giro_cerrado = !giro_cerrado;
    a_ant = a; b_ant = b; y_ant = y; rb_ant = rb;

    int v = gatillo(c->throttle(), c->r2()) - gatillo(c->brake(), c->l2());
    tx.ver = PROTO_VER;
    tx.seq = seq++;
    tx.x = eje_x(c->axisX());
    tx.y = (int8_t)constrain(v, -127, 127);
    tx.btn = (giro_cerrado ? BTN_DOWN : 0) | (yugo_on ? BTN_YUGO : 0);
    tx.nivel = nivel;
    tx.asist = 1;
    tx.cal_id = cal_id;
    tx.control = CTRL_RELATIVO;
    tx.trim_modo = TRIM_NORMAL;
}

bool enlace_init()
{
    BP32.setup(&on_conectado, &on_desconectado, true);
    if (strlen(MAC_PERMITIDA) > 0) {
        unsigned m[6];
        if (sscanf(MAC_PERMITIDA, "%x:%x:%x:%x:%x:%x", &m[0], &m[1], &m[2], &m[3], &m[4], &m[5]) == 6) {
            bd_addr_t a;
            for (int i = 0; i < 6; i++) a[i] = m[i];
            uni_bt_allowlist_add_addr(a);
            uni_bt_allowlist_set_enabled(true);
            LOG("solo se acepta la MAC %s", MAC_PERMITIDA);
        }
    } else {
        LOG("sin MAC fija, acepta cualquier control");
    }
    mac_listar();
    BP32.enableVirtualDevice(false);
    BP32.enableBLEService(false);
    return true;
}

void enlace_actualizar()
{
    bool nuevo = BP32.update();
    if (!pad || !pad->isConnected()) return;
    if (nuevo && pad->hasData() && pad->isGamepad()) {
        armar(pad);
#if CTRL_DEBUG
        static uint32_t t_dbg = 0;
        if (millis() - t_dbg > 200) {
            t_dbg = millis();
            LOG("LX=%d LY=%d LT=%d RT=%d btn=0x%04x misc=0x%02x -> x %d y %d nivel %u yugo %d", pad->axisX(),
                pad->axisY(), pad->brake(), pad->throttle(), pad->buttons(), pad->miscButtons(),
                tx.x, tx.y, nivel, yugo_on);
        }
#endif
    }
    // Un control BLE solo manda al cambiar algo. Mientras siga enlazado el
    // ultimo estado es vigente, el failsafe lo da la desconexion.
    t_ult = millis();
}

bool enlace_ultimo(pkt_mando_t *p, uint32_t *t)
{
    if (!pad || !pad->isConnected()) return false;
    *p = tx;
    *t = t_ult;
    return true;
}

void enlace_telemetria(const pkt_robot_t *) {}
