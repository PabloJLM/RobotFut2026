// Reloj del sistema y base de tiempo
#ifndef RELOJ_H
#define RELOJ_H
#include <stdint.h>

void reloj_init(void);          // 80 MHz, MSI afinado con el LSE y PLL
uint32_t ms(void);              // milisegundos desde el arranque
uint8_t reloj_lse_ok(void);     // 1 si el LSE arranco y afina al MSI

#endif
