// Correccion de la deriva del giroscopio con el robot detenido.
// El robot sabe cuando sus motores estan en cero, asi que el gz que mide
// entonces es solo sesgo del sensor. Lo estima despacio y lo resta siempre.
// Va en el robot y no en la IMU porque la IMU no sabe si los motores giran.
// Es comun a robot y robot_sim, en el simulador el sesgo queda cerca de cero.
#pragma once
#include <stdint.h>
#include "imu.h"

// TODO ajustar con el robot real
#define T_QUIETO_MS   500     // motores en cero este tiempo antes de estimar
#define GZ_QUIETO     20      // 0.1 dps, arriba de 2 dps se toma como giro real
#define TAU_SESGO_S   2.0f    // s, constante de tiempo del filtro del sesgo
#define SESGO_MAX     50.0f   // 0.1 dps, limite del sesgo estimado

// Llamar una vez por ciclo de control, con quieto en true si los motores
// estuvieron en cero en el ciclo anterior. dt en s.
void deriva_actualizar(bool quieto, float dt);
// Igual que imu_leer pero con yaw y gz ya corregidos
bool deriva_leer(imu_t *d);
// Sesgo estimado en 0.1 dps, para el log
float deriva_sesgo();
