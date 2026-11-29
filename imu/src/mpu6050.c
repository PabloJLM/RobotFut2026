// Registros del MPU-6000/6050 Register Map RM-MPU-6000A-00 rev 4.2
#include "mpu6050.h"
#include "i2c1.h"

#define MPU_DIR          0x68
#define REG_SMPLRT_DIV   0x19
#define REG_CONFIG       0x1A
#define REG_GYRO_CONFIG  0x1B
#define REG_ACCEL_CONFIG 0x1C
#define REG_ACCEL_XOUT_H 0x3B
#define REG_PWR_MGMT_1   0x6B
#define REG_WHO_AM_I     0x75

int mpu_init(void)
{
    uint8_t id;
    if (i2c1_leer(MPU_DIR, REG_WHO_AM_I, &id, 1) || id != 0x68) return -1;
    if (i2c1_escribir(MPU_DIR, REG_PWR_MGMT_1, 0x01)) return -1;    // despierta, reloj PLL del giro X
    if (i2c1_escribir(MPU_DIR, REG_CONFIG, 0x03)) return -1;        // DLPF 44 Hz giro, 1 kHz interno
    if (i2c1_escribir(MPU_DIR, REG_SMPLRT_DIV, 0x01)) return -1;    // 1 kHz / 2 = 500 Hz
    if (i2c1_escribir(MPU_DIR, REG_GYRO_CONFIG, 0x10)) return -1;   // FS_SEL 2, +-1000 dps
    if (i2c1_escribir(MPU_DIR, REG_ACCEL_CONFIG, 0x00)) return -1;  // AFS_SEL 0, +-2 g
    return 0;
}

int mpu_leer(mpu_t *m)
{
    uint8_t b[14];   // ax ay az temp gx gy gz, big endian
    if (i2c1_leer(MPU_DIR, REG_ACCEL_XOUT_H, b, 14)) return -1;
    m->ax = (int16_t)((b[0]  << 8) | b[1]);
    m->ay = (int16_t)((b[2]  << 8) | b[3]);
    m->az = (int16_t)((b[4]  << 8) | b[5]);
    m->gx = (int16_t)((b[8]  << 8) | b[9]);
    m->gy = (int16_t)((b[10] << 8) | b[11]);
    m->gz = (int16_t)((b[12] << 8) | b[13]);
    return 0;
}
