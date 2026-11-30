#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <esp_mac.h>
#include "protocol.h"
#include "ble.h"
#include "log.h"

#define UUID_NUS  "6E400001-B5A3-F393-E0A9-E50E24DCCA9E"
#define UUID_RX   "6E400002-B5A3-F393-E0A9-E50E24DCCA9E"
#define UUID_TX   "6E400003-B5A3-F393-E0A9-E50E24DCCA9E"
#define N_LINEA   48
#define N_COLA    4

static BLECharacteristic *tx = NULL;
static volatile bool conectado = false;
static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;

// Cola chica de lineas, el callback solo copia
static char    cola[N_COLA][N_LINEA];
static uint8_t c_ini = 0, c_n = 0;

static int8_t   pc_x = 0, pc_y = 0;
static uint8_t  pc_nivel = 0, pc_modo = TRIM_MANUAL;
static uint32_t t_pc = 0;
static bool     hay_pc = false;
static bool     cmd_pend = false;
static uint8_t  cmd = 0;
static int8_t   v_adel = 0, v_atras = 0;

class CbServer : public BLEServerCallbacks {
    void onConnect(BLEServer *s) override { conectado = true; }
    void onDisconnect(BLEServer *s) override {
        conectado = false;
        BLEDevice::startAdvertising();
    }
};

class CbRx : public BLECharacteristicCallbacks {
    void onWrite(BLECharacteristic *c) override {
        String v = c->getValue();
        portENTER_CRITICAL(&mux);
        if (c_n < N_COLA) {
            uint8_t i = (c_ini + c_n) % N_COLA;
            strlcpy(cola[i], v.c_str(), N_LINEA);
            c_n++;
        }
        portEXIT_CRITICAL(&mux);
    }
};

void ble_init()
{
    uint8_t m[6];
    esp_read_mac(m, ESP_MAC_WIFI_STA);
    char nombre[20];
    snprintf(nombre, sizeof(nombre), "robofut-%02X%02X", m[4], m[5]);
    BLEDevice::init(nombre);
    BLEDevice::setMTU(185);
    BLEServer *srv = BLEDevice::createServer();
    srv->setCallbacks(new CbServer());
    BLEService *svc = srv->createService(UUID_NUS);
    tx = svc->createCharacteristic(UUID_TX, BLECharacteristic::PROPERTY_NOTIFY);
    BLECharacteristic *rx = svc->createCharacteristic(UUID_RX,
        BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR);
    rx->setCallbacks(new CbRx());
    svc->start();
    BLEAdvertising *adv = BLEDevice::getAdvertising();
    adv->addServiceUUID(UUID_NUS);
    // Anuncio lento para quitarle poco tiempo de radio a ESP-NOW, 0.5 a 1 s
    adv->setMinInterval(800);
    adv->setMaxInterval(1600);
    BLEDevice::startAdvertising();
    LOG("BLE %s", nombre);
}

static int8_t lim(int v, int m) { return v < -m ? -m : (v > m ? m : v); }

static void procesar(const char *l)
{
    int a, b, c, d;
    if (sscanf(l, "J,%d,%d,%d,%d", &a, &b, &c, &d) == 4) {
        pc_x = lim(a, 127);
        pc_y = lim(b, 127);
        pc_nivel = c < 0 ? 0 : (c >= N_NIVELES ? N_NIVELES - 1 : c);
        pc_modo = (d == TRIM_AUTO) ? TRIM_AUTO : TRIM_MANUAL;
        t_pc = millis();
        hay_pc = true;
    } else if (sscanf(l, "P,%d,%d", &a, &b) == 2) {
        cmd = TRIM_PONER;
        v_adel = lim(a, TRIM_MAX);
        v_atras = lim(b, TRIM_MAX);
        cmd_pend = true;
    } else if (l[0] == 'Z') {
        cmd = TRIM_CERO;
        cmd_pend = true;
    }
}

void ble_actualizar()
{
    char l[N_LINEA];
    for (;;) {
        bool hay = false;
        portENTER_CRITICAL(&mux);
        if (c_n > 0) {
            memcpy(l, cola[c_ini], N_LINEA);
            c_ini = (c_ini + 1) % N_COLA;
            c_n--;
            hay = true;
        }
        portEXIT_CRITICAL(&mux);
        if (!hay) break;
        procesar(l);
    }
    if (!conectado) hay_pc = false;
}

bool ble_conectado() { return conectado; }

bool ble_mando(int8_t *x, int8_t *y, uint8_t *nivel, uint8_t *modo)
{
    if (!hay_pc || millis() - t_pc >= T_BLE_MS) return false;
    *x = pc_x;
    *y = pc_y;
    *nivel = pc_nivel;
    *modo = pc_modo;
    return true;
}

bool ble_trim(uint8_t *c, int8_t *adel, int8_t *atras)
{
    if (!cmd_pend) return false;
    cmd_pend = false;
    *c = cmd;
    *adel = v_adel;
    *atras = v_atras;
    return true;
}

void ble_telem(const char *linea)
{
    if (!conectado || !tx) return;
    tx->setValue((uint8_t *)linea, strlen(linea));
    tx->notify();
}
