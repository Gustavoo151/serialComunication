contents=
/*
  main.c

  Implementação do projeto "Cliente-Servidor em Comunicação UART" para NUCLEO-H753ZI.
  - USART3: comunicação com o PC (terminal -> servidor)
  - USART1: configurada (pode ser usada para simulação interna se desejado)
  - Botão USER (PC13) envia 0x5A via USART3 ao pressionar (quando não bloqueado)
  - Recepção via DMA (USART3 Rx). Uso de detecção IDLE para obter comprimento variável.
  - Interpreta "COUNT=X" na resposta do PC e pisca LED X vezes (1 Hz).
  - Após piscar, envia "Número de eventos = X" ao PC e envia uma tabela por DMA.
*/

#include "main.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#define RX_BUF_SIZE 128

/* comando enviado ao servidor (PC) */
static const uint8_t comando = 0x5A;

/* buffers e estados */
static uint8_t rx_buffer[RX_BUF_SIZE];
volatile uint8_t bloqueado = 0;
volatile uint32_t contador_eventos = 0;

/* Handles (gerados pelo CubeMX/STM32CubeIDE) */
UART_HandleTypeDef huart3;
UART_HandleTypeDef huart1;
DMA_HandleTypeDef hdma_usart3_rx;
DMA_HandleTypeDef hdma_usart3_tx;

/* Prototypes das funções MX_... geradas pelo CubeMX (assumidas existentes) */
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_DMA_Init(void);
static void MX_USART3_UART_Init(void);
static void MX_USART1_UART_Init(void);

/* Forward */
static void process_rx_buffer(uint32_t len);
static void start_rx_dma_usart3(void);

int main(void)
{
  HAL_Init();
  SystemClock_Config();

  MX_GPIO_Init();
  MX_DMA_Init();
  MX_USART3_UART_Init();
  MX_USART1_UART_Init();

  /* Opcional: inicializar rx_buffer e garantir DMA parado até o botão ser pressionado */
  memset(rx_buffer, 0, sizeof(rx_buffer));

  /* Loop principal: nada especial, tudo acionado por interrupções/callbacks */
  while (1)
  {
    /* CPU pode fazer outras tarefas aqui */
    HAL_Delay(100);
  }
}

/* ------------ Funções utilitárias ------------ */

/* Inicia recepção DMA no USART3 (PC) para RX_BUF_SIZE bytes */
static void start_rx_dma_usart3(void)
{
  /* Reinicia buffer */
  memset((void*)rx_buffer, 0, RX_BUF_SIZE);
  HAL_UART_AbortReceive(&huart3); /* garante que DMA/recepção previa seja parada */
  HAL_StatusTypeDef st = HAL_UART_Receive_DMA(&huart3, rx_buffer, RX_BUF_SIZE);
  (void)st;
}

/* Processa os bytes recebidos (len bytes) */
static void process_rx_buffer(uint32_t len)
{
  /* Garante C-string para operações de string */
  if (len == 0) return;
  if (len >= RX_BUF_SIZE) rx_buffer[RX_BUF_SIZE-1] = '\0';
  else rx_buffer[len] = '\0';

  /* Ecoa a tabela completa no terminal (opcional) */
  HAL_UART_Transmit(&huart3, rx_buffer, (uint16_t)len, HAL_MAX_DELAY);

  /* Procura "COUNT=" e converte o número */
  char *ptr = strstr((char*)rx_buffer, "COUNT=");
  if (ptr != NULL)
  {
    /* converte imediatamente após "COUNT=" */
    uint32_t val = (uint32_t)atoi(ptr + 6);
    contador_eventos = val;

    /* Pisca LED LD1 (PE1) contador_eventos vezes a 1 Hz */
    for (uint32_t i = 0; i < contador_eventos; ++i)
    {
      HAL_GPIO_TogglePin(LED1_GPIO_Port, LED1_Pin);
      HAL_Delay(500);
      HAL_GPIO_TogglePin(LED1_GPIO_Port, LED1_Pin);
      HAL_Delay(500);
    }

    /* Envia mensagem de volta ao PC */
    char msg[64];
    int n = snprintf(msg, sizeof(msg), "\r\nNúmero de eventos = %lu\r\n", contador_eventos);
    if (n > 0) HAL_UART_Transmit(&huart3, (uint8_t*)msg, (uint16_t)n, HAL_MAX_DELAY);

    /* Envia tabela por DMA (exemplo) */
    const char tabela[] =
      "Tabela:\r\n"
      "José Paulo, 12345\r\n"
      "Ana Silva, 67890\r\n";
    HAL_UART_Transmit_DMA(&huart3, (uint8_t*)tabela, (uint16_t)strlen(tabela));
  }

  /* Libera novo comando */
  bloqueado = 0;
}

