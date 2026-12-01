// Auto ajuste del trim con la IMU. El robot va adelante y atras en lazo
// abierto, mide cuanto gira y corrige el trim hasta ir recto en los dos sentidos.
// Necesita como un metro libre hacia adelante y hacia atras.
#pragma once
#include <stdint.h>

// TODO ajustar con el robot real
#define MV_AUTO        700     // mv de prueba, 0 a 1000
#define T_ARRANQUE_MS  400     // no mide mientras acelera
#define T_FASE_MS      1300    // duracion de cada tramo
#define T_PAUSA_MS     800     // detenido entre tramos
#define N_ITER_AUTO    6       // vueltas maximas por sentido
#define GIRO_OK           1.0f    // grados/s, abajo de esto ya va recto
#define PEND_INI       1.5f    // grados/s por cada por ciento de trim, primera estimacion
#define PASO_MAX_AUTO  10      // por ciento maximo de cambio por vuelta

// Arranca de cero, llamar al entrar el mando en TRIM_AUTO
void    autotrim_iniciar();
// Vuelve a libre, al salir el mando de TRIM_AUTO o en failsafe
void    autotrim_parar();
// Un ciclo de 20 ms. imu_ok con la IMU calibrada, gz en 0.1 grados/s ya corregido.
// Deja las ordenes en sp_l y sp_r.
void    autotrim_ciclo(bool imu_ok, int16_t gz, int *sp_l, int *sp_r);
uint8_t autotrim_estado();
uint8_t autotrim_iter();
