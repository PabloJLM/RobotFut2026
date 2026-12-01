// Fuente de IMU en el robot real, trama binaria de 12 bytes por UART.
// Trama en docs/sim_protocol.md, mismo parser que imu/visor/trama.c.
//   0xAA 0x55 flags gz yaw ax ay crc8, little endian
//   crc8 sobre flags a ay (9 bytes), polinomio 0x07, inicio 0x00 (imu/src/crc8.c)
// Pines en pines.h, RX en NEO (IO38) y TX en SERVO (IO21).
#ifndef SIM_MODE
#include <Arduino.h>
#include "imu.h"
#include "pines.h"

#define BAUD_IMU      115200
#define TRAMA_LEN     12
#define CMD_CALIBRAR  0x43

static uint8_t  buf[TRAMA_LEN];
static uint8_t  n = 0;
static imu_t    dato;
static uint32_t t_dato = 0;
static bool     hay = false;
static bool     iniciado = false;

static uint8_t crc8(const uint8_t *p, uint8_t len)
{
    uint8_t crc = 0x00;
    for (uint8_t i = 0; i < len; i++) {
        crc ^= p[i];
        for (uint8_t b = 0; b < 8; b++)
            crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x07) : (uint8_t)(crc << 1);
    }
    return crc;
}

static int16_t i16(const uint8_t *p) { return (int16_t)(p[0] | (p[1] << 8)); }

static void byte_rx(uint8_t b)
{
    if (n == 0) {
        if (b == 0xAA) buf[n++] = b;
        return;
    }
    if (n == 1) {
        if (b == 0x55) buf[n++] = b;
        else if (b != 0xAA) n = 0;      // con 0xAA sigue esperando 0x55
        return;
    }
    buf[n++] = b;
    if (n < TRAMA_LEN) return;
    n = 0;
    if (crc8(&buf[2], 9) != buf[11]) return;
    dato.flags = buf[2];
    dato.gz  = i16(&buf[3]);
    dato.yaw = i16(&buf[5]);
    dato.ax  = i16(&buf[7]);
    dato.ay  = i16(&buf[9]);
    t_dato = millis();
    hay = true;
}

void imu_actualizar()
{
    if (!iniciado) {
        Serial1.begin(BAUD_IMU, SERIAL_8N1, PIN_IMU_RX, PIN_IMU_TX);
        iniciado = true;
    }
    while (Serial1.available()) byte_rx(Serial1.read());
}

bool imu_leer(imu_t *d)
{
    *d = dato;
    return hay && (millis() - t_dato < T_IMU_MS);
}

void imu_calibrar()
{
    if (iniciado) Serial1.write(CMD_CALIBRAR);
}
#endif
