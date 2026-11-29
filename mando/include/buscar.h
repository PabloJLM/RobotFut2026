// Busqueda de robots. Lista las MAC que mandan telemetria por broadcast.
#pragma once
#include <stdint.h>
#include "entradas.h"

#define N_BUSCAR  4

typedef enum {
    BUSCAR_NADA,
    BUSCAR_GUARDAR,     // guardar la MAC seleccionada
    BUSCAR_SALIR
} buscar_accion_t;

void            buscar_iniciar();
void            buscar_agregar(const uint8_t *mac, int8_t rssi);
// up_corto pasa a la siguiente MAC, down_corto guarda la seleccionada
buscar_accion_t buscar_actualizar(const entradas_t *e, bool up_corto, bool down_corto);
uint8_t         buscar_n();
uint8_t         buscar_sel();
const uint8_t  *buscar_mac(uint8_t i);
int8_t          buscar_rssi(uint8_t i);
