// Decodificador de la trama de 12 bytes de la IMU, docs/sim_protocol.md
#ifndef TRAMA_H
#define TRAMA_H
#include <stdint.h>

#define TRAMA_LEN        12
#define FLAG_CALIBRADA   0x01
#define FLAG_CALIBRANDO  0x02

typedef struct {
    uint8_t flags;
    int16_t gz;          // 0.1 dps
    int16_t yaw;         // 0.01 grados
    int16_t ax, ay;      // mg
    uint8_t crudo[TRAMA_LEN];
} trama_t;

typedef struct {
    uint8_t  buf[TRAMA_LEN];
    int      n;
    uint32_t ok;         // tramas validas
    uint32_t err_crc;    // tramas con crc malo
    uint32_t basura;     // bytes descartados buscando cabecera
} parser_t;

// Mete un byte. Devuelve 1 cuando completa una trama valida en t.
int trama_byte(parser_t *p, uint8_t b, trama_t *t);

#endif
