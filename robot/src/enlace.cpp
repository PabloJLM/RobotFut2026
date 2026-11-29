#include <Arduino.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_now.h>
#include "enlace.h"

static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
static pkt_mando_t  rx_buf;
static uint32_t     t_rx = 0;
static bool         hay_rx = false;

// Corre en la tarea de WiFi. Solo copia el dato.
static void cb_rx(const esp_now_recv_info_t *info, const uint8_t *data, int len)
{
    if (len != sizeof(pkt_mando_t)) {
        return;
    }
    portENTER_CRITICAL(&mux);
    memcpy(&rx_buf, data, sizeof(pkt_mando_t));
    t_rx = millis();
    hay_rx = true;
    portEXIT_CRITICAL(&mux);
}

bool enlace_init()
{
    WiFi.mode(WIFI_STA);
    WiFi.disconnect();
    esp_wifi_set_channel(WIFI_CANAL, WIFI_SECOND_CHAN_NONE);

    if (esp_now_init() != ESP_OK) {
        return false;
    }
    esp_now_register_recv_cb(cb_rx);

    esp_now_peer_info_t peer = {};
    memcpy(peer.peer_addr, MAC_BROADCAST, 6);
    peer.channel = WIFI_CANAL;
    peer.ifidx = WIFI_IF_STA;
    peer.encrypt = false;
    return esp_now_add_peer(&peer) == ESP_OK;
}

bool enlace_ultimo(pkt_mando_t *p, uint32_t *t)
{
    bool ok;
    portENTER_CRITICAL(&mux);
    *p = rx_buf;
    *t = t_rx;
    ok = hay_rx;
    portEXIT_CRITICAL(&mux);
    return ok;
}

void enlace_telemetria(const pkt_robot_t *p)
{
    esp_now_send(MAC_BROADCAST, (const uint8_t *)p, sizeof(pkt_robot_t));
}
