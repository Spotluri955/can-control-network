/*
 * watchdog.c
 * IWDG on the LSI clock. RM0008 section 19:
 *   KR = 0x5555 unlocks PR/RLR, 0xAAAA reloads, 0xCCCC starts.
 *   timeout = (4 * 2^PR) * (RLR + 1) / f_LSI
 */
#include "main.h"
#include "watchdog.h"

reset_reason_t watchdog_reset_reason(void)
{
    /* TODO: check RCC->CSR IWDGRSTF / PORRSTF / PINRSTF / SFTRSTF,
     * then set RMVF to clear them */
    return RESET_OTHER;
}

void watchdog_init(void)
{
    /* TODO: pick PR and RLR (show the math for 30 kHz and 60 kHz LSI)
     * also: DBGMCU->CR |= DBGMCU_CR_DBG_IWDG_STOP so breakpoints don't reset you */
}

void watchdog_kick(void)
{
    IWDG->KR = 0xAAAA;
}
