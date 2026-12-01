#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "pantalla.h"
#include "pines.h"
#include "menu.h"
#include "ota.h"
#include "robots.h"
#include "buscar.h"

// La OLED tiene muertas las lineas de abajo. Solo se usan las de arriba,
// ALTO_UTIL pixeles, en N_FILAS filas de texto de 8 pixeles. El resto se
// tapa con un liston solido.
#define ALTO_UTIL   40
#define N_FILAS     (ALTO_UTIL / 8)
#define FILA(n)     ((n) * 8)
#define FILAS_MENU  (N_FILAS - 1)   // filas del menu debajo del titulo
#define FILAS_BUSCAR (N_FILAS - 2)  // filas de MAC entre titulo y pie

static Adafruit_SSD1306 oled(128, 64, &Wire, -1);

static void liston()
{
    oled.fillRect(0, ALTO_UTIL, 128, 64 - ALTO_UTIL, SSD1306_WHITE);
}

// Primer elemento visible para que el seleccionado quede en la ventana
static uint8_t ventana(uint8_t sel, uint8_t filas)
{
    return (sel < filas) ? 0 : sel - filas + 1;
}

bool pantalla_init()
{
    Wire.begin(PIN_SDA, PIN_SCL);
    Wire.setClock(400000);
    // periphBegin en false para no reiniciar Wire con los pines por defecto
    if (!oled.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR, true, false)) {
        return false;
    }
    oled.setRotation(2);            // pantalla montada al reves, 180 grados
    oled.setTextColor(SSD1306_WHITE);
    oled.setTextSize(1);
    oled.clearDisplay();
    liston();
    oled.display();
    return true;
}

// Flecha del rumbo. Con yaw 0 apunta hacia arriba y gira antihorario
// con yaw positivo, igual que el robot visto desde arriba.
static void flecha(int16_t yaw_cd)
{
    const int cx = 17, cy = ALTO_UTIL / 2 - 1, r = 13, rc = 5;
    float th = yaw_cd * 0.01f * DEG_TO_RAD;
    float ux = -sinf(th), uy = -cosf(th);

    int x1 = cx + ux * r,          y1 = cy + uy * r;
    int x0 = cx - ux * r * 0.6f,   y0 = cy - uy * r * 0.6f;
    oled.drawCircle(cx, cy, r + 4, SSD1306_WHITE);
    oled.drawLine(x0, y0, x1, y1, SSD1306_WHITE);

    // Cabeza, dos lineas a +-150 grados de la direccion
    for (int s = -1; s <= 1; s += 2) {
        float a = th + s * 150.0f * DEG_TO_RAD;
        oled.drawLine(x1, y1, x1 - sinf(a) * rc, y1 - cosf(a) * rc, SSD1306_WHITE);
    }
}

void pantalla_juego(bool rf_ok, const pkt_robot_t *r, const config_t *c, bool yugo)
{
    oled.clearDisplay();

    bool enlace = rf_ok && (r->flags & RF_ENLACE);
    bool imu_ok = enlace && (r->flags & RF_IMU_OK);

    int8_t act = robots_activo();
    if (act < 0) {
        oled.setCursor(0, FILA(0));
        oled.print("SIN ROBOT");
        oled.setCursor(0, FILA(2));
        oled.print("UP+DOWN 1s = MENU");
        oled.setCursor(0, FILA(3));
        oled.print("luego Buscar robot");
        liston();
        oled.display();
        return;
    }

    if (imu_ok) {
        flecha(r->yaw);
    } else {
        oled.setCursor(0, FILA(2));
        oled.print(enlace ? "IMU--" : "SIN RF");
    }

    // Columna derecha, 14 caracteres desde x = 40
    const int x = 40;
    oled.setCursor(x, FILA(0));
    oled.printf("%s Nivel %u", enlace ? "RF OK" : "RF --", c->nivel + 1);
    // Asistencia y modo de control. CAN activo, can pedido pero el robot
    // lo esta aplicando en relativo porque la IMU no esta calibrada.
    oled.setCursor(x, FILA(1));
    if (!c->asist)                              oled.print("Asis off");
    else if (enlace && (r->flags & RF_ASIST))   oled.print("Asis ACT");
    else                                        oled.print("Asis on ");
    if (c->control != CTRL_CANCHA)              oled.print(" REL");
    else if (enlace && (r->flags & RF_CANCHA))  oled.print(" CAN");
    else                                        oled.print(" can");
    oled.setCursor(x, FILA(2));
    oled.print(yugo ? "YUGO ON" : "Yugo off");
    oled.setCursor(x, FILA(3));
    if (enlace && (r->flags & RF_CALIBRANDO)) {
        oled.print("CAL...");
    } else {
        const uint8_t *m = robots_mac(act);
        oled.printf("R%d %02X:%02X", act + 1, m[4], m[5]);
    }
    if (imu_ok) {
        oled.setCursor(x, FILA(4));
        oled.printf("Yaw %+6.1f", r->yaw * 0.01f);
    }
    liston();
    oled.display();
}

