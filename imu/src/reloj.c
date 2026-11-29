// Reloj. MSI 4 MHz afinado con el cristal LSE de 32.768 kHz (MSIPLLEN),
// PLL a 80 MHz. La precision del LSE importa porque el yaw se integra
// con el tiempo del micro. Si el LSE no arranca se sigue con el MSI solo.
#include "stm32l4xx.h"
#include "reloj.h"

static volatile uint32_t t_ms = 0;
static uint8_t lse_ok = 0;

void SysTick_Handler(void) { t_ms++; }

uint32_t ms(void) { return t_ms; }
uint8_t reloj_lse_ok(void) { return lse_ok; }

void reloj_init(void)
{
    // LSE, requiere acceso al dominio de respaldo
    RCC->APB1ENR1 |= RCC_APB1ENR1_PWREN;
    PWR->CR1 |= PWR_CR1_DBP;
    RCC->BDCR |= RCC_BDCR_LSEON;
    for (uint32_t n = 0; n < 4000000; n++) {          // unos 2 s a 4 MHz como maximo
        if (RCC->BDCR & RCC_BDCR_LSERDY) { lse_ok = 1; break; }
    }
    if (lse_ok) RCC->CR |= RCC_CR_MSIPLLEN;           // el LSE corrige al MSI

    // Flash con 4 estados de espera para 80 MHz en rango 1
    FLASH->ACR = FLASH_ACR_LATENCY_4WS | FLASH_ACR_PRFTEN | FLASH_ACR_ICEN | FLASH_ACR_DCEN;
    while ((FLASH->ACR & FLASH_ACR_LATENCY) != FLASH_ACR_LATENCY_4WS) {}

    // PLL. 4 MHz / M1 * N40 / R2 = 80 MHz, VCO en 160 MHz
    RCC->PLLCFGR = RCC_PLLCFGR_PLLSRC_MSI
                 | (0U  << RCC_PLLCFGR_PLLM_Pos)
                 | (40U << RCC_PLLCFGR_PLLN_Pos)
                 | (0U  << RCC_PLLCFGR_PLLR_Pos)
                 | RCC_PLLCFGR_PLLREN;
    RCC->CR |= RCC_CR_PLLON;
    while (!(RCC->CR & RCC_CR_PLLRDY)) {}

    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_PLL;   // AHB y APB sin divisor
    while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL) {}

    SystemCoreClock = 80000000U;
    SysTick_Config(SystemCoreClock / 1000U);           // 1 kHz
}
