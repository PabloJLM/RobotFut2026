// Datos de la IMU con las unidades de docs/sim_protocol.md.
// La fuente cambia entre robot (UART binario) y robot_sim (lineas I por USB),
// el resto del firmware solo ve esta estructura.
#pragma once
#include <stdint.h>

#define IMU_CALIBRADA   0x01
#define IMU_CALIBRANDO  0x02
#define T_IMU_MS        100     // dato mas viejo que esto no vale

typedef struct {
    uint8_t  flags;
    int16_t  gz;    // 0.1 grados por segundo
    int16_t  yaw;   // 0.01 grados, -18000 a 18000
    int16_t  ax;    // mg
    int16_t  ay;    // mg
} imu_t;

// Lee lo que haya llegado de la fuente, llamar en cada vuelta del loop
void imu_actualizar();
// Copia el ultimo dato. false si no hay o es viejo.
bool imu_leer(imu_t *d);
// Manda el comando de calibrar a la IMU real. En robot_sim lo hace la linea C.
void imu_calibrar();
