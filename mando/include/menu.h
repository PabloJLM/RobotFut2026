#pragma once
#include "entradas.h"
#include "config.h"

enum {
    IT_TKICK,
    IT_NIVEL,
    IT_ASIST,
    IT_CAL,
    IT_OTA,
    IT_N
};

typedef enum {
    MENU_NADA,
    MENU_CAL,       // pedir calibracion de la IMU
    MENU_OTA        // entrar a modo OTA
} menu_accion_t;

void          menu_entrar();
menu_accion_t menu_actualizar(const entradas_t *e, config_t *c);
uint8_t       menu_item();
