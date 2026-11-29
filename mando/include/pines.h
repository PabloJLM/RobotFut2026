// Pines segun esquematico docs/SCH_mando_ControlRF.pdf (Arduino Nano ESP32, ABX00083)
#pragma once
#include <Arduino.h>

#define PIN_LED1    D12
#define PIN_LED2    D0
#define PIN_UP      D4
#define PIN_DOWN    D6
#define PIN_X       A0
#define PIN_Y       A1
#define PIN_CARGA   A3      // divisor R3 100k arriba, R4 47k abajo
#define PIN_SDA     A4
#define PIN_SCL     A5

#define OLED_ADDR   0x3C