/* ------------ Callbacks / IRQ handlers ------------ */

/* EXTI (botão) callback: quando PC13 cair, enviamos o comando se não estiver bloqueado */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
  if (GPIO_Pin == USER_BUTTON_PIN)
  {
    if (bloqueado == 0)
    {
      /* marca bloqueado e envia 0x5A ao PC */
      bloqueado = 1;

      HAL_UART_Transmit(&huart3, (uint8_t*)&comando, 1, HAL_MAX_DELAY);

      /* Inicia recepção DMA para capturar resposta de tamanho variável.
         Usamos detecção IDLE (no IRQ de USART3) para saber quando parar. */
      start_rx_dma_usart3();
    }
  }
}

/* Callback HAL quando DMA Rx completou por completar toda a buffer (pouco usado/no nosso caso) */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance == USART3)
  {
    /* Recepção completa (buffer cheio) */
    process_rx_buffer(RX_BUF_SIZE);
    /* Reinicia DMA para próxima vez (opcional) */
    start_rx_dma_usart3();
  }
}

/* Exemplo de handler para USART3: detecta IDLE e trata recepção parcial */
void USART3_IRQHandler(void)
{
  /* Chamamos HAL para tratar flags comuns */
  HAL_UART_IRQHandler(&huart3);

  /* IDLE detection manual: algumas HAL versions requerem checar essas flags em IRQ */
  if (__HAL_UART_GET_FLAG(&huart3, UART_FLAG_IDLE))
  {
    /* Limpa flag IDLE lendo SR e DR (macro HAL oferece uma função) */
    __HAL_UART_CLEAR_IDLEFLAG(&huart3);

    /* Para DMA e calcula quantos bytes foram recebidos */
    HAL_UART_AbortReceive(&huart3);
    uint32_t remaining = __HAL_DMA_GET_COUNTER(huart3.hdmarx);
    uint32_t received = RX_BUF_SIZE - remaining;
    process_rx_buffer(received);

    /* Reinicia DMA para seguinte comando (se necessário) */
    /* Não reiniciamos automaticamente aqui; será reiniciado no próximo botão press */
    /* Se quiser reiniciar sempre: start_rx_dma_usart3(); */
  }
}

/* Callback de Tx DMA (opcional) */
void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart)
{
  /* usado se necessário */
  (void)huart;
}

/* Erro de assert / Error Handler */
void Error_Handler(void)
{
  __disable_irq();
  while (1) {}
}

/* As funções MX_* devem ser providas pelo CubeMX / STM32CubeIDE:
   - MX_GPIO_Init(): configura PC13 (EXTI), LED1 (PE1) e NVIC para EXTI
   - MX_DMA_Init(): habilita clock e configura canais DMA para USART3_RX e USART3_TX
   - MX_USART3_UART_Init(): configura USART3 em 115200 8N1, hdma_rx apontado
   - MX_USART1_UART_Init(): configura USART1 (se quiser simular cliente interno)
   - SystemClock_Config(): configuração do clock do sistema
*/

/* NOTE:
   - Para que a detecção IDLE funcione, habilite a interrupção de USART3 (IRQn) no CubeMX
     e certifique-se que o handler USART3_IRQHandler esteja ligado.
   - Dependendo da versão da HAL, a macro __HAL_UART_CLEAR_IDLEFLAG(&huart3)
     pode ter nomes diferentes; adapte conforme sua HAL.
*/