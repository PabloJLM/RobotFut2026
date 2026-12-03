// Logs del firmware Xbox. Bluepad32 usa la consola USB, que choca con Serial,
// asi que aqui LOG sale por Console. Tapa a robot/include/log.h.
#pragma once
#include <Bluepad32.h>

#define LOG(...)  do { Console.print("# "); Console.printf(__VA_ARGS__); Console.print("\r\n"); } while (0)
