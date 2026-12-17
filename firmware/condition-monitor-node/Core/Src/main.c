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

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

#include <stdio.h>
#include <stdbool.h>


#include "adxl355.h"
#include "condition_monitoring.h"
#include "sample_buffer.h"
#include "signal_processing.h"

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */


/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

#define VIBRATION_IDLE_THRESHOLD_G     0.005f
#define VIBRATION_RUNNING_THRESHOLD_G  0.01f
#define VIBRATION_ANOMALY_THRESHOLD_G  0.25f
#define STATE_CONFIRMATION_BUFFERS     3U

#define P2P_SHOCK_THRESHOLD_G 1.0f

#define SPECTRAL_MIN_MAGNITUDE_G  0.01f
#define SPECTRAL_MIN_PEAK_RATIO   10.0f

#define EXPECTED_BAND_1_MIN_HZ 100.0f
#define EXPECTED_BAND_1_MAX_HZ 120.0f

#define EXPECTED_BAND_2_MIN_HZ 210.0f
#define EXPECTED_BAND_2_MAX_HZ 235.0f

#define EXPECTED_BAND_3_MIN_HZ 430.0f
#define EXPECTED_BAND_3_MAX_HZ 465.0f


#define MESSAGE_SCHEMA_VERSION 1U
#define MESSAGE_BUFFER_SIZE    1024U
#define UART_TX_TIMEOUT_MS     150U

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
SPI_HandleTypeDef hspi2;
DMA_HandleTypeDef hdma_spi2_rx;
DMA_HandleTypeDef hdma_spi2_tx;

TIM_HandleTypeDef htim2;

UART_HandleTypeDef huart2;

/* USER CODE BEGIN PV */

static ADXL355_Buffer buffer_a;
static ADXL355_Buffer buffer_b;

static ADXL355_Buffer *active_buffer = &buffer_a;
static ADXL355_Buffer * volatile ready_buffer = NULL;

static volatile uint32_t dropped_buffer_count = 0;

static volatile uint32_t drdy_events = 0;
static volatile uint32_t dma_start_fail_count = 0;
static volatile uint32_t spi_error_count = 0;

static uint32_t message_serialization_error_count = 0;
static uint32_t uart_transmission_error_count = 0;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_DMA_Init(void);
static void MX_USART2_UART_Init(void);
static void MX_TIM2_Init(void);
static void MX_SPI2_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */


static int BuildTelemetry(char *msg,
                          size_t capacity,
                          uint32_t seq,
                          uint32_t uptime_ms,
                          const ADXL355_Features *features,
                          float dominant_frequency_hz,
                          float dominant_magnitude,
                          float noise_floor,
                          float peak_ratio,
						  const ConditionResult *condition,
                          uint32_t dropped_buffers,
                          uint32_t dma_start_failures,
                          uint32_t spi_errors,
                          float processing_time_us)
{
    return snprintf(msg, capacity,
        "{\"version\":%u,"
    	"\"type\":\"telemetry\","
        "\"seq\":%lu,"
        "\"uptime_ms\":%lu,"
        "\"acceleration\":{"
            "\"x\":{\"mean_g\":%.6f,\"std_g\":%.6f,\"p2p_g\":%.6f},"
            "\"y\":{\"mean_g\":%.6f,\"std_g\":%.6f,\"p2p_g\":%.6f},"
            "\"z\":{\"mean_g\":%.6f,\"std_g\":%.6f,\"p2p_g\":%.6f}"
        "},"
        "\"spectrum\":{"
            "\"axis\":\"X\","
            "\"dominant_frequency_hz\":%.6f,"
            "\"dominant_magnitude_g\":%.6f,"
            "\"noise_floor_g\":%.6f,"
            "\"peak_ratio\":%.6f"
        "},"
        "\"condition\":{"
            "\"vibration_g\":%.6f,"
            "\"max_p2p_g\":%.6f,"
            "\"state\":\"%s\","
            "\"shock\":%s,"
            "\"vibration_anomaly\":%s,"
            "\"spectral_anomaly\":%s"
        "},"
        "\"diagnostics\":{"
            "\"dropped_buffers\":%lu,"
            "\"dma_start_failures\":%lu,"
            "\"spi_errors\":%lu,"
            "\"processing_time_us\":%.2f,"
            "\"serialization_errors\":%lu,"
            "\"transmission_errors\":%lu"
        "}}\r\n",

		MESSAGE_SCHEMA_VERSION,
        (unsigned long)seq,
        (unsigned long)uptime_ms,

        features->mean_x_g,
        features->std_x_g,
        features->p2p_x_g,

        features->mean_y_g,
        features->std_y_g,
        features->p2p_y_g,

        features->mean_z_g,
        features->std_z_g,
        features->p2p_z_g,

        dominant_frequency_hz,
        dominant_magnitude,
        noise_floor,
        peak_ratio,

        features->vibration_level_g,
        features->max_p2p_g,
		MachineStateToString(condition->state),
		condition->shock ? "true" : "false",
		condition->vibration_anomaly ? "true" : "false",
		condition->spectral_anomaly ? "true" : "false",

        (unsigned long)dropped_buffers,
        (unsigned long)dma_start_failures,
        (unsigned long)spi_errors,
        processing_time_us,
		(unsigned long)message_serialization_error_count,
		(unsigned long)uart_transmission_error_count);
}


