// CRC-8, polinomio 0x07, valor inicial 0x00, sin reflejar (CRC-8/SMBUS)
#ifndef CRC8_H
#define CRC8_H
#include <stdint.h>

uint8_t crc8(const uint8_t *buf, uint8_t n);

#endif
