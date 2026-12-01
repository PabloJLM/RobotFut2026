#pragma once
#include <stdint.h>

#define MV_MAX       1000   // escala de mv_l y mv_r, igual que docs/sim_protocol.md
#define PASO_RAMPA   60     // TODO maximo cambio de mv por ciclo de 20 ms, 0 a 1000 en unos 330 ms

// Mezcla diferencial por angulo del joystick. x e y en -127 a 127, nivel 0 a N_NIVELES - 1.
// Adelante va recto, al ladear curva cada vez mas cerrado y solo de lado gira suave. Con fuerte gira en su lugar.
// Deja sp_l y sp_r en -MV_MAX a MV_MAX.
// Con fuerte (boton de nivel sostenido) usa la curva cerrada, sin el gira en su lugar.
void mezcla(int8_t x, int8_t y, uint8_t nivel, bool fuerte, int *sp_l, int *sp_r);
// Porcentaje de velocidad maxima del nivel
int nivel_pct(uint8_t nivel);
// Acerca mv a sp como maximo PASO_RAMPA por llamada
int rampa(int mv, int sp);
