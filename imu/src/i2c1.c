// I2C1 por registros. Reloj del periferico HSI16, asi TIMINGR no depende del SYSCLK.
#include "stm32l4xx.h"
#include "i2c1.h"

#define I2C_TIMINGR_400K  0x10320309U   // RM0394, ejemplo para I2CCLK 16 MHz, modo rapido
#define I2C_ESPERA        20000U         // vueltas maximas esperando una bandera

// Espera a que se encienda una bandera del ISR. Corta con NACK o tiempo.
static int esperar(uint32_t bandera)
{
    for (uint32_t n = 0; n < I2C_ESPERA; n++) {
        uint32_t isr = I2C1->ISR;
        if (isr & I2C_ISR_NACKF) {
            I2C1->ICR = I2C_ICR_NACKCF | I2C_ICR_STOPCF;
            return -1;
        }
        if (isr & bandera) return 0;
    }
    return -1;
}

void i2c1_init(void)
{
    RCC->CR |= RCC_CR_HSION;
    while (!(RCC->CR & RCC_CR_HSIRDY)) {}
    RCC->CCIPR = (RCC->CCIPR & ~RCC_CCIPR_I2C1SEL) | RCC_CCIPR_I2C1SEL_1;  // 10 HSI16

    RCC->AHB2ENR  |= RCC_AHB2ENR_GPIOBEN;
    RCC->APB1ENR1 |= RCC_APB1ENR1_I2C1EN;

    // PB6 y PB7 en AF4, drenador abierto, velocidad alta. Pull up en el modulo.
    GPIOB->MODER   = (GPIOB->MODER & ~(GPIO_MODER_MODE6 | GPIO_MODER_MODE7))
                   | GPIO_MODER_MODE6_1 | GPIO_MODER_MODE7_1;
    GPIOB->OTYPER |= GPIO_OTYPER_OT6 | GPIO_OTYPER_OT7;
    GPIOB->OSPEEDR |= GPIO_OSPEEDR_OSPEED6 | GPIO_OSPEEDR_OSPEED7;
    GPIOB->AFR[0]  = (GPIOB->AFR[0] & ~(GPIO_AFRL_AFSEL6 | GPIO_AFRL_AFSEL7))
                   | (4U << GPIO_AFRL_AFSEL6_Pos) | (4U << GPIO_AFRL_AFSEL7_Pos);

    I2C1->CR1 = 0;
    I2C1->TIMINGR = I2C_TIMINGR_400K;
    I2C1->CR1 = I2C_CR1_PE;
}

int i2c1_escribir(uint8_t dir, uint8_t reg, uint8_t val)
{
    I2C1->ICR = I2C_ICR_STOPCF | I2C_ICR_NACKCF;
    I2C1->CR2 = ((uint32_t)dir << 1) | (2U << I2C_CR2_NBYTES_Pos) | I2C_CR2_AUTOEND | I2C_CR2_START;
    if (esperar(I2C_ISR_TXIS)) return -1;
    I2C1->TXDR = reg;
    if (esperar(I2C_ISR_TXIS)) return -1;
    I2C1->TXDR = val;
    if (esperar(I2C_ISR_STOPF)) return -1;
    I2C1->ICR = I2C_ICR_STOPCF;
    return 0;
}

int i2c1_leer(uint8_t dir, uint8_t reg, uint8_t *buf, uint8_t n)
{
    I2C1->ICR = I2C_ICR_STOPCF | I2C_ICR_NACKCF;
    // Escribe el registro sin STOP, luego repeated start en lectura
    I2C1->CR2 = ((uint32_t)dir << 1) | (1U << I2C_CR2_NBYTES_Pos) | I2C_CR2_START;
    if (esperar(I2C_ISR_TXIS)) return -1;
    I2C1->TXDR = reg;
    if (esperar(I2C_ISR_TC)) return -1;

    I2C1->CR2 = ((uint32_t)dir << 1) | ((uint32_t)n << I2C_CR2_NBYTES_Pos)
              | I2C_CR2_RD_WRN | I2C_CR2_AUTOEND | I2C_CR2_START;
    for (uint8_t i = 0; i < n; i++) {
        if (esperar(I2C_ISR_RXNE)) return -1;
        buf[i] = (uint8_t)I2C1->RXDR;
    }
    if (esperar(I2C_ISR_STOPF)) return -1;
    I2C1->ICR = I2C_ICR_STOPCF;
    return 0;
}
