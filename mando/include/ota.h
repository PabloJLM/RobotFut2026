#pragma once

// Red y clave del modo OTA. TODO cambiar la clave, minimo 8 caracteres
#define OTA_SSID     "robofut-mando"
#define OTA_USUARIO  "admin"
#define OTA_CLAVE    "robofut26"
#define OTA_URL      "192.168.4.1/update"

void ota_iniciar();
void ota_loop();
