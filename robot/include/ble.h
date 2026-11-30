// Enlace BLE con la PC para ajustar llantas sin mando, robot/tools/trim_ble.py.
// Servicio UART de Nordic (NUS). La PC escribe lineas en RX y el robot
// notifica la telemetria en TX.
//
// PC a robot
//   J,x,y,nivel,modo   joystick virtual a 20 Hz, modo TRIM_MANUAL o TRIM_AUTO
//   P,adel,atras       pone los dos trims, por ciento
//   Z                  trims a cero
// Robot a PC, cada T_BLE_TEL_MS con la PC conectada
//   T,ms,yaw,gz,flags,trim_adel,trim_atras,auto_est,auto_iter,mv_l,mv_r
//
// Sin lineas J por T_BLE_MS el robot deja de obedecer a la PC y se detiene.
// El mando por ESP-NOW con el joystick fuera del centro le gana a la PC.
#pragma once
#include <stdint.h>

#define T_BLE_MS      300
#define T_BLE_TEL_MS  50

void ble_init();
// Procesa lo que copio el callback, llamar en cada vuelta del loop
void ble_actualizar();
bool ble_conectado();
// true si hay un joystick de la PC de hace menos de T_BLE_MS
bool ble_mando(int8_t *x, int8_t *y, uint8_t *nivel, uint8_t *modo);
// true una vez por cada P o Z pendiente
bool ble_trim(uint8_t *cmd, int8_t *adel, int8_t *atras);
void ble_telem(const char *linea);
