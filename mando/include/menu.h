#pragma once
#include "entradas.h"
#include "config.h"

enum {
    IT_TKICK,
    IT_NIVEL,
    IT_ASIST,
    IT_CONTROL,     // relativo al robot o a la cancha
    IT_ROBOT,       // elige entre las MAC guardadas
    IT_BUSCAR,      // busca robots y guarda uno
    IT_CAL,
    IT_TRIM,        // ajuste manual de llantas
    IT_AUTO,        // auto ajuste de llantas con la IMU
    IT_INVX,
    IT_INVY,
    IT_OTA,
    IT_N
};

typedef enum {
    MENU_NADA,
    MENU_CAL,       // pedir calibracion de la IMU
    MENU_ROBOT,     // cambio el robot activo
    MENU_BUSCAR,    // entrar a buscar robots
    MENU_OTA,       // entrar a modo OTA
    MENU_TRIM,      // entrar al ajuste manual de llantas
    MENU_AUTO       // entrar al auto ajuste de llantas
} menu_accion_t;

void          menu_entrar();
// up_corto pasa a la siguiente opcion, down_corto cambia o ejecuta la opcion
menu_accion_t menu_actualizar(const entradas_t *e, config_t *c, bool up_corto, bool down_corto);
uint8_t       menu_item();
