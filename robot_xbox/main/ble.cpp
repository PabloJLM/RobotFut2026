// Stub. En esta version el BLE lo usa el control, asi que el enlace NUS con
// la PC (robot/src/ble.cpp) no esta.
#include "ble.h"

void ble_init() {}
void ble_actualizar() {}
bool ble_conectado() { return false; }
bool ble_mando(int8_t *, int8_t *, uint8_t *, uint8_t *) { return false; }
bool ble_trim(uint8_t *, int8_t *, int8_t *) { return false; }
void ble_telem(const char *) {}
