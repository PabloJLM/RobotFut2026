// Pines de la PCB de control, docs/SCH_controlrmtx26.pdf (modulo U1)
#pragma once

// Driver IFX007T llanta izquierda, header CN1 (docs/SCH_driverIFX.pdf)
// IN1 va al IN del medio puente U1, IN2 al del U7 e INH (IN3) a los dos
#define PIN_M1_IN1   13
#define PIN_M1_IN2   12
#define PIN_M1_INH   11
#define PIN_IS1      4      // sensado de corriente, no se usa

// Driver IFX007T llanta derecha, header CN2
#define PIN_M2_IN1   18
#define PIN_M2_IN2   17
#define PIN_M2_INH   16
#define PIN_IS2      5      // sensado de corriente, no se usa

// TB6612, canal A en U16 y canal B en U3. STBY con pull-down R4 de 10k
#define PIN_PWMA     14
#define PIN_AIN1     9
#define PIN_AIN2     10
#define PIN_PWMB     15
#define PIN_BIN1     40
#define PIN_BIN2     39
#define PIN_STBY     41

// UART hacia la IMU por los headers NEO (H1) y SERVO (H6), fase 5
#define PIN_IMU_RX   38     // NEO
#define PIN_IMU_TX   21     // SERVO

// LED de estado, no aparece en el esquematico
#define PIN_LED      -1
