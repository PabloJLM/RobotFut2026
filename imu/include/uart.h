// USART1 hacia la S3 (PA9 TX, PA10 RX) y USART2 al puerto virtual del ST-Link (PA2 TX, PA15 RX).
// 115200 8N1. Envio sin bloquear, un byte por llamada a uart_servicio.
#ifndef UART_H
#define UART_H
#include <stdint.h>

#define UART_S3   0
#define UART_USB  1

void uart_init(void);
void uart_enviar(uint8_t u, const uint8_t *buf, uint8_t n);   // copia, maximo 16 bytes
void uart_servicio(void);                                       // llamar seguido en el lazo
int  uart_leer(uint8_t u);                                      // byte recibido o -1

#endif
