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

volatile uint32_t lastPingTick = 0;
volatile uint8_t bbgConnectionAlive = 1;

/* rx from terminal */
uint8_t rxBuffer[RX_BUFFER_SIZE];
uint8_t rxIndex = 0;
uint8_t rxByte; // holds each incoming byte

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
	HAL_UART_Receive_IT(&huart3, &rxByte, 1);
	HAL_UART_Receive_IT(&huart5, &rxByteBBG, 1);

	lastPingTick = HAL_GetTick(); // grace period starts now, before the first real ping arrives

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
int __io_putchar(int ch)
{
    HAL_UART_Transmit(&huart3, (uint8_t*)&ch, 1, HAL_MAX_DELAY);
    return ch;
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART3) // your PC terminal UART
    {

        if (rxByte == '\r' || rxByte == '\n')
        {
            rxBuffer[rxIndex] = '\0'; // terminate the string

            // forward the completed message to the BBG
            HAL_UART_Transmit(&huart5, rxBuffer, rxIndex, HAL_MAX_DELAY);
            HAL_UART_Transmit(&huart5, (uint8_t*)"\r\n", 2, HAL_MAX_DELAY);

            printf("\r\n"); // move to a new line on the terminal
            rxIndex = 0;    // reset for the next message
        }
        else if (rxByte == '\b' || rxByte == 127) // Backspace
        {
            if (rxIndex > 0)
            {
                rxIndex--;
                printf("\b \b"); // erase the last character visually
            }
            // if rxIndex is already 0, there's nothing to delete - ignore it
        }
        else if (rxIndex < RX_BUFFER_SIZE - 1)
        {
            rxBuffer[rxIndex++] = rxByte;
            printf("%c", rxByte); // echo the typed character back so you can see it
        }

        HAL_UART_Receive_IT(&huart3, &rxByte, 1); // re-arm for the next byte
    }
    else if (huart->Instance == UART5) // message arriving from the BBG
    {
        if (rxByteBBG == '\r' || rxByteBBG == '\n')
        {
            if (rxIndexBBG > 0)
            {
                rxBufferBBG[rxIndexBBG] = '\0';

                if (strcmp((char*)rxBufferBBG, "PING") == 0)
                {
                    HAL_UART_Transmit(&huart5, (uint8_t*)"PONG\r\n", 6, HAL_MAX_DELAY);

                    lastPingTick = HAL_GetTick();

                    if (!bbgConnectionAlive)
                    {
                        bbgConnectionAlive = 1;
                        printf("Connection to BBG restored.\r\n");
                    }
                }
                else if (strcmp((char*)rxBufferBBG, "BBG_NOT_RECEIVING") == 0)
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
        else if (rxIndexBBG < RX_BUFFER_SIZE - 1)   // <-- unchanged
        {
            rxBufferBBG[rxIndexBBG++] = rxByteBBG;
        }

        HAL_UART_Receive_IT(&huart5, &rxByteBBG, 1);  // <-- unchanged, still re-arms the interrupt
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
