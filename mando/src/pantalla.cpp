#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "pantalla.h"
#include "pines.h"
#include "menu.h"
#include "ota.h"

static Adafruit_SSD1306 oled(128, 64, &Wire, -1);

bool pantalla_init()
{
    Wire.begin(PIN_SDA, PIN_SCL);
    Wire.setClock(400000);
    // periphBegin en false para no reiniciar Wire con los pines por defecto
    if (!oled.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR, true, false)) {
        return false;
    }
    oled.setTextColor(SSD1306_WHITE);
    oled.setTextSize(1);
    oled.clearDisplay();
    oled.display();
    return true;
}

// Flecha del rumbo. Con yaw 0 apunta hacia arriba y gira antihorario
// con yaw positivo, igual que el robot visto desde arriba.
static void flecha(int16_t yaw_cd)
{
    const int cx = 31, cy = 28, r = 22, rc = 8;
    float th = yaw_cd * 0.01f * DEG_TO_RAD;
    float ux = -sinf(th), uy = -cosf(th);

    int x1 = cx + ux * r,          y1 = cy + uy * r;
    int x0 = cx - ux * r * 0.6f,   y0 = cy - uy * r * 0.6f;
    oled.drawCircle(cx, cy, r + 3, SSD1306_WHITE);
    oled.drawLine(x0, y0, x1, y1, SSD1306_WHITE);

    // Cabeza, dos lineas a +-150 grados de la direccion
    for (int s = -1; s <= 1; s += 2) {
        float a = th + s * 150.0f * DEG_TO_RAD;
        oled.drawLine(x1, y1, x1 - sinf(a) * rc, y1 - cosf(a) * rc, SSD1306_WHITE);
    }
}

void pantalla_juego(bool rf_ok, const pkt_robot_t *r, const config_t *c)
{
    oled.clearDisplay();

    bool enlace = rf_ok && (r->flags & RF_ENLACE);
    bool imu_ok = enlace && (r->flags & RF_IMU_OK);

    if (imu_ok) {
        flecha(r->yaw);
        oled.setCursor(10, 56);
        oled.printf("%+6.1f", r->yaw * 0.01f);
    } else {
        oled.setCursor(4, 24);
        oled.print(enlace ? "IMU --" : "SIN RF");
    }

    oled.setCursor(70, 0);
    oled.print(enlace ? "RF OK" : "RF --");
    oled.setCursor(70, 12);
    oled.printf("Nivel %u", c->nivel + 1);
    oled.setCursor(70, 24);
    if (!c->asist)                              oled.print("Asis off");
    else if (enlace && (r->flags & RF_ASIST))   oled.print("Asis ACT");
    else                                        oled.print("Asis on");
    oled.setCursor(70, 36);
    oled.printf("K %u ms", c->t_kick);
    if (enlace && (r->flags & RF_CALIBRANDO)) {
        oled.setCursor(70, 48);
        oled.print("CAL...");
    }
    oled.display();
}

void pantalla_menu(uint8_t item, const config_t *c, bool rf_ok, const pkt_robot_t *r)
{
    oled.clearDisplay();
    oled.setCursor(0, 0);
    oled.print("MENU");

    for (uint8_t i = 0; i < IT_N; i++) {
        oled.setCursor(0, 10 + i * 9);
        oled.print(i == item ? ">" : " ");
        switch (i) {
        case IT_TKICK: oled.printf("T kick  %4u ms", c->t_kick); break;
        case IT_NIVEL: oled.printf("Nivel   %u", c->nivel + 1); break;
        case IT_ASIST: oled.printf("Asist   %s", c->asist ? "ON" : "off"); break;
        case IT_CAL:
            if (rf_ok && (r->flags & RF_CALIBRANDO)) oled.print("Calibrando...");
            else oled.printf("Calibrar IMU %s", (rf_ok && (r->flags & RF_IMU_OK)) ? "ok" : "--");
            break;
        case IT_OTA:   oled.print("Modo OTA"); break;
        }
    }
    oled.setCursor(0, 56);
    oled.print("UP+DOWN 1s salir");
    oled.display();
}

void pantalla_ota()
{
    oled.clearDisplay();
    oled.setCursor(0, 0);
    oled.print("MODO OTA");
    oled.setCursor(0, 12);
    oled.print("Red " OTA_SSID);
    oled.setCursor(0, 22);
    oled.print("Clave " OTA_CLAVE);
    oled.setCursor(0, 32);
    oled.print(OTA_URL);
    oled.setCursor(0, 42);
    oled.print("Usuario " OTA_USUARIO);
    oled.setCursor(0, 56);
    oled.print("UP+DOWN 1s salir");
    oled.display();
}
