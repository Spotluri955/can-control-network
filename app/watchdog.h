/*
 * watchdog.h
 */
#ifndef WATCHDOG_H
#define WATCHDOG_H

#include <stdint.h>

typedef enum { RESET_POWER, RESET_IWDG, RESET_PIN, RESET_SOFT, RESET_OTHER } reset_reason_t;

reset_reason_t watchdog_reset_reason(void);   /* read + clear RCC_CSR flags */
void watchdog_init(void);
void watchdog_kick(void);

#endif
