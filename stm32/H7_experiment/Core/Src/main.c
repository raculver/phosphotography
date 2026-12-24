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

DAC_HandleTypeDef hdac1;
DMA_HandleTypeDef hdma_dac1_ch1;
DMA_HandleTypeDef hdma_dac1_ch2;

TIM_HandleTypeDef htim2;
TIM_HandleTypeDef htim4;
TIM_HandleTypeDef htim5;
DMA_HandleTypeDef hdma_tim4_up;

UART_HandleTypeDef huart3;

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MPU_Config(void);
static void MX_GPIO_Init(void);
static void MX_DMA_Init(void);
static void MX_DAC1_Init(void);
static void MX_TIM5_Init(void);
static void MX_TIM2_Init(void);
static void MX_TIM4_Init(void);
static void MX_USART3_UART_Init(void);
/* USER CODE BEGIN PFP */
void SetupDMAs();
void Register_PWM_DMA();
void FillDACBuffer_x(uint32_t start, uint32_t count);
void FillDACBuffer_y(uint32_t start, uint32_t count);
void FillDMABuffer_z(uint32_t start, uint32_t count);
void Init_BufferLoad();
void StartBrrt();
void PWM_DMA_CpltTransferCallback(DMA_HandleTypeDef *hdma);
void PWM_DMA_HalfCpltTransferCallback(DMA_HandleTypeDef *hdma);
void PWM_DMA_ErrorCallback(DMA_HandleTypeDef *hdma);
void HelloWorld();
void HelloBrrt();
void ReceiveNextMessage();
void ReceiveSettings();
void PrepareData();
void PrepareData_x(uint32_t offset);
void PrepareData_y(uint32_t offset);
void PrepareData_z(uint32_t offset);
void PrepareCheckerboard();
void PrepareCheckerboard_x(uint32_t offset);
void PrepareCheckerboard_y(uint32_t offset);
void PrepareCheckerboard_z(uint32_t offset);

uint8_t Convert3BitBufferTo8Bit(uint8_t *data, uint32_t index);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

#define CHECKER_BOARD_TEST

#define DAC_BUFFER_SIZE 1024
uint32_t sample_index_x = 0;
uint32_t sample_index_y = 0;
uint32_t sample_index_z = 0;

// Image Options
#define WIDTH 240
#define HEIGHT 180
#define RETRACE 24
#define WIDTH_RETRACE (WIDTH + RETRACE)

// Data storage options
#define Z_VAL_STORE_SIZE 18750 // byte count of stored z values
#define MAX_SAMPLES (Z_VAL_STORE_SIZE * 8U / 3U)
const uint32_t MOST_LENGTH = HEIGHT*WIDTH_RETRACE;
const uint32_t TOTAL_LENGTH = MOST_LENGTH + RETRACE;
uint32_t z_value_3bit_count = Z_VAL_STORE_SIZE * 8 / 3; // 3bit count
uint32_t z_used_bytes = 0; //... actual number of bytes being sent over UART
uint32_t nSamps = 0; //actual number of samps loaded
uint8_t z_value_store[Z_VAL_STORE_SIZE]; // 50k x 3 bit samples.
uint8_t data_loaded = 0;


// make linker use dma buffer in linker script... SRAM1-3
__attribute__((section(".dma_buffer"), aligned(32)))
uint16_t sample_array_x [MAX_SAMPLES];
__attribute__((section(".dma_buffer"), aligned(32)))
uint16_t sample_array_y [MAX_SAMPLES];
// store this in AXI SRAM (default)
uint32_t sample_array_z [MAX_SAMPLES];

//uint32_t sample_array_z [50000];
uint16_t buffer_x[DAC_BUFFER_SIZE];
uint16_t buffer_y[DAC_BUFFER_SIZE];
uint32_t buffer_z[DAC_BUFFER_SIZE];

uint32_t idle_cpu_ctr = 0;
volatile uint32_t x_callback_count = 0;
volatile uint32_t y_callback_count = 0;
volatile uint32_t z_callback_count = 0;

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MPU Configuration--------------------------------------------------------*/
  MPU_Config();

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
  MX_DAC1_Init();
  MX_TIM5_Init();
  MX_TIM2_Init();
  MX_TIM4_Init();
  MX_USART3_UART_Init();
  /* USER CODE BEGIN 2 */

  HelloWorld();
