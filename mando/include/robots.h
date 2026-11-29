// Diccionario de robots vinculados, maximo N_ROBOTS, guardado en NVS
#pragma once
#include <stdint.h>

#define N_ROBOTS  2

void           robots_cargar();
uint8_t        robots_n();
const uint8_t *robots_mac(uint8_t i);
int8_t         robots_activo();             // -1 si no hay ninguno
void           robots_set_activo(uint8_t i);
// Agrega la MAC y la deja activa. Si ya hay N_ROBOTS reemplaza la que no
// esta activa. Si ya existia solo la activa. Devuelve el indice.
uint8_t        robots_agregar(const uint8_t *mac);
