/*
 * watchdog.c
 * IWDG on the LSI clock. RM0008 section 19:
 *   KR = 0x5555 unlocks PR/RLR, 0xAAAA reloads, 0xCCCC starts.
 *   timeout = (4 * 2^PR) * (RLR + 1) / f_LSI
 *
 * PR = 3 (/32), RLR = 499:
 *   f_LSI = 40 kHz (typ) -> 32 * 500 / 40000 = 400 ms
 *   f_LSI = 60 kHz (max) -> 267 ms
 *   f_LSI = 30 kHz (min) -> 533 ms   (still under the 1 s recovery budget)
 */
#include "main.h"
#include "watchdog.h"

#define IWDG_PR_DIV32  3u
#define IWDG_RELOAD    499u

reset_reason_t watchdog_reset_reason(void)
{
    uint32_t csr = RCC->CSR;
    reset_reason_t why;

    if (csr & RCC_CSR_IWDGRSTF)      why = RESET_IWDG;
    else if (csr & RCC_CSR_SFTRSTF)  why = RESET_SOFT;
    else if (csr & RCC_CSR_PORRSTF)  why = RESET_POWER;
    else if (csr & RCC_CSR_PINRSTF)  why = RESET_PIN;
    else                             why = RESET_OTHER;

    RCC->CSR |= RCC_CSR_RMVF;        /* clear the flags for next time */
    return why;
}

void watchdog_init(void)
{
    DBGMCU->CR |= DBGMCU_CR_DBG_IWDG_STOP;   /* don't reset while halted at a breakpoint */

    IWDG->KR = 0xCCCC;                       /* start (also turns on LSI) */
    IWDG->KR = 0x5555;                       /* unlock PR/RLR */
    IWDG->PR = IWDG_PR_DIV32;
    IWDG->RLR = IWDG_RELOAD;
    while (IWDG->SR != 0)                    /* wait for PVU/RVU to clear */
        ;
    IWDG->KR = 0xAAAA;
}

void watchdog_kick(void)
{
    IWDG->KR = 0xAAAA;
}
