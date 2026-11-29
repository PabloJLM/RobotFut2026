#include "stm32l4xx.h"
#include "uart.h"

#define BAUD     115200U
#define TX_MAX   16U

static USART_TypeDef *const usart[2] = { USART1, USART2 };
static uint8_t tx_buf[2][TX_MAX];
static uint8_t tx_n[2], tx_i[2];

void uart_init(void)
{
    RCC->AHB2ENR  |= RCC_AHB2ENR_GPIOAEN;
    RCC->APB2ENR  |= RCC_APB2ENR_USART1EN;
    RCC->APB1ENR1 |= RCC_APB1ENR1_USART2EN;

    // PA9, PA10 AF7 USART1. PA2 AF7 USART2_TX. PA15 AF3 USART2_RX.
    GPIOA->MODER = (GPIOA->MODER & ~(GPIO_MODER_MODE2 | GPIO_MODER_MODE9 | GPIO_MODER_MODE10 | GPIO_MODER_MODE15))
                 | GPIO_MODER_MODE2_1 | GPIO_MODER_MODE9_1 | GPIO_MODER_MODE10_1 | GPIO_MODER_MODE15_1;
    GPIOA->AFR[0] = (GPIOA->AFR[0] & ~GPIO_AFRL_AFSEL2) | (7U << GPIO_AFRL_AFSEL2_Pos);
    GPIOA->AFR[1] = (GPIOA->AFR[1] & ~(GPIO_AFRH_AFSEL9 | GPIO_AFRH_AFSEL10 | GPIO_AFRH_AFSEL15))
                  | (7U << GPIO_AFRH_AFSEL9_Pos) | (7U << GPIO_AFRH_AFSEL10_Pos) | (3U << GPIO_AFRH_AFSEL15_Pos);
    // Pull up en los RX para que no lean ruido si estan al aire
    GPIOA->PUPDR = (GPIOA->PUPDR & ~(GPIO_PUPDR_PUPD10 | GPIO_PUPDR_PUPD15))
                 | GPIO_PUPDR_PUPD10_0 | GPIO_PUPDR_PUPD15_0;

    // Los dos USART toman PCLK, 80 MHz con APB1 y APB2 sin divisor
    for (int u = 0; u < 2; u++) {
        usart[u]->CR1 = 0;
        usart[u]->BRR = (SystemCoreClock + BAUD / 2U) / BAUD;   // 694 a 80 MHz
        usart[u]->CR1 = USART_CR1_TE | USART_CR1_RE | USART_CR1_UE;
    }
}

void uart_enviar(uint8_t u, const uint8_t *buf, uint8_t n)
{
    if (n > TX_MAX) n = TX_MAX;
    if (tx_i[u] < tx_n[u]) return;        // aun enviando la anterior, se descarta
    for (uint8_t i = 0; i < n; i++) tx_buf[u][i] = buf[i];
    tx_i[u] = 0;
    tx_n[u] = n;
}

void uart_servicio(void)
{
    for (int u = 0; u < 2; u++) {
        if (tx_i[u] < tx_n[u] && (usart[u]->ISR & USART_ISR_TXE))
            usart[u]->TDR = tx_buf[u][tx_i[u]++];
    }
}

int uart_leer(uint8_t u)
{
    uint32_t isr = usart[u]->ISR;
    if (isr & (USART_ISR_ORE | USART_ISR_FE | USART_ISR_NE))
        usart[u]->ICR = USART_ICR_ORECF | USART_ICR_FECF | USART_ICR_NECF;
    if (isr & USART_ISR_RXNE) return (int)(usart[u]->RDR & 0xFFU);
    return -1;
}
