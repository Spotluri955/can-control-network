/*
 * stm32f1xx_it.c
 * Interrupt handlers. Names must match the vector table in startup_stm32f103xb.s.
 */
#include "main.h"

extern CAN_HandleTypeDef hcan;

void NMI_Handler(void)        { while (1) ; }
void HardFault_Handler(void)  { while (1) ; }
void MemManage_Handler(void)  { while (1) ; }
void BusFault_Handler(void)   { while (1) ; }
void UsageFault_Handler(void) { while (1) ; }
void SVC_Handler(void)        { }
void DebugMon_Handler(void)   { }
void PendSV_Handler(void)     { }

void SysTick_Handler(void)
{
    HAL_IncTick();                       /* HAL_GetTick() = ms since boot */
}

void USB_LP_CAN1_RX0_IRQHandler(void)
{
    HAL_CAN_IRQHandler(&hcan);           /* -> HAL_CAN_RxFifo0MsgPendingCallback */
}

void CAN1_SCE_IRQHandler(void)
{
    HAL_CAN_IRQHandler(&hcan);           /* -> HAL_CAN_ErrorCallback */
}
