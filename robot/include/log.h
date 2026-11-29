// Logs siempre con prefijo #, asi en robot_sim el simulador los ignora
#pragma once
#include <Arduino.h>

#define LOG(...)  do { Serial.print("# "); Serial.printf(__VA_ARGS__); Serial.print("\r\n"); } while (0)
