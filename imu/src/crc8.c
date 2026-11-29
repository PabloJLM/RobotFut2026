#include "crc8.h"

// Bit a bit, sin tabla. Para 9 bytes a 100 Hz sobra.
uint8_t crc8(const uint8_t *buf, uint8_t n)
{
    uint8_t crc = 0x00;
    for (uint8_t i = 0; i < n; i++) {
        crc ^= buf[i];
        for (uint8_t b = 0; b < 8; b++)
            crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x07) : (uint8_t)(crc << 1);
    }
    return crc;
}