static int BuildStatus(char *msg,
                       size_t capacity,
                       const char *event,
                       uint32_t uptime_ms)
{
    return snprintf(msg, capacity,
        "{\"version\":%u,"
        "\"type\":\"status\","
        "\"uptime_ms\":%lu,"
        "\"event\":\"%s\"}\r\n",

        MESSAGE_SCHEMA_VERSION,
        (unsigned long)uptime_ms,
        event);
}


static void SendMessage(const char *msg, size_t capacity, int len)
{
    if (len <= 0 || (size_t)len >= capacity)
    {
        message_serialization_error_count++;
        return;
    }

    if (HAL_UART_Transmit(&huart2, (uint8_t *)msg,
                          (uint16_t)len, UART_TX_TIMEOUT_MS) != HAL_OK)
    {
        uart_transmission_error_count++;
    }
}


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
  MX_DMA_Init();
  MX_USART2_UART_Init();
  MX_TIM2_Init();
  MX_SPI2_Init();
  /* USER CODE BEGIN 2 */

  HAL_TIM_Base_Start_IT(&htim2);


  if (!SignalProcessing_Init())
  {
      Error_Handler();
  }


  static char msg[MESSAGE_BUFFER_SIZE];
  int len;

  len = BuildStatus(msg, sizeof(msg), "BOOT", HAL_GetTick());
  SendMessage(msg, sizeof(msg), len);


  HAL_StatusTypeDef status;

  status = ADXL355_Init(&hspi2);
  if (status == HAL_OK)
  {
	  len = BuildStatus(msg, sizeof(msg), "ADXL355_INITIALIZED", HAL_GetTick());
	  SendMessage(msg, sizeof(msg), len);
  }
  else
  {
	  len = BuildStatus(msg, sizeof(msg), "ADXL355_INIT_FAILED", HAL_GetTick());
	  SendMessage(msg, sizeof(msg), len);
	  Error_Handler();
  }


  CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
  DWT->CYCCNT = 0;
  DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;


  uint32_t processed_buffer_count = 0;
  ConditionMonitor monitor;
  ConditionMonitor_Init(&monitor);

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */

	  ADXL355_Buffer *buffer_to_process = ready_buffer;

	  if (buffer_to_process != NULL)
	  {
	      ADXL355_Features features;
	      SpectrumFeatures spectrum;

	      uint32_t start_cycles = DWT->CYCCNT;

	      SignalProcessing_Process(
	          buffer_to_process,
	          &features,
	          &spectrum
	      );

	      ConditionResult condition = ConditionMonitor_Update(
	          &monitor,
	          features.vibration_level_g,
	          features.max_p2p_g,
	          spectrum.dominant_frequency_hz,
	          spectrum.dominant_magnitude_g,
	          spectrum.peak_ratio
	      );

	      processed_buffer_count++;

	      uint32_t elapsed_cycles = DWT->CYCCNT - start_cycles;

	      float processing_time_us =
	          (float)elapsed_cycles * 1000000.0f / SystemCoreClock;

	      ready_buffer = NULL;

	      len = BuildTelemetry(
	          msg,
	          sizeof(msg),
	          processed_buffer_count,
	          HAL_GetTick(),
	          &features,
	          spectrum.dominant_frequency_hz,
	          spectrum.dominant_magnitude_g,
	          spectrum.noise_floor_g,
	          spectrum.peak_ratio,
	          &condition,
	          dropped_buffer_count,
	          dma_start_fail_count,
	          spi_error_count,
	          processing_time_us
	      );

	      SendMessage(msg, sizeof(msg), len);
	  }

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

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE2);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = 16;
  RCC_OscInitStruct.PLL.PLLN = 336;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV4;
  RCC_OscInitStruct.PLL.PLLQ = 7;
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

