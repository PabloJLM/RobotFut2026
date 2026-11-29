#include <WiFi.h>
#include <WebServer.h>
#include <HTTPUpdateServer.h>
#include "ota.h"
#include "enlace.h"

static WebServer        server(80);
static HTTPUpdateServer actualizador;

// Apaga ESP-NOW, levanta un AP propio y sirve la pagina de subida.
// HTTPUpdateServer escribe en la particion OTA libre y reinicia al terminar.
void ota_iniciar()
{
    enlace_parar();
    WiFi.mode(WIFI_AP);
    WiFi.softAP(OTA_SSID, OTA_CLAVE);

    actualizador.setup(&server, "/update", OTA_USUARIO, OTA_CLAVE);
    server.on("/", HTTP_GET, []() {
        server.sendHeader("Location", "/update");
        server.send(302);
    });
    server.begin();
}

void ota_loop()
{
    server.handleClient();
}