#ifndef CHECKER_BOARD_TEST
  ReceiveSettings();
  PrepareData();
#endif
  SetupDMAs();
  StartBrrt();
  HelloBrrt();

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */


  while (1)
  {
	idle_cpu_ctr++;
    /* USER CODE END WHILE */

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

  /** Supply configuration update enable
  */
  HAL_PWREx_ConfigSupply(PWR_LDO_SUPPLY);

  /** Configure the main internal regulator output voltage
  */
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE0);

  while(!__HAL_PWR_GET_FLAG(PWR_FLAG_VOSRDY)) {}

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_DIV1;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = 4;
  RCC_OscInitStruct.PLL.PLLN = 30;
  RCC_OscInitStruct.PLL.PLLP = 2;
  RCC_OscInitStruct.PLL.PLLQ = 2;
  RCC_OscInitStruct.PLL.PLLR = 2;
  RCC_OscInitStruct.PLL.PLLRGE = RCC_PLL1VCIRANGE_3;
  RCC_OscInitStruct.PLL.PLLVCOSEL = RCC_PLL1VCOWIDE;
  RCC_OscInitStruct.PLL.PLLFRACN = 0;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2
                              |RCC_CLOCKTYPE_D3PCLK1|RCC_CLOCKTYPE_D1PCLK1;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.SYSCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB3CLKDivider = RCC_APB3_DIV2;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_APB1_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_APB2_DIV2;
  RCC_ClkInitStruct.APB4CLKDivider = RCC_APB4_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_4) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief DAC1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_DAC1_Init(void)
{

  /* USER CODE BEGIN DAC1_Init 0 */

  /* USER CODE END DAC1_Init 0 */

  DAC_ChannelConfTypeDef sConfig = {0};

  /* USER CODE BEGIN DAC1_Init 1 */

  /* USER CODE END DAC1_Init 1 */

  /** DAC Initialization
  */
  hdac1.Instance = DAC1;
  if (HAL_DAC_Init(&hdac1) != HAL_OK)
  {
    Error_Handler();
  }

  /** DAC channel OUT1 config
  */
  sConfig.DAC_SampleAndHold = DAC_SAMPLEANDHOLD_DISABLE;
  sConfig.DAC_Trigger = DAC_TRIGGER_T4_TRGO;
  sConfig.DAC_OutputBuffer = DAC_OUTPUTBUFFER_ENABLE;
  sConfig.DAC_ConnectOnChipPeripheral = DAC_CHIPCONNECT_DISABLE;
  sConfig.DAC_UserTrimming = DAC_TRIMMING_FACTORY;
  if (HAL_DAC_ConfigChannel(&hdac1, &sConfig, DAC_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }

  /** DAC channel OUT2 config
  */
  if (HAL_DAC_ConfigChannel(&hdac1, &sConfig, DAC_CHANNEL_2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN DAC1_Init 2 */

  /* USER CODE END DAC1_Init 2 */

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
  TIM_OC_InitTypeDef sConfigOC = {0};

  /* USER CODE BEGIN TIM2_Init 1 */

  /* USER CODE END TIM2_Init 1 */
  htim2.Instance = TIM2;
  htim2.Init.Prescaler = 0;
  htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim2.Init.Period = 29;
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
  if (HAL_TIM_PWM_Init(&htim2) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_UPDATE;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim2, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigOC.OCMode = TIM_OCMODE_PWM1;
  sConfigOC.Pulse = 15;
  sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
  sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
  if (HAL_TIM_PWM_ConfigChannel(&htim2, &sConfigOC, TIM_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM2_Init 2 */

  /* USER CODE END TIM2_Init 2 */
  HAL_TIM_MspPostInit(&htim2);

}

/**
  * @brief TIM4 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM4_Init(void)
{

  /* USER CODE BEGIN TIM4_Init 0 */

  /* USER CODE END TIM4_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_SlaveConfigTypeDef sSlaveConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  /* USER CODE BEGIN TIM4_Init 1 */

  /* USER CODE END TIM4_Init 1 */
  htim4.Instance = TIM4;
  htim4.Init.Prescaler = 0;
  htim4.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim4.Init.Period = 239;
  htim4.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim4.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim4) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim4, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sSlaveConfig.SlaveMode = TIM_SLAVEMODE_TRIGGER;
  sSlaveConfig.InputTrigger = TIM_TS_ITR1;
  if (HAL_TIM_SlaveConfigSynchro(&htim4, &sSlaveConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_UPDATE;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim4, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM4_Init 2 */
  __HAL_TIM_ENABLE_DMA(&htim4, TIM_DMA_UPDATE); // we need to manually tell tim4 to generate DMA requests?... this doesn't happen automatically
  /* USER CODE END TIM4_Init 2 */

}

/**
  * @brief TIM5 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM5_Init(void)
{

  /* USER CODE BEGIN TIM5_Init 0 */

  /* USER CODE END TIM5_Init 0 */

  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_OC_InitTypeDef sConfigOC = {0};

  /* USER CODE BEGIN TIM5_Init 1 */

  /* USER CODE END TIM5_Init 1 */
  htim5.Instance = TIM5;
  htim5.Init.Prescaler = 0;
  htim5.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim5.Init.Period = 4294967295;
  htim5.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim5.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_PWM_Init(&htim5) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_UPDATE;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim5, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigOC.OCMode = TIM_OCMODE_PWM1;
  sConfigOC.Pulse = 500;
  sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
  sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
  if (HAL_TIM_PWM_ConfigChannel(&htim5, &sConfigOC, TIM_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM5_Init 2 */

  /* USER CODE END TIM5_Init 2 */
  HAL_TIM_MspPostInit(&htim5);

}

/**
  * @brief USART3 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART3_UART_Init(void)
{

  /* USER CODE BEGIN USART3_Init 0 */

  /* USER CODE END USART3_Init 0 */

  /* USER CODE BEGIN USART3_Init 1 */

  /* USER CODE END USART3_Init 1 */
  huart3.Instance = USART3;
  huart3.Init.BaudRate = 115200;
  huart3.Init.WordLength = UART_WORDLENGTH_8B;
  huart3.Init.StopBits = UART_STOPBITS_1;
  huart3.Init.Parity = UART_PARITY_NONE;
  huart3.Init.Mode = UART_MODE_TX_RX;
  huart3.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart3.Init.OverSampling = UART_OVERSAMPLING_16;
  huart3.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
  huart3.Init.ClockPrescaler = UART_PRESCALER_DIV1;
  huart3.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
  if (HAL_UART_Init(&huart3) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_SetTxFifoThreshold(&huart3, UART_TXFIFO_THRESHOLD_1_8) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_SetRxFifoThreshold(&huart3, UART_RXFIFO_THRESHOLD_1_8) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_DisableFifoMode(&huart3) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART3_Init 2 */

  /* USER CODE END USART3_Init 2 */

}

/**
  * Enable DMA controller clock
  */
static void MX_DMA_Init(void)
{

  /* DMA controller clock enable */
  __HAL_RCC_DMA1_CLK_ENABLE();

  /* DMA interrupt init */
  /* DMA1_Stream0_IRQn interrupt configuration */
  HAL_NVIC_SetPriority(DMA1_Stream0_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(DMA1_Stream0_IRQn);
  /* DMA1_Stream1_IRQn interrupt configuration */
  HAL_NVIC_SetPriority(DMA1_Stream1_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(DMA1_Stream1_IRQn);
  /* DMA1_Stream2_IRQn interrupt configuration */
  HAL_NVIC_SetPriority(DMA1_Stream2_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(DMA1_Stream2_IRQn);

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOD_CLK_ENABLE();

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

// setup DMAS
void SetupDMAs(){
	Register_PWM_DMA();
	Init_BufferLoad();

	// configure DMAs
	if(HAL_DAC_Start_DMA(
			&hdac1,
			DAC_CHANNEL_1,
			(uint32_t*)buffer_x,
			DAC_BUFFER_SIZE,
			DAC_ALIGN_12B_R
	) != HAL_OK){
		Error_Handler();
	}

	if(HAL_DAC_Start_DMA(
			&hdac1,
			DAC_CHANNEL_2,
			(uint32_t*)buffer_y,
			DAC_BUFFER_SIZE,
			DAC_ALIGN_12B_R
	) != HAL_OK){
		Error_Handler();
	}

	if(HAL_DMA_Start_IT(
		&hdma_tim4_up,
		(uint32_t)buffer_z,
		(uint32_t)&htim2.Instance->CCR1,
		DAC_BUFFER_SIZE
	) != HAL_OK){
		Error_Handler();
	}
}

void Register_PWM_DMA(){
	HAL_DMA_RegisterCallback(
		&hdma_tim4_up,
		HAL_DMA_XFER_CPLT_CB_ID,
		PWM_DMA_CpltTransferCallback
	);

	HAL_DMA_RegisterCallback(
		&hdma_tim4_up,
		HAL_DMA_XFER_HALFCPLT_CB_ID,
		PWM_DMA_HalfCpltTransferCallback
	);

	HAL_DMA_RegisterCallback(
			&hdma_tim4_up,
			HAL_DMA_XFER_ERROR_CB_ID,
			PWM_DMA_ErrorCallback
	);
}

// buffer filling
#ifdef CHECKER_BOARD_TEST
	#define RASTER_SIZE 128U
	//#define RASTER_SIZE 256U
	#define RASTER_MASK (RASTER_SIZE - 1U)
	#define DAC_MAX (4096U / RASTER_SIZE)

	void FillDACBuffer_x(uint32_t start, uint32_t count){
		for (uint32_t i = 0; i < count; i++){
			uint32_t n = start + i;
			uint32_t x = n % RASTER_SIZE;

			buffer_x[n % DAC_BUFFER_SIZE] = x * DAC_MAX;
		}
	}

	void FillDACBuffer_y(uint32_t start, uint32_t count){
		for (uint32_t i = 0; i < count; i++){
			uint32_t n = start + i;
			uint32_t y = (n / RASTER_SIZE) % RASTER_SIZE;

			buffer_y[n % DAC_BUFFER_SIZE] = y * DAC_MAX;
		}
	}

	void FillDMABuffer_z(uint32_t start, uint32_t count){
		for (uint32_t i = 0; i < count; i++){
			uint32_t n = start + i;

			uint32_t x = n % RASTER_SIZE;
			uint32_t y = (n / RASTER_SIZE) % RASTER_SIZE;

			uint32_t val = (((x / 8U) + (y / 8U)) % 2U) ? 29U : 0U;

			buffer_z[n % DAC_BUFFER_SIZE] = val;
		}
	}
#else
	void FillDACBuffer_x(uint32_t start, uint32_t count){
		for (uint32_t i = 0; i < count; i++){
			uint32_t idx = start + i;
			buffer_x[idx % DAC_BUFFER_SIZE] = sample_array_x[ idx % nSamps];
		}
	}

	void FillDACBuffer_y(uint32_t start, uint32_t count){
		for (uint32_t i = 0; i < count; i++){
			uint32_t idx = start + i;
			buffer_y[idx % DAC_BUFFER_SIZE] = sample_array_y[ idx % nSamps];
		}
	}

	void FillDMABuffer_z(uint32_t start, uint32_t count){
		for (uint32_t i = 0; i < count; i++){
			uint32_t idx = start + i;
			buffer_z[idx % DAC_BUFFER_SIZE] = sample_array_z[ idx % nSamps];
		}
	}
#endif

// Initial loading of buffer
void Init_BufferLoad(){
	FillDACBuffer_x(0, DAC_BUFFER_SIZE);
	sample_index_x = DAC_BUFFER_SIZE;

	FillDACBuffer_y(0, DAC_BUFFER_SIZE);
	sample_index_y = DAC_BUFFER_SIZE;

	FillDMABuffer_z(0, DAC_BUFFER_SIZE);
	sample_index_z = DAC_BUFFER_SIZE;
}

// start counting
void StartBrrt(){
	if (HAL_TIM_Base_Start(&htim4) != HAL_OK){Error_Handler();}
	if (HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_1) != HAL_OK){Error_Handler();}
}


// DMA Callbacks
void HAL_DAC_ConvCpltCallbackCh1(DAC_HandleTypeDef *hdac){
	FillDACBuffer_x(sample_index_x, DAC_BUFFER_SIZE/2);
	sample_index_x += DAC_BUFFER_SIZE/2;
	x_callback_count ++;
}

void HAL_DAC_ConvHalfCpltCallbackCh1(DAC_HandleTypeDef *hdac){
	FillDACBuffer_x(sample_index_x, DAC_BUFFER_SIZE/2);
	sample_index_x += DAC_BUFFER_SIZE/2;
	x_callback_count ++;
}

void HAL_DACEx_ConvCpltCallbackCh2(DAC_HandleTypeDef *hdac){
	FillDACBuffer_y(sample_index_y, DAC_BUFFER_SIZE/2);
	sample_index_y += DAC_BUFFER_SIZE/2;
	y_callback_count ++;
}

void HAL_DACEx_ConvHalfCpltCallbackCh2(DAC_HandleTypeDef *hdac){
	FillDACBuffer_y(sample_index_y, DAC_BUFFER_SIZE/2);
	sample_index_y += DAC_BUFFER_SIZE/2;
	y_callback_count ++;
}

void PWM_DMA_CpltTransferCallback(DMA_HandleTypeDef *hdma){
	if (hdma == &hdma_tim4_up){
		FillDMABuffer_z(sample_index_z, DAC_BUFFER_SIZE/2);
		sample_index_z += DAC_BUFFER_SIZE/2;
		z_callback_count ++;
	}
}

void PWM_DMA_HalfCpltTransferCallback(DMA_HandleTypeDef *hdma){
	if (hdma == &hdma_tim4_up){
		FillDMABuffer_z(sample_index_z, DAC_BUFFER_SIZE/2);
		sample_index_z += DAC_BUFFER_SIZE/2;
		z_callback_count ++;
	}
}

// DMA Error Handlers
void HAL_DAC_ErrorCallbackCh1(DAC_HandleTypeDef *hdac){
	Error_Handler();
}

void HAL_DACEx_ErrorCallbackCh2(DAC_HandleTypeDef *hdac){
	Error_Handler();
}

void HAL_DACEx_DMAUnderrunCallbackCh2(DAC_HandleTypeDef *hdac){
	Error_Handler();
}

void HAL_DAC_DMAUnderrunCallbackCh1(DAC_HandleTypeDef *hdac){
	Error_Handler();
}

void PWM_DMA_ErrorCallback(DMA_HandleTypeDef *hdma){
	Error_Handler();
}

// Comms functions
void HelloWorld(){
	const uint8_t msg[] = "STM32 Booting\r\n";
	HAL_UART_Transmit(&huart3, (uint8_t*)msg, sizeof(msg) - 1, 1000);
}

void HelloBrrt(){
	const uint8_t msg[] = "Starting Brrt\r\n";
	HAL_UART_Transmit(&huart3, (uint8_t*)msg, sizeof(msg) - 1, 1000);
}

//void ReceiveNextMessage(){
//	uint32_t z_used_bytes = 0;
//	if (HAL_UART_Receive_IT(&huart3, (uint8_t*)&z_used_bytes, 4) != HAL_OK){
//		  Error_Handler();
//	};
//}
//
//void HAL_UART_RxCpltCallback(UART_HandleTypeDef *hdma){
//	if (hdma != &huart3){
//		return;
//	}
//
//	const uint8_t msg[] = "Message Received\r\n";
//	HAL_UART_Transmit(&huart3, (uint8_t*)msg, sizeof(msg) - 1, 1000);
//
//	ReceiveNextMessage();
//}

void ReceiveSettings(){
	uint8_t msg_req_len[] = "Give length\r\n";
	HAL_UART_Transmit(&huart3, (uint8_t*)msg_req_len, sizeof(msg_req_len) - 1, 1000);
	// even though z_used_bytes is a 32 bit, we need to digest it as 4x 8 bit chunks.
	if (HAL_UART_Receive(&huart3, (uint8_t*)&z_used_bytes, 4, HAL_MAX_DELAY) != HAL_OK){Error_Handler();};
	if (z_used_bytes > Z_VAL_STORE_SIZE){
		Error_Handler();
		nSamps = 0U;
		return;
	};

	nSamps = (uint32_t)Z_VAL_STORE_SIZE*8U/3U;
//	if (nSamps != TOTAL_LENGTH){
//		// TODO... total length is hard coded at the moment.
//		uint8_t msg[] = "Sample count mismatch\r\n";
//		HAL_UART_Transmit(&huart3, (uint8_t*)msg, sizeof(msg) - 1, 1000);
//
//		Error_Handler();
//	};

	uint8_t msg_load_start[] = "Load data\r\n";
	HAL_UART_Transmit(&huart3, (uint8_t*)msg_load_start, sizeof(msg_load_start) - 1, 1000);
	if (HAL_UART_Receive(&huart3, z_value_store, z_used_bytes, HAL_MAX_DELAY) != HAL_OK){Error_Handler();};

	uint8_t msg_load_end[] = "Data loaded\r\n";
	HAL_UART_Transmit(&huart3, (uint8_t*)msg_load_end, sizeof(msg_load_end) - 1, 1000);
	data_loaded = 1;
}

// Data Loading
void PrepareData(){
	PrepareData_x(0);
	PrepareData_y(0);
	PrepareData_z(0);
}

void PrepareData_x(uint32_t offset){

	for (uint32_t i=0; i < MAX_SAMPLES; i++){
		sample_array_x[i] = 0;
	}


	for (uint32_t i=0; i < MAX_SAMPLES; i++){
		uint16_t val;
		if ((offset + i)%MAX_SAMPLES < MOST_LENGTH ){
			val = 4095U * (((offset + i) % MAX_SAMPLES) % WIDTH_RETRACE) / (WIDTH-1);
			//val = 4095U * ((start + i) % WIDTH_RETRACE) / (WIDTH-1);
			if (val > 4095){
				val = 0; // this is the retrace period per row
			}
		}
		else{
			val = 0; // this is the retrace period per scan
		}
		sample_array_x[(offset + i)%MAX_SAMPLES] = val;
	}
}

void PrepareData_y(uint32_t offset){
	for (uint32_t i=0; i < MAX_SAMPLES; i++){
		sample_array_y[i] = 0;
	}

	for (uint32_t i=0; i < MAX_SAMPLES; i++){
		uint16_t val;
		if ((offset + i)%MAX_SAMPLES < MOST_LENGTH ){
			val = 4095U * ((offset + i)%MAX_SAMPLES / WIDTH_RETRACE) / (HEIGHT-1);
			//val = 4095U * i / (count -1);
			if (val > 4095){
				val = 0; // this is the retrace period per row
			}
		}
		else{
			val = 0; // this is the retrace period per scan
		}
		sample_array_y[(offset + i) % MAX_SAMPLES] = 4095U-val;
	}
}

void PrepareData_z(uint32_t offset){
	for (uint32_t i=0; i < MAX_SAMPLES; i++){
		sample_array_z[i] = 0;
	}

	for (uint32_t i=0; i < MAX_SAMPLES; i++){
		uint8_t val = Convert3BitBufferTo8Bit(z_value_store, i % z_value_3bit_count);
		sample_array_z[(offset + i) % MAX_SAMPLES] = (uint32_t)val;
	}
}

#define CHECKERBOARD_WIDTH 256
#define CHECKERBOARD_HEIGHT 180
#define CHECKERBOARD_SAMPLES (CHECKERBOARD_WIDTH * CHECKERBOARD_HEIGHT)

void PrepareCheckerboard(){
	nSamps = CHECKERBOARD_SAMPLES;
	PrepareCheckerboard_x(0);
	PrepareCheckerboard_y(0);
	PrepareCheckerboard_z(0);
}

uint16_t i_samp_counter = 0 ;
uint16_t i_samp_counter = 0 ;
uint16_t i_samp_counter = 0 ;

void PrepareCheckerboard_x(uint32_t offset){

	for (uint32_t i=0; i < MAX_SAMPLES; i++){
		sample_array_x[i] = 0;
	}


	for (uint32_t i=0; i < CHECKERBOARD_SAMPLES; i++){
		uint16_t val;
//		if ((offset + i)%MAX_SAMPLES < MOST_LENGTH ){
//			val = 4095U * (((offset + i) % MAX_SAMPLES) % WIDTH_RETRACE) / (WIDTH-1);
//			//val = 4095U * ((start + i) % WIDTH_RETRACE) / (WIDTH-1);
//			if (val > 4095){
//				val = 0; // this is the retrace period per row
//			}
//		}
//		else{
//			val = 0; // this is the retrace period per scan
//		}
//		sample_array_x[(offset + i)%MAX_SAMPLES] = val;

		if (i)
	}
}

void PrepareCheckerboard_y(uint32_t offset){
	for (uint32_t i=0; i < MAX_SAMPLES; i++){
		sample_array_y[i] = 0;
	}

	for (uint32_t i=0; i < MAX_SAMPLES; i++){
		uint16_t val;
		if ((offset + i)%MAX_SAMPLES < MOST_LENGTH ){
			val = 4095U * ((offset + i)%MAX_SAMPLES / WIDTH_RETRACE) / (HEIGHT-1);
			//val = 4095U * i / (count -1);
			if (val > 4095){
				val = 0; // this is the retrace period per row
			}
		}
		else{
			val = 0; // this is the retrace period per scan
		}
		sample_array_y[(offset + i) % MAX_SAMPLES] = 4095U-val;
	}
}

void PrepareCheckerboard_z(uint32_t offset){
	for (uint32_t i=0; i < MAX_SAMPLES; i++){
		sample_array_z[i] = 0;
	}

	for (uint32_t i=0; i < MAX_SAMPLES; i++){
		uint8_t val = Convert3BitBufferTo8Bit(z_value_store, i % z_value_3bit_count);
		sample_array_z[(offset + i) % MAX_SAMPLES] = (uint32_t)val;
	}
}

uint8_t Convert3BitBufferTo8Bit(uint8_t *data, uint32_t index){
	uint32_t bit_index = index * 3;			// find the bit position of the value
	uint32_t byte_index = bit_index / 8;	// find the index of the byte with the starting bit
	uint32_t offset = bit_index % 8;		// find the extra gubbins beyond the integer byte

	uint32_t word = data[byte_index];		// somewhere in this word is our 3 bit number
	if (offset > 5){						// checks if the 3 bits cross into the next byte
		word |= (uint32_t)data[byte_index + 1] << 8; //append the next byte to the word (left shift by a byte)
	}

	//return (word >> offset & 0x07);			// shift right by the number of bits, then AND with 00000111
	return ((word >> offset) & 0x07U) * 29U / 7U;
}

/* USER CODE END 4 */

 /* MPU Configuration */

void MPU_Config(void)
{
  MPU_Region_InitTypeDef MPU_InitStruct = {0};

  /* Disables the MPU */
  HAL_MPU_Disable();

  /** Initializes and configures the Region and the memory to be protected
  */
  MPU_InitStruct.Enable = MPU_REGION_ENABLE;
  MPU_InitStruct.Number = MPU_REGION_NUMBER0;
  MPU_InitStruct.BaseAddress = 0x0;
  MPU_InitStruct.Size = MPU_REGION_SIZE_4GB;
  MPU_InitStruct.SubRegionDisable = 0x87;
  MPU_InitStruct.TypeExtField = MPU_TEX_LEVEL0;
  MPU_InitStruct.AccessPermission = MPU_REGION_NO_ACCESS;
  MPU_InitStruct.DisableExec = MPU_INSTRUCTION_ACCESS_DISABLE;
  MPU_InitStruct.IsShareable = MPU_ACCESS_SHAREABLE;
  MPU_InitStruct.IsCacheable = MPU_ACCESS_NOT_CACHEABLE;
  MPU_InitStruct.IsBufferable = MPU_ACCESS_NOT_BUFFERABLE;

  HAL_MPU_ConfigRegion(&MPU_InitStruct);
  /* Enables the MPU */
  HAL_MPU_Enable(MPU_PRIVILEGED_DEFAULT);

}

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User may add their own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
	const uint8_t msg[] = "Error\r\n";
	HAL_UART_Transmit(&huart3, (uint8_t*)msg, sizeof(msg) - 1, 1000);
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