/**
  * @brief SPI2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_SPI2_Init(void)
{

  /* USER CODE BEGIN SPI2_Init 0 */

  /* USER CODE END SPI2_Init 0 */

  /* USER CODE BEGIN SPI2_Init 1 */

  /* USER CODE END SPI2_Init 1 */
  /* SPI2 parameter configuration*/
  hspi2.Instance = SPI2;
  hspi2.Init.Mode = SPI_MODE_MASTER;
  hspi2.Init.Direction = SPI_DIRECTION_2LINES;
  hspi2.Init.DataSize = SPI_DATASIZE_8BIT;
  hspi2.Init.CLKPolarity = SPI_POLARITY_LOW;
  hspi2.Init.CLKPhase = SPI_PHASE_1EDGE;
  hspi2.Init.NSS = SPI_NSS_SOFT;
  hspi2.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_8;
  hspi2.Init.FirstBit = SPI_FIRSTBIT_MSB;
  hspi2.Init.TIMode = SPI_TIMODE_DISABLE;
  hspi2.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
  hspi2.Init.CRCPolynomial = 10;
  if (HAL_SPI_Init(&hspi2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN SPI2_Init 2 */

  /* USER CODE END SPI2_Init 2 */

}

/**
  * @brief TIM2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM2_Init(void)
{

  /* USER CODE BEGIN TIM2_Init 0 */

  /* USER CODE END TIM2_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  /* USER CODE BEGIN TIM2_Init 1 */

  /* USER CODE END TIM2_Init 1 */
  htim2.Instance = TIM2;
  htim2.Init.Prescaler = 8399;
  htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim2.Init.Period = 4999;
  htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim2) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim2, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim2, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM2_Init 2 */

  /* USER CODE END TIM2_Init 2 */

}

/**
  * @brief USART2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART2_UART_Init(void)
{

  /* USER CODE BEGIN USART2_Init 0 */

  /* USER CODE END USART2_Init 0 */

  /* USER CODE BEGIN USART2_Init 1 */

  /* USER CODE END USART2_Init 1 */
  huart2.Instance = USART2;
  huart2.Init.BaudRate = 115200;
  huart2.Init.WordLength = UART_WORDLENGTH_8B;
  huart2.Init.StopBits = UART_STOPBITS_1;
  huart2.Init.Parity = UART_PARITY_NONE;
  huart2.Init.Mode = UART_MODE_TX_RX;
  huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart2.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART2_Init 2 */

  /* USER CODE END USART2_Init 2 */

}

/**
  * Enable DMA controller clock
  */
static void MX_DMA_Init(void)
{

  /* DMA controller clock enable */
  __HAL_RCC_DMA1_CLK_ENABLE();

  /* DMA interrupt init */
  /* DMA1_Stream3_IRQn interrupt configuration */
  HAL_NVIC_SetPriority(DMA1_Stream3_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(DMA1_Stream3_IRQn);
  /* DMA1_Stream4_IRQn interrupt configuration */
  HAL_NVIC_SetPriority(DMA1_Stream4_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(DMA1_Stream4_IRQn);

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOH_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(ADXL355_CS_GPIO_Port, ADXL355_CS_Pin, GPIO_PIN_SET);

  /*Configure GPIO pin : B1_Pin */
  GPIO_InitStruct.Pin = B1_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_FALLING;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(B1_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : ADXL355_DRDY_Pin */
  GPIO_InitStruct.Pin = ADXL355_DRDY_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_RISING;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(ADXL355_DRDY_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : LD2_Pin */
  GPIO_InitStruct.Pin = LD2_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(LD2_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : ADXL355_CS_Pin */
  GPIO_InitStruct.Pin = ADXL355_CS_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(ADXL355_CS_GPIO_Port, &GPIO_InitStruct);

  /* EXTI interrupt init*/
  HAL_NVIC_SetPriority(EXTI0_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(EXTI0_IRQn);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == TIM2)
    {
        HAL_GPIO_TogglePin(LD2_GPIO_Port, LD2_Pin);
    }
}

void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
	if (GPIO_Pin == ADXL355_DRDY_Pin) {
		drdy_events++;
		if (ADXL355_StartReadDMA(&hspi2) != HAL_OK) {
			dma_start_fail_count++;
		}
	}
}

void HAL_SPI_TxRxCpltCallback(SPI_HandleTypeDef *hspi)
{
    if (hspi->Instance == SPI2)
    {
        int32_t x_raw, y_raw, z_raw;
        ADXL355_CompleteReadDMA(&x_raw, &y_raw, &z_raw);

        active_buffer->x[active_buffer->index] = x_raw;
        active_buffer->y[active_buffer->index] = y_raw;
        active_buffer->z[active_buffer->index] = z_raw;
        active_buffer->index++;

        if (active_buffer->index == ADXL355_BUFFER_SIZE) {
        	if (ready_buffer == NULL) {
        		ready_buffer = active_buffer;
				if (active_buffer == &buffer_a) {
					active_buffer = &buffer_b;
				} else {
					active_buffer = &buffer_a;
				}
        	} else {
        		dropped_buffer_count++;
        	}
			active_buffer->index = 0;
        }
    }
}

void HAL_SPI_ErrorCallback(SPI_HandleTypeDef *hspi)
{
    if (hspi->Instance == SPI2) {
        spi_error_count++;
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
