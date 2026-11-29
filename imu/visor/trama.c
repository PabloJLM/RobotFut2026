#include <string.h>
#include "trama.h"
#include "crc8.h"     // el mismo del firmware, imu/src/crc8.c

static int16_t leer_i16(const uint8_t *p) { return (int16_t)(p[0] | (p[1] << 8)); }

int trama_byte(parser_t *p, uint8_t b, trama_t *t)
{
    if (p->n == 0) {
        if (b == 0xAA) p->buf[p->n++] = b;
        else p->basura++;
        return 0;
    }
    if (p->n == 1) {
        if (b == 0x55) p->buf[p->n++] = b;
        else if (b != 0xAA) { p->n = 0; p->basura += 2; }   // con 0xAA se queda esperando 0x55
        return 0;
    }
    p->buf[p->n++] = b;
    if (p->n < TRAMA_LEN) return 0;

    p->n = 0;
    if (crc8(&p->buf[2], 9) != p->buf[11]) { p->err_crc++; return 0; }

    t->flags = p->buf[2];
    t->gz  = leer_i16(&p->buf[3]);
    t->yaw = leer_i16(&p->buf[5]);
    t->ax  = leer_i16(&p->buf[7]);
    t->ay  = leer_i16(&p->buf[9]);
    memcpy(t->crudo, p->buf, TRAMA_LEN);
    p->ok++;
    return 1;
}
