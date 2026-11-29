// MPU6050 en 0x68. Giroscopio +-1000 dps (32.8 LSB por dps), acelerometro +-2 g (16384 LSB por g).
#ifndef MPU6050_H
#define MPU6050_H
#include <stdint.h>

#define MPU_LSB_DPS_X10  328      // 32.8 LSB por dps, por 10
#define MPU_LSB_G        16384

typedef struct {
    int16_t ax, ay, az;
    int16_t gx, gy, gz;
} mpu_t;

int mpu_init(void);              // 0 si respondio con WHO_AM_I 0x68
int mpu_leer(mpu_t *m);          // 0 si leyo bien

#endif
