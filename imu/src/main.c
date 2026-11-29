// IMU del robot. NUCLEO-L432KC con MPU6050.
// Lee el MPU6050 a 500 Hz, integra el yaw y manda la trama de 12 bytes a 100 Hz
// por USART1 hacia la S3 y la misma trama por USART2 al USB del ST-Link para el visor.
// Trama y unidades en docs/sim_protocol.md. Comando 0x43 por cualquiera de los dos UART calibra.
#include "stm32l4xx.h"
#include "reloj.h"
#include "i2c1.h"
#include "uart.h"
#include "crc8.h"
#include "mpu6050.h"

#define T_MUESTRA_MS   2          // 500 Hz
#define T_TRAMA_MS     10         // 100 Hz
#define N_CAL          1000       // muestras de calibracion, 2 s
#define N_ERR_MAX      10         // lecturas fallidas seguidas para dar el MPU por perdido
#define CMD_CALIBRAR   0x43

#define FLAG_CALIBRADA   0x01
#define FLAG_CALIBRANDO  0x02

// La suma del giro se lleva multiplicada por N_CAL para no perder la fraccion del sesgo.
// Cuentas por grado = 32.8 LSB/dps * 500 Hz * N_CAL
#define CUENTAS_GRADO   ((int64_t)MPU_LSB_DPS_X10 * (1000 / T_MUESTRA_MS) * N_CAL / 10)
#define MEDIA_VUELTA    (180 * CUENTAS_GRADO)

// LD3 de la placa en PB3
static void led_init(void)
{
    RCC->AHB2ENR |= RCC_AHB2ENR_GPIOBEN;
    GPIOB->MODER = (GPIOB->MODER & ~GPIO_MODER_MODE3) | GPIO_MODER_MODE3_0;
}
static void led(uint8_t on) { GPIOB->BSRR = on ? GPIO_BSRR_BS3 : GPIO_BSRR_BR3; }

static void poner_i16(uint8_t *p, int16_t v)
{
    p[0] = (uint8_t)(v & 0xFF);
    p[1] = (uint8_t)((uint16_t)v >> 8);
}

int main(void)
{
    reloj_init();
    led_init();
    i2c1_init();
    uart_init();

    uint8_t mpu_ok = (mpu_init() == 0);
    uint8_t n_err = 0;

    uint8_t  calibrada = 0;
    uint8_t  calibrando = mpu_ok;      // calibra al arrancar
    uint16_t n_cal = 0;
    int32_t  sesgo = 0;                // suma de N_CAL muestras de gz quieto

    int64_t  acc_yaw = 0;              // yaw en cuentas, ver CUENTAS_GRADO
    int16_t  pv_gz = 0, pv_yaw = 0;    // salidas, 0.1 dps y 0.01 grados
    int16_t  pv_ax = 0, pv_ay = 0;     // salidas en mg

    uint32_t t_muestra = ms(), t_trama = ms(), t_reintento = ms();

    for (;;) {
        uart_servicio();

        // Comando de calibrar desde la S3 o desde el visor
        for (uint8_t u = 0; u < 2; u++) {
            if (uart_leer(u) == CMD_CALIBRAR && mpu_ok) {
                calibrando = 1;
                calibrada = 0;
                n_cal = 0;
                sesgo = 0;
            }
        }

        // Si se perdio el MPU, reintenta cada 500 ms
        if (!mpu_ok && ms() - t_reintento >= 500) {
            t_reintento = ms();
            if (mpu_init() == 0) {
                mpu_ok = 1;
                n_err = 0;
                calibrando = 1;
                n_cal = 0;
                sesgo = 0;
            }
        }

        // Muestra a 500 Hz
        if (ms() - t_muestra >= T_MUESTRA_MS) {
            t_muestra += T_MUESTRA_MS;
            mpu_t m;
            if (mpu_ok && mpu_leer(&m) == 0) {
                n_err = 0;
                pv_ax = (int16_t)((int32_t)m.ax * 1000 / MPU_LSB_G);
                pv_ay = (int16_t)((int32_t)m.ay * 1000 / MPU_LSB_G);

                if (calibrando) {
                    sesgo += m.gz;
                    if (++n_cal >= N_CAL) {
                        calibrando = 0;
                        calibrada = 1;
                        acc_yaw = 0;
                    }
                    pv_gz = 0;
                    pv_yaw = 0;
                } else {
                    // gz sin sesgo, escalado por N_CAL
                    int32_t gz_c = (int32_t)m.gz * N_CAL - sesgo;
                    acc_yaw += gz_c;
                    if (acc_yaw >  MEDIA_VUELTA) acc_yaw -= 2 * MEDIA_VUELTA;
                    if (acc_yaw < -MEDIA_VUELTA) acc_yaw += 2 * MEDIA_VUELTA;
                    pv_gz  = (int16_t)((int64_t)gz_c * 100 / ((int32_t)MPU_LSB_DPS_X10 * N_CAL));
                    pv_yaw = (int16_t)(acc_yaw * 100 / CUENTAS_GRADO);
                }
            } else if (mpu_ok && ++n_err >= N_ERR_MAX) {
                // MPU perdido, el robot deja de confiar en el rumbo
                mpu_ok = 0;
                calibrada = 0;
                calibrando = 0;
                pv_gz = 0;
                t_reintento = ms();
            }
        }

        // Trama a 100 Hz
        if (ms() - t_trama >= T_TRAMA_MS) {
            t_trama += T_TRAMA_MS;
            uint8_t t[12];
            t[0] = 0xAA;
            t[1] = 0x55;
            t[2] = (calibrada ? FLAG_CALIBRADA : 0) | (calibrando ? FLAG_CALIBRANDO : 0);
            poner_i16(&t[3], pv_gz);
            poner_i16(&t[5], pv_yaw);
            poner_i16(&t[7], pv_ax);
            poner_i16(&t[9], pv_ay);
            t[11] = crc8(&t[2], 9);    // flags a ay, sin cabecera
            uart_enviar(UART_S3, t, 12);
            uart_enviar(UART_USB, t, 12);
        }

        // LED. Fijo calibrando, 1 Hz bien, 5 Hz sin MPU
        uint32_t ahora = ms();
        if (calibrando)   led(1);
        else if (mpu_ok)  led((ahora / 500) & 1);
        else              led((ahora / 100) & 1);
    }
}
