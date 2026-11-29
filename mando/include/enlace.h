#pragma once
#include "protocol.h"

typedef struct {
    uint8_t     mac[6];     // quien la mando
    pkt_robot_t p;
    int8_t      rssi;       // dBm
    uint32_t    t;          // millis al recibir
} rx_robot_t;

bool enlace_init();
// Cambia el robot al que se mandan los comandos. NULL deja de mandar.
void enlace_set_robot(const uint8_t *mac);
void enlace_enviar(const pkt_mando_t *p);
// Saca la trama mas vieja de la cola. false si no hay.
bool enlace_leer(rx_robot_t *r);
void enlace_parar();
