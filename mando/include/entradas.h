#pragma once
#include <stdint.h>

typedef struct {
    bool   up;
    bool   down;
    int8_t x;       // -127 a 127, positivo a la derecha
    int8_t y;       // -127 a 127, positivo adelante
} entradas_t;

void entradas_init();
void entradas_leer(entradas_t *e);
