/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "eth.h"
#include "usart.h"
#include "usb_otg.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include <string.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

#define RX_BUFFER_SIZE 128
#define BBG_CONNECTION_TIMEOUT_MS 10000  // matches the BBG's 10-second timeout

// Reserved heartbeat/control strings. These use a deliberately unusual
// format (double underscores, all caps) so a real human-typed chat
// message could never accidentally collide with them, unlike the
// original plain "PING"/"PONG" words.
#define PING_MSG "__HEARTBEAT_PING__"
#define PONG_MSG "__HEARTBEAT_PONG__"
#define BBG_NOT_RECEIVING_MSG "__BBG_NOT_RECEIVING__"

volatile uint32_t lastPingTick = 0;
volatile uint8_t bbgConnectionAlive = 1;

/* rx from terminal */
uint8_t rxBuffer[RX_BUFFER_SIZE];
uint8_t rxIndex = 0;
uint8_t rxByte;

/* rx from BBG */
uint8_t rxBufferBBG[RX_BUFFER_SIZE];
uint8_t rxIndexBBG = 0;
uint8_t rxByteBBG;

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */
  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_ETH_Init();
  MX_USART3_UART_Init();
  MX_USB_OTG_FS_PCD_Init();
  MX_UART5_Init();
  /* USER CODE BEGIN 2 */
  printf("lets talk with BBG\r\n");

  setvbuf(stdout, NULL, _IONBF, 0);

  if (HAL_UART_Receive_IT(&huart3, &rxByte, 1) != HAL_OK)
  {
      Error_Handler();
  }
  if (HAL_UART_Receive_IT(&huart5, &rxByteBBG, 1) != HAL_OK)
  {
      Error_Handler();
  }

  lastPingTick = HAL_GetTick();

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */
	if (bbgConnectionAlive && (HAL_GetTick() - lastPingTick > BBG_CONNECTION_TIMEOUT_MS))
	{
		bbgConnectionAlive = 0;
		printf("WARNING: lost connection to BBG (no ping received).\r\n");
	}
    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure LSE Drive Capability
  */
  HAL_PWR_EnableBkUpAccess();

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE3);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_BYPASS;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 4;
  RCC_OscInitStruct.PLL.PLLN = 72;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 3;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */
/**
 * @brief Redirects standard output (printf) to USART3.
 *
 * This is the low-level character-output function the C library's printf()
 * calls internally for every character. Transmits one byte over USART3
 * (the PC terminal connection) and returns it on success.
 *
 * Note: deliberately does NOT call printf() on failure, since printf()
 * itself calls this function - that would risk infinite recursion.
 * Instead it follows the standard putchar/fputc convention of returning
 * EOF (-1) on failure.
 *
 * @param ch Character to transmit.
 * @return The transmitted character on success, or EOF (-1) on failure.
 */
int __io_putchar(int ch)
{
    if (HAL_UART_Transmit(&huart3, (uint8_t*)&ch, 1, HAL_MAX_DELAY) != HAL_OK)
    {
        return -1;
    }
    return ch;
}

/**
 * @brief UART receive-complete interrupt callback.
 *
 * Called by the HAL whenever a single byte finishes receiving on a UART
 * configured for interrupt-driven reception. Handles two UARTs:
 *
 *  - USART3: characters typed on the PC terminal. Accumulates them into
 *    rxBuffer, supports Backspace editing, echoes each character back,
 *    and forwards the completed line to the BBG over UART5 on Enter.
 *
 *  - UART5: bytes arriving from the BBG. Accumulates them into
 *    rxBufferBBG, and once a line is complete, checks whether it's a
 *    heartbeat PING (replies with PONG, resets the timeout), a
 *    "BBG isn't receiving me" alert, or a regular chat message.
 *
 * Both branches re-arm HAL_UART_Receive_IT() before returning, since
 * each interrupt only delivers a single byte.
 *
 * @param huart Pointer to the UART handle that triggered the interrupt.
 */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART3)
    {
        if (rxByte == '\r' || rxByte == '\n')
        {
            rxBuffer[rxIndex] = '\0';

            if (HAL_UART_Transmit(&huart5, rxBuffer, rxIndex, HAL_MAX_DELAY) != HAL_OK)
            {
                printf("WARNING: failed to send message to BBG.\r\n");
            }
            if (HAL_UART_Transmit(&huart5, (uint8_t*)"\r\n", 2, HAL_MAX_DELAY) != HAL_OK)
            {
                printf("WARNING: failed to send line ending to BBG.\r\n");
            }

            printf("\r\n");
            rxIndex = 0;
        }
        else if (rxByte == '\b' || rxByte == 127)
        {
            if (rxIndex > 0)
            {
                rxIndex--;
                printf("\b \b");
            }
        }
        else if (rxIndex < RX_BUFFER_SIZE - 1)
        {
            rxBuffer[rxIndex++] = rxByte;
            printf("%c", rxByte);
        }

        if (HAL_UART_Receive_IT(&huart3, &rxByte, 1) != HAL_OK)
        {
            printf("WARNING: failed to re-arm USART3 receive.\r\n");
        }
    }
    else if (huart->Instance == UART5)
    {
        if (rxByteBBG == '\r' || rxByteBBG == '\n')
        {
            if (rxIndexBBG > 0)
            {
                rxBufferBBG[rxIndexBBG] = '\0';

                if (strcmp((char*)rxBufferBBG, PING_MSG) == 0)
                {
                    if (HAL_UART_Transmit(&huart5, (uint8_t*)PONG_MSG "\r\n",
                                           strlen(PONG_MSG "\r\n"), HAL_MAX_DELAY) != HAL_OK)
                    {
                        printf("WARNING: failed to send heartbeat reply to BBG.\r\n");
                    }

                    lastPingTick = HAL_GetTick();

                    if (!bbgConnectionAlive)
                    {
                        bbgConnectionAlive = 1;
                        printf("Connection to BBG restored.\r\n");
                    }
                }
                else if (strcmp((char*)rxBufferBBG, BBG_NOT_RECEIVING_MSG) == 0)
                {
                    printf("WARNING: BBG reports it isn't receiving my replies - check my TX wire.\r\n");
                }
                else
                {
                    printf("[BBG]: %s\r\n", rxBufferBBG);
                }

                rxIndexBBG = 0;
            }
        }
        else if (rxIndexBBG < RX_BUFFER_SIZE - 1)
        {
            rxBufferBBG[rxIndexBBG++] = rxByteBBG;
        }

        if (HAL_UART_Receive_IT(&huart5, &rxByteBBG, 1) != HAL_OK)
        {
            printf("WARNING: failed to re-arm UART5 receive.\r\n");
        }
    }
}
/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
