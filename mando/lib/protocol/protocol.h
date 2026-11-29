// Protocolo ESP-NOW entre mando y robot. Compartido por los dos firmwares.
// El robot lo usa con lib_extra_dirs = ../mando/lib
#pragma once
#include <stdint.h>

// Sube PROTO_VER si cambia cualquier estructura
#define PROTO_VER        2

// Canal WiFi del enlace. TODO definir cual de los 8 canales de la competencia
#define WIFI_CANAL       1

// Vinculacion. El robot manda su telemetria siempre a MAC_BROADCAST.
// El mando escucha esas tramas, guarda hasta 2 MAC de robots en NVS y manda
// sus comandos por unicast a la MAC activa. Asi el robot no necesita conocer
// al mando y solo recibe comandos del mando que lo vinculo.
static const uint8_t MAC_BROADCAST[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

#define T_TX_MANDO_MS    20     // mando a robot, 50 Hz
#define T_TX_ROBOT_MS    200    // robot a mando, 5 Hz
#define T_FAILSAFE_MS    150    // sin paquete valido, motores a cero

#define T_KICK_MIN_MS    50
#define T_KICK_MAX_MS    1500   // el robot recorta a este valor
#define N_NIVELES        3      // niveles de velocidad, 0 a N_NIVELES - 1

// Modo de control en pkt_mando_t.control
#define CTRL_RELATIVO    0      // adelante es hacia donde mira el robot
#define CTRL_CANCHA      1      // el joystick apunta en la cancha, yaw 0 es arriba

// Botones en pkt_mando_t.btn
#define BTN_UP           0x01
#define BTN_DOWN         0x02

// Banderas en pkt_robot_t.flags
#define RF_ASIST         0x01   // asistencia de rumbo activa en este momento
#define RF_ENLACE        0x02   // el robot recibe paquetes validos del mando
#define RF_CALIBRANDO    0x04   // la IMU esta calibrando
#define RF_IMU_OK        0x08   // la IMU esta calibrada
#define RF_CANCHA        0x10   // el robot esta aplicando el control de cancha

// kick_id y cal_id son contadores de eventos. El mando los incrementa una vez
// por evento y los repite en todos los paquetes. El robot actua cuando cambian,
// asi un paquete perdido no pierde el golpe y uno repetido no lo duplica.
// El robot toma los valores del primer paquete valido como referencia, y otra
// vez al salir del failsafe, para no golpear al vincularse o reconectarse.
typedef struct __attribute__((packed)) {
    uint8_t  ver;
    uint8_t  seq;
    int8_t   x;         // -127 a 127, positivo a la derecha
    int8_t   y;         // -127 a 127, positivo adelante
    uint8_t  btn;
    uint8_t  kick_id;
    uint16_t t_kick;    // ms
    uint8_t  nivel;     // 0 a N_NIVELES - 1
    uint8_t  asist;     // 1 asistencia habilitada
    uint8_t  cal_id;
    uint8_t  control;   // CTRL_RELATIVO o CTRL_CANCHA
} pkt_mando_t;

typedef struct __attribute__((packed)) {
    uint8_t  ver;
    uint8_t  seq;
    int16_t  yaw;       // 0.01 grados, -18000 a 18000, positivo antihorario
    uint8_t  flags;
} pkt_robot_t;
