#include <Arduino.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_now.h>
#include "enlace.h"

#define N_COLA  8

static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
static rx_robot_t   cola[N_COLA];
static uint8_t      cab = 0, ini = 0;   // cola circular, si se llena pisa la mas vieja

static uint8_t mac_robot[6];
static bool    hay_robot = false;

// Corre en la tarea de WiFi. Solo copia el dato a la cola.
static void cb_rx(const esp_now_recv_info_t *info, const uint8_t *data, int len)
{
    if (len != sizeof(pkt_robot_t)) {
        return;
    }
    portENTER_CRITICAL(&mux);
    rx_robot_t *s = &cola[cab];
    memcpy(s->mac, info->src_addr, 6);
    memcpy(&s->p, data, sizeof(pkt_robot_t));
    s->rssi = info->rx_ctrl ? info->rx_ctrl->rssi : 0;
    s->t = millis();
    cab = (cab + 1) % N_COLA;
    if (cab == ini) ini = (ini + 1) % N_COLA;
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
    return true;
}

void enlace_set_robot(const uint8_t *mac)
{
    if (hay_robot) {
        esp_now_del_peer(mac_robot);
        hay_robot = false;
    }
    if (mac == NULL) return;

    esp_now_peer_info_t peer = {};
    memcpy(peer.peer_addr, mac, 6);
    peer.channel = WIFI_CANAL;
    peer.ifidx = WIFI_IF_STA;
    peer.encrypt = false;
    if (esp_now_add_peer(&peer) == ESP_OK) {
        memcpy(mac_robot, mac, 6);
        hay_robot = true;
    }
}

void enlace_enviar(const pkt_mando_t *p)
{
    if (!hay_robot) return;
    esp_now_send(mac_robot, (const uint8_t *)p, sizeof(pkt_mando_t));
}

bool enlace_leer(rx_robot_t *r)
{
    bool ok = false;
    portENTER_CRITICAL(&mux);
    if (ini != cab) {
        *r = cola[ini];
        ini = (ini + 1) % N_COLA;
        ok = true;
    }
    portEXIT_CRITICAL(&mux);
    return ok;
}

void enlace_parar()
{
    esp_now_deinit();
    hay_robot = false;
    WiFi.mode(WIFI_OFF);
}
