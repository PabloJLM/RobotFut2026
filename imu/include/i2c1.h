// I2C1 maestro a 400 kHz en PB6 SCL y PB7 SDA
#ifndef I2C1_H
#define I2C1_H
#include <stdint.h>

void i2c1_init(void);
// Devuelven 0 si salio bien, -1 si hubo NACK o tiempo agotado
int i2c1_escribir(uint8_t dir, uint8_t reg, uint8_t val);
int i2c1_leer(uint8_t dir, uint8_t reg, uint8_t *buf, uint8_t n);

#endif
