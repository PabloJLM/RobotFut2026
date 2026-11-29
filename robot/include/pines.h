// Pines de la PCB de control, docs/SCH_controlrmtx26.pdf
// TODO todos sin confirmar, todavia no se usan
#pragma once

// IFX007T rueda 1, header CN1 (docs/SCH_driverIFX.pdf)
#define PIN_M1_IN1   13     // TODO
#define PIN_M1_IN2   12     // TODO
#define PIN_M1_INH   11     // TODO

// IFX007T rueda 2, header CN2
#define PIN_M2_IN1   18     // TODO
#define PIN_M2_IN2   17     // TODO
#define PIN_M2_INH   16     // TODO

// TB6612, motor del yugo
#define PIN_PWMA     47     // TODO
#define PIN_AIN1     9      // TODO
#define PIN_AIN2     10     // TODO
#define PIN_PWMB     15     // TODO
#define PIN_BIN1     40     // TODO
#define PIN_BIN2     39     // TODO

// UART hacia la IMU por los headers NEO y SERVO
#define PIN_IMU_RX   38     // TODO NEO
#define PIN_IMU_TX   21     // TODO SERVO

// LED de estado, no aparece en el esquematico
#define PIN_LED      -1     // TODO
