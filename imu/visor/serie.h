// Puerto serie de Windows. Separado de raylib porque windows.h choca con sus nombres.
#ifndef SERIE_H
#define SERIE_H
#include <stdint.h>

int  serie_abrir(const char *puerto);            // 0 si abrio, puerto como "COM5"
void serie_cerrar(void);
int  serie_abierto(void);
int  serie_leer(uint8_t *buf, int max);          // bytes leidos, sin bloquear, -1 si se perdio el puerto
int  serie_escribir(const uint8_t *buf, int n);  // bytes escritos o -1
int  serie_listar(char nombres[][16], int max);  // cuantos COM hay, nombres como "COM5"

#endif
