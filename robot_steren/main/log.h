// Logs siempre con prefijo #. Con Bluepad32 la consola es Console, no Serial.
#pragma once
#include <Arduino.h>
#include <Bluepad32.h>

#define LOG(...)  do { Console.print("# "); Console.printf(__VA_ARGS__); Console.print("\r\n"); } while (0)
