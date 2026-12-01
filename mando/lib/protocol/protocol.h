// Protocolo ESP-NOW entre mando y robot. Compartido por los dos firmwares.
// El robot lo usa con lib_extra_dirs = ../mando/lib
#pragma once
#include <stdint.h>

// Sube PROTO_VER si cambia cualquier estructura
#define PROTO_VER        3

// Canal WiFi del enlace. TODO definir cual de los 8 canales de la competencia
#define WIFI_CANAL       1

// Vinculacion. El robot manda su telemetria siempre a MAC_BROADCAST.
// El mando escucha esas tramas, guarda hasta 2 MAC de robots en NVS y manda
// sus comandos por unicast a la MAC activa. Asi el robot no necesita conocer
// al mando y solo recibe comandos del mando que lo vinculo.
static const uint8_t MAC_BROADCAST[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

#define T_TX_MANDO_MS    20     // mando a robot, 50 Hz
#define T_TX_ROBOT_MS    200    // robot a mando, 5 Hz
#define T_TX_ROBOT_AJ_MS 50     // robot a mando en ajuste de llantas, 20 Hz para medir el giro
#define T_FAILSAFE_MS    150    // sin paquete valido, motores a cero

#define T_KICK_MIN_MS    50
#define T_KICK_MAX_MS    1500   // el robot recorta a este valor
#define N_NIVELES        4      // niveles de velocidad, 0 a N_NIVELES - 1

// Modo de control en pkt_mando_t.control
#define CTRL_RELATIVO    0      // adelante es hacia donde mira el robot
#define CTRL_CANCHA      1      // el joystick apunta en la cancha, yaw 0 es arriba

// Botones en pkt_mando_t.btn
#define BTN_UP           0x01
#define BTN_DOWN         0x02   // sostenido en el juego, giros fuertes
#define BTN_YUGO         0x04   // estado del yugo, 1 encendido, lo conmuta UP

// Banderas en pkt_robot_t.flags
#define RF_ASIST         0x01   // asistencia de rumbo activa en este momento
#define RF_ENLACE        0x02   // el robot recibe paquetes validos del mando
#define RF_CALIBRANDO    0x04   // la IMU esta calibrando
#define RF_IMU_OK        0x08   // la IMU esta calibrada
#define RF_CANCHA        0x10   // el robot esta aplicando el control de cancha

// Ajuste de llantas en pkt_mando_t.trim_modo
#define TRIM_NORMAL      0      // juego normal
#define TRIM_MANUAL      1      // se maneja sin asistencia y se corrige con botones
#define TRIM_AUTO        2      // el robot busca solo el trim con la IMU, empieza al entrar

// Comandos de ajuste manual en pkt_mando_t.trim_cmd, uno por cada trim_id.
// IZQ mueve la trayectoria hacia la izquierda, DER hacia la derecha.
#define TRIM_ADEL_IZQ    1
#define TRIM_ADEL_DER    2
#define TRIM_ATRAS_IZQ   3
#define TRIM_ATRAS_DER   4
#define TRIM_CERO        5      // los dos trims a cero
#define TRIM_PONER       6      // pone trim_v_adel y trim_v_atras, lo usa el script de la PC
#define TRIM_PASO        5      // por ciento por comando manual
#define TRIM_MAX         40     // por ciento

// Estado del auto ajuste en pkt_robot_t.auto_est
#define AUTO_LIBRE       0
#define AUTO_ADEL        1      // midiendo hacia adelante
#define AUTO_ATRAS       2      // midiendo hacia atras
#define AUTO_OK          3      // termino y va recto en los dos sentidos
#define AUTO_NO_CONV     4      // termino sin llegar, deja el mejor valor
#define AUTO_SIN_IMU     5      // no hay IMU calibrada, no se mueve

// trim. Positivo frena la llanta izquierda y lleva la trayectoria a la
// izquierda, negativo frena la derecha. Uno para adelante y otro para atras.
// kick_id, cal_id y trim_id son contadores de eventos. El mando los incrementa una vez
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
    uint8_t  trim_modo; // TRIM_NORMAL, TRIM_MANUAL o TRIM_AUTO
    uint8_t  trim_id;
    uint8_t  trim_cmd;  // TRIM_ADEL_IZQ a TRIM_PONER
    int8_t   trim_v_adel;   // valores para TRIM_PONER, por ciento
    int8_t   trim_v_atras;
} pkt_mando_t;

typedef struct __attribute__((packed)) {
    uint8_t  ver;
    uint8_t  seq;
    int16_t  yaw;       // 0.01 grados, -18000 a 18000, positivo antihorario
    uint8_t  flags;
    int8_t   trim_adel;  // por ciento, ver arriba
    int8_t   trim_atras;
    uint8_t  auto_est;   // AUTO_LIBRE a AUTO_SIN_IMU
    uint8_t  auto_iter;  // vuelta del auto ajuste
    int16_t  gz;         // 0.1 grados por segundo, filtrado, positivo antihorario
} pkt_robot_t;