// Arriba muestra x e y del joystick en vivo. Derecha debe dar x positivo
// y adelante y positivo, si no, se invierte el eje en el menu.
void pantalla_menu(uint8_t item, const config_t *c, bool rf_ok, const pkt_robot_t *r,
                   int8_t jx, int8_t jy)
{
    oled.clearDisplay();
    oled.setCursor(0, FILA(0));
    oled.printf("M%u/%u x%+4d y%+4d", item + 1, IT_N, jx, jy);

    uint8_t primero = ventana(item, FILAS_MENU);
    for (uint8_t i = primero; i < IT_N && i < primero + FILAS_MENU; i++) {
        oled.setCursor(0, FILA(1 + i - primero));
        oled.print(i == item ? ">" : " ");
        switch (i) {
        case IT_TKICK: oled.printf("T kick  %4u ms", c->t_kick); break;
        case IT_NIVEL: oled.printf("Nivel   %u", c->nivel + 1); break;
        case IT_ASIST: oled.printf("Asist   %s", c->asist ? "ON" : "off"); break;
        case IT_CONTROL: oled.printf("Control %s", c->control == CTRL_CANCHA ? "cancha" : "relativo"); break;
        case IT_ROBOT: {
            int8_t act = robots_activo();
            if (act < 0) {
                oled.print("Robot   ninguno");
            } else {
                const uint8_t *m = robots_mac(act);
                oled.printf("R%d %02X:%02X:%02X:%02X:%02X:%02X",
                            act + 1, m[0], m[1], m[2], m[3], m[4], m[5]);
            }
            break;
        }
        case IT_BUSCAR: oled.printf("Buscar robot  %u/%u", robots_n(), N_ROBOTS); break;
        case IT_INVX:  oled.printf("Inv X   %s", c->inv_x ? "si" : "no"); break;
        case IT_INVY:  oled.printf("Inv Y   %s", c->inv_y ? "si" : "no"); break;
        case IT_CAL:
            if (rf_ok && (r->flags & RF_CALIBRANDO)) oled.print("Calibrando...");
            else oled.printf("Calibrar IMU %s", (rf_ok && (r->flags & RF_IMU_OK)) ? "ok" : "--");
            break;
        case IT_TRIM:
            if (rf_ok) oled.printf("Ajuste A%+d R%+d", r->trim_adel, r->trim_atras);
            else       oled.print("Ajuste manual");
            break;
        case IT_AUTO:  oled.print("Auto ajuste IMU"); break;
        case IT_OTA:   oled.print("Modo OTA"); break;
        }
    }
    liston();
    oled.display();
}

void pantalla_buscar()
{
    oled.clearDisplay();
    uint8_t n = buscar_n();
    uint8_t sel = buscar_sel();

    oled.setCursor(0, FILA(0));
    if (n > 0) oled.printf("BUSCAR %u/%u %ddBm", sel + 1, n, buscar_rssi(sel));
    else       oled.print("BUSCAR ROBOT");

    if (n == 0) {
        oled.setCursor(0, FILA(1));
        oled.print("Escuchando...");
        oled.setCursor(0, FILA(2));
        oled.print("Enciende el robot");
    }
    uint8_t primero = ventana(sel, FILAS_BUSCAR);
    for (uint8_t i = primero; i < n && i < primero + FILAS_BUSCAR; i++) {
        const uint8_t *m = buscar_mac(i);
        oled.setCursor(0, FILA(1 + i - primero));
        oled.printf("%s%02X:%02X:%02X:%02X:%02X:%02X", i == sel ? ">" : " ",
                    m[0], m[1], m[2], m[3], m[4], m[5]);
    }
    oled.setCursor(0, FILA(N_FILAS - 1));
    oled.print("UP sig  DOWN guardar");
    liston();
    oled.display();
}

