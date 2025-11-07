contents=
/*
  main.h - definições mínimas necessárias para o exemplo.
  Adapte conforme o projeto gerado pelo CubeMX (pinos, handles, includes).
*/

#ifndef __MAIN_H
#define __MAIN_H

#include "stm32h7xx_hal.h"

/* Definir pinos (ajuste conforme CubeMX) */
#define USER_BUTTON_PIN       GPIO_PIN_13
#define USER_BUTTON_PORT      GPIOC

/* LED1 (ex: LD1) normalmente em PE1 na NUCLEO-H753ZI - ajuste conforme seu CubeMX */
#define LED1_Pin              GPIO_PIN_1
#define LED1_GPIO_Port        GPIOE

/* Handles declarados externamente (gerados pelo CubeMX) */
extern UART_HandleTypeDef huart3;
extern UART_HandleTypeDef huart1;
extern DMA_HandleTypeDef hdma_usart3_rx;
extern DMA_HandleTypeDef hdma_usart3_tx;

/* Prototypes */
void Error_Handler(void);
void SystemClock_Config(void);
void MX_GPIO_Init(void);
void MX_DMA_Init(void);
void MX_USART3_UART_Init(void);
void MX_USART1_UART_Init(void);

#endif /* __MAIN_H */