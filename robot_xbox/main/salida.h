// Capa de salida. Es lo unico que cambia entre robot y robot_sim.
#pragma once
#include <stdint.h>

// flags de salida, mismos bits que la linea S de docs/sim_protocol.md
#define SF_ASIST     0x01
#define SF_ENLACE    0x02
#define SF_FAILSAFE  0x04

void salida_init();
// Se llama cada ciclo de 20 ms con las ordenes finales
void salida_motores(int mv_l, int mv_r, uint8_t flags, uint8_t nivel);
// Enciende o apaga el yugo, sigue encendido hasta que se apague
void salida_yugo(bool on);
// Evento para pedir calibrar la IMU
void salida_calibrar();