// Por ciento de duty de cada llanta con el trim t, igual que robot/src/trim.cpp
static int duty_l(int8_t t) { return t > 0 ? 100 - t : 100; }
static int duty_r(int8_t t) { return t < 0 ? 100 + t : 100; }

// Ajuste manual. Se maneja con el joystick sin asistencia. UP y DOWN corrigen
// el sentido marcado, que es el ultimo en que se movio el robot.
void pantalla_trim(bool rf_ok, const pkt_robot_t *r, bool adel)
{
    bool enlace = rf_ok && (r->flags & RF_ENLACE);
    oled.clearDisplay();
    oled.setCursor(0, FILA(0));
    oled.print("AJUSTE MANUAL");
    if (!enlace) {
        oled.setCursor(0, FILA(2));
        oled.print("SIN RF");
    } else {
        // Duty de cada llanta en por ciento. El trim positivo frena la izquierda.
        oled.setCursor(0, FILA(1));
        oled.printf("%sAdel  L%3d R%3d", adel ? ">" : " ", duty_l(r->trim_adel), duty_r(r->trim_adel));
        oled.setCursor(0, FILA(2));
        oled.printf("%sAtras L%3d R%3d", adel ? " " : ">", duty_l(r->trim_atras), duty_r(r->trim_atras));
        oled.setCursor(0, FILA(3));
        if (r->flags & RF_IMU_OK) oled.printf("gz %+5.1f dps", r->gz * 0.1f);
        else                      oled.print("gz --, IMU sin cal");
    }
    oled.setCursor(0, FILA(4));
    oled.print("UP izq  DOWN der");
    liston();
    oled.display();
}

// Auto ajuste. El robot va adelante y atras solo, hay que dejarle espacio.
void pantalla_auto(bool rf_ok, const pkt_robot_t *r)
{
    bool enlace = rf_ok && (r->flags & RF_ENLACE);
    oled.clearDisplay();
    oled.setCursor(0, FILA(0));
    oled.print("AUTO AJUSTE");
    oled.setCursor(0, FILA(1));
    if (!enlace) oled.print("SIN RF");
    else switch (r->auto_est) {
        case AUTO_ADEL:    oled.printf("Adelante, vuelta %u", r->auto_iter + 1); break;
        case AUTO_ATRAS:   oled.printf("Atras, vuelta %u", r->auto_iter + 1); break;
        case AUTO_OK:      oled.print("LISTO, va recto"); break;
        case AUTO_NO_CONV: oled.print("Sin converger"); break;
        case AUTO_SIN_IMU: oled.print("Sin IMU, calibra"); break;
        default:           oled.print("Esperando robot"); break;
    }
    if (enlace) {
        oled.setCursor(0, FILA(2));
        oled.printf("Ad %d/%d At %d/%d", duty_l(r->trim_adel), duty_r(r->trim_adel),
                    duty_l(r->trim_atras), duty_r(r->trim_atras));
        oled.setCursor(0, FILA(3));
        if (r->flags & RF_IMU_OK) oled.printf("gz %+5.1f dps", r->gz * 0.1f);
        else                      oled.print("IMU sin calibrar");
    }
    oled.setCursor(0, FILA(4));
    oled.print("UP+DOWN 1s salir");
    liston();
    oled.display();
}

void pantalla_ota()
{
    oled.clearDisplay();
    oled.setCursor(0, FILA(0));
    oled.print("OTA " OTA_SSID);
    oled.setCursor(0, FILA(1));
    oled.print("Clave " OTA_CLAVE);
    oled.setCursor(0, FILA(2));
    oled.print(OTA_URL);
    oled.setCursor(0, FILA(3));
    oled.print("Usuario " OTA_USUARIO);
    oled.setCursor(0, FILA(4));
    oled.print("UP+DOWN 1s salir");
    liston();
    oled.display();
}
