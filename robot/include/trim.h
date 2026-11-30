// Trim de llantas. Compensa que un motor tenga mas fuerza que el otro.
// Se guarda en la NVS del robot y se cambia desde el mando por ESP-NOW,
// a mano con botones o con el auto ajuste (autotrim.h).
// Convencion en protocol.h. Positivo frena la llanta izquierda y lleva la
// trayectoria a la izquierda, negativo frena la derecha.
#pragma once
#include <stdint.h>

void   trim_init();
int8_t trim_adel();
int8_t trim_atras();
// Cambia y guarda en NVS
void   trim_poner(int adel, int atras);
// Comando manual del mando, TRIM_ADEL_IZQ a TRIM_CERO
void   trim_comando(uint8_t cmd, int8_t v_adel, int8_t v_atras);
// Aplica el trim a las ordenes de cada llanta segun su sentido de giro.
// Solo la capa de salida real lo usa, el simulador no tiene motores desiguales.
void   trim_aplicar(int *mv_l, int *mv_r);
