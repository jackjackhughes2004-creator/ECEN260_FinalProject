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
#include <string.h> // library for C strings
#include <stdbool.h>
#include <stdlib.h>
#include <errno.h>
#include <limits.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */
// 1602 I2C address
#define I2C_ADDR 0x27 // I2C address of the PCF8574

// 1602 dimensions
#define LCD_ROWS 2 // Number of rows on the LCD
#define LCD_COLS 16 // Number of columns on the LCD

// 1602 message bit numbers
#define DC_BIT 0 // Data/Command bit (register select bit)
#define EN_BIT 2 // Enable bit
#define BL_BIT 3 // Backlight bit
#define D4_BIT 4 // Data 4 bit
#define D5_BIT 5 // Data 5 bit
#define D6_BIT 6 // Data 6 bit
#define D7_BIT 7 // Data 7 bit
#define UART_DELAY 100 // wait max of 100 ms between frames in message
#define MAX_MESSAGE_SIZE 100 // 100 characters maximum message size
/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
ADC_HandleTypeDef hadc1;

I2C_HandleTypeDef hi2c1;

TIM_HandleTypeDef htim16;

UART_HandleTypeDef huart2;

/* USER CODE BEGIN PV */
volatile int password_index = 0, num_attempts = 0, allowed_attempts = 3, blinks = 0;
int temporary_password[5];
int current_password[5] = {1, 1, 1, 1, 1};
volatile bool locked = false, correct = true, lockdown = false, override = false, update = true, show_password = true;
volatile bool set_system = false, reset_password_u = true, changed = true, awaiting_admin = false, load_password = false;
volatile bool reset_password_a = false, change_attempts = false;
volatile uint8_t buttonPressed = 0;
volatile unsigned long lastButtonPressTime;
uint32_t lastLedBlink;
volatile uint8_t from_putty[MAX_MESSAGE_SIZE] = {0}; // char array to store message received
uint8_t to_putty[MAX_MESSAGE_SIZE] = {0}; // char array to store response message
volatile uint8_t uart2_byte; // byte received from UART2
volatile uint8_t buffer_position = 0; // how many bytes received so far in message
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_ADC1_Init(void);
static void MX_I2C1_Init(void);
static void MX_USART2_UART_Init(void);
static void MX_TIM16_Init(void);
/* USER CODE BEGIN PFP */
void CharLCD_Write_Nibble (uint8_t nibble, uint8_t dc);
void CharLCD_Send_Cmd(uint8_t cmd);
void CharLCD_Send_Data(uint8_t data);
void CharLCD_Init();
void CharLCD_Write_String(char *str);
void CharLCD_Set_Cursor(uint8_t row, uint8_t column);
void CharLCD_Clear(void);
uint8_t potentiometer_decode();
void Locked_Protocol(void);
void Unlocked_Protocol(void);
void Lockdown_Protocol(void);
void Lockdown_Overriden(void);
void LED_Blink(GPIO_TypeDef* GPIOx, uint16_t GPIO_Pin, uint32_t time);
void Decode_Print(uint8_t key);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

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
  MX_ADC1_Init();
  MX_I2C1_Init();
  MX_USART2_UART_Init();
  MX_TIM16_Init();
  /* USER CODE BEGIN 2 */
  CharLCD_Init(); // Initialize the LCD
  CharLCD_Set_Cursor(0,0); // Set cursor to row 0, column 0
  CharLCD_Write_String("STATUS:");
  CharLCD_Set_Cursor(1,0); // Set cursor to row 1, column 0
  CharLCD_Write_String("PASSWORD:");
  CharLCD_Set_Cursor(1,14); // Set cursor to row 1, column 3
  CharLCD_Write_String("|");
  lastButtonPressTime = HAL_GetTick(); // get current time in milliseconds
  HAL_TIM_Base_Start_IT(&htim16); // Start Timer16
  HAL_UART_Receive_IT(&huart2, (uint8_t*)&uart2_byte, 1); // Start UART2 to receive interrupts
  blinks = allowed_attempts;
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
	  HAL_GPIO_WritePin(Board_LED_GPIO_Port, Board_LED_Pin, HAL_GPIO_ReadPin(Register_Data_GPIO_Port, Register_Data_Pin));
	  if (buttonPressed){
		  buttonPressed = 0;

		  if (potentiometer_decode() == 0){
			  set_system = true;
		  }else{
			  if(show_password){
				  CharLCD_Set_Cursor(1,9+password_index); // Set cursor to row 1, column 0
				  Decode_Print(potentiometer_decode());
			  }else{
				  CharLCD_Set_Cursor(1,9+password_index); // Set cursor to row 1, column 9
				  CharLCD_Write_String("*");
			  }

			  if (password_index < 5){
				  temporary_password[password_index++] = potentiometer_decode();
			  }

		      if (password_index >= 5){

		    	  if(reset_password_u){
		    		  // Store new password
		    		  for (int i = 0; i < 5; i++){
		    			  current_password[i] = temporary_password[i];
		    		  }
		    		  reset_password_u = false;
		    		  HAL_GPIO_WritePin(white_LED_GPIO_Port, white_LED_Pin, 1);
		    		  CharLCD_Set_Cursor(0,7); // Set cursor to row 0, column 7
		    		  CharLCD_Write_String("SET     ");
		    	  }else{
		    		  correct = true;

		    		  for (int i = 0; i < 5; i++){
		    			  if (current_password[i] != temporary_password[i]){
		    				  correct = false;
		    				  break;
		    			  }
		    		  }

		    		  if (correct & !locked){
		    			  Locked_Protocol();
		    		  }else if (correct & locked){
		    			  Unlocked_Protocol();
		    		  }else{

		    			  num_attempts++; // Add an incorrect attempt to tracker

		    			  if (num_attempts >= allowed_attempts){
		    				  Lockdown_Protocol();
		    			  }else if (num_attempts == (allowed_attempts - 1)){
		    				  HAL_GPIO_WritePin(yellow_LED_GPIO_Port, yellow_LED_Pin, 1);
		    			  }else{
		    				  blinks = 0;
//		    				  for (int i = 0; i < allowed_attempts; i++){
//		    					  HAL_GPIO_WritePin(yellow_LED_GPIO_Port, yellow_LED_Pin, 1);
//		    					  HAL_Delay(100);
//		    					  HAL_GPIO_WritePin(yellow_LED_GPIO_Port, yellow_LED_Pin, 0);
//		    					  HAL_Delay(100);
//		    				  }
		    			  }

		    		  }
		    	  }
		    	  HAL_Delay(250);
		    	  set_system = true;
		      }
		  }
	  }
  	  if (blinks < (allowed_attempts - num_attempts) * 2){
  		  LED_Blink(yellow_LED_GPIO_Port, yellow_LED_Pin, 200);
  	  }
	  if (lockdown){
		  LED_Blink(GPIOB, red_LED_Pin | buzzer_Pin, 250);
      }
	  if (override){
		  override = false;
		  Lockdown_Overriden();
	  }
	  if (update){
		  if (locked && (HAL_GPIO_ReadPin(reed_switch_GPIO_Port, reed_switch_Pin)) && !lockdown){
			  Lockdown_Protocol();
		  }
		  CharLCD_Set_Cursor(1,15); // Set cursor to row 1, column 0
		  Decode_Print(potentiometer_decode());
		  update = false;
	  }
	  if (set_system){
		  set_system = false;
		  password_index = 0;
		  CharLCD_Set_Cursor(1,9);
		  CharLCD_Write_String("     ");
	  }
	  if (reset_password_u | reset_password_a){
		  if(changed){
			  changed = false;
			  set_system = true;
			  Unlocked_Protocol();
			  CharLCD_Set_Cursor(0,7); // Set cursor to row 0, column 7
			  CharLCD_Write_String("UNSET   ");
		  }
		  LED_Blink(white_LED_GPIO_Port, white_LED_Pin, 500);
	  }else if(!reset_password_a){
		  if(changed){
			  changed = false;
			  HAL_GPIO_WritePin(white_LED_GPIO_Port, white_LED_Pin, 1);
			  CharLCD_Set_Cursor(0,7); // Set cursor to row 0, column 7
			  CharLCD_Write_String("SET     ");
		  }
	  }
	  if (show_password){
		  if (load_password){
			  load_password = false;
			  CharLCD_Set_Cursor(1,9); // Set cursor to row 1, column 0
			  for (int i = 0; i < password_index; i++){
				  Decode_Print(temporary_password[i]);
			  }
		  }
	  }else{
		  if (load_password){
			  CharLCD_Set_Cursor(1,9); // Set cursor to row 1, column 0
			  for (int i = 0; i < password_index; i++){
				  CharLCD_Write_String("*");
			  }
		  }
	  }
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

  /** Configure the main internal regulator output voltage
  */
  if (HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = 1;
  RCC_OscInitStruct.PLL.PLLN = 10;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV7;
  RCC_OscInitStruct.PLL.PLLQ = RCC_PLLQ_DIV2;
  RCC_OscInitStruct.PLL.PLLR = RCC_PLLR_DIV2;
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
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_4) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief ADC1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_ADC1_Init(void)
{

  /* USER CODE BEGIN ADC1_Init 0 */

  /* USER CODE END ADC1_Init 0 */

  ADC_MultiModeTypeDef multimode = {0};
  ADC_ChannelConfTypeDef sConfig = {0};

  /* USER CODE BEGIN ADC1_Init 1 */

  /* USER CODE END ADC1_Init 1 */

  /** Common config
  */
  hadc1.Instance = ADC1;
  hadc1.Init.ClockPrescaler = ADC_CLOCK_ASYNC_DIV1;
  hadc1.Init.Resolution = ADC_RESOLUTION_12B;
  hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  hadc1.Init.ScanConvMode = ADC_SCAN_DISABLE;
  hadc1.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
  hadc1.Init.LowPowerAutoWait = DISABLE;
  hadc1.Init.ContinuousConvMode = DISABLE;
  hadc1.Init.NbrOfConversion = 1;
  hadc1.Init.DiscontinuousConvMode = DISABLE;
  hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  hadc1.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
  hadc1.Init.DMAContinuousRequests = DISABLE;
  hadc1.Init.Overrun = ADC_OVR_DATA_PRESERVED;
  hadc1.Init.OversamplingMode = DISABLE;
  if (HAL_ADC_Init(&hadc1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure the ADC multi-mode
  */
  multimode.Mode = ADC_MODE_INDEPENDENT;
  if (HAL_ADCEx_MultiModeConfigChannel(&hadc1, &multimode) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Regular Channel
  */
  sConfig.Channel = ADC_CHANNEL_5;
  sConfig.Rank = ADC_REGULAR_RANK_1;
  sConfig.SamplingTime = ADC_SAMPLETIME_2CYCLES_5;
  sConfig.SingleDiff = ADC_SINGLE_ENDED;
  sConfig.OffsetNumber = ADC_OFFSET_NONE;
  sConfig.Offset = 0;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN ADC1_Init 2 */

  /* USER CODE END ADC1_Init 2 */

}

/**
  * @brief I2C1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_I2C1_Init(void)
{

  /* USER CODE BEGIN I2C1_Init 0 */

  /* USER CODE END I2C1_Init 0 */

  /* USER CODE BEGIN I2C1_Init 1 */

  /* USER CODE END I2C1_Init 1 */
  hi2c1.Instance = I2C1;
  hi2c1.Init.Timing = 0x10D19CE4;
  hi2c1.Init.OwnAddress1 = 0;
  hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c1.Init.OwnAddress2 = 0;
  hi2c1.Init.OwnAddress2Masks = I2C_OA2_NOMASK;
  hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&hi2c1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Analogue filter
  */
  if (HAL_I2CEx_ConfigAnalogFilter(&hi2c1, I2C_ANALOGFILTER_ENABLE) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Digital filter
  */
  if (HAL_I2CEx_ConfigDigitalFilter(&hi2c1, 0) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN I2C1_Init 2 */

  /* USER CODE END I2C1_Init 2 */

}

/**
  * @brief TIM16 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM16_Init(void)
{

  /* USER CODE BEGIN TIM16_Init 0 */

  /* USER CODE END TIM16_Init 0 */

  /* USER CODE BEGIN TIM16_Init 1 */

  /* USER CODE END TIM16_Init 1 */
  htim16.Instance = TIM16;
  htim16.Init.Prescaler = 7999;
  htim16.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim16.Init.Period = 999;
  htim16.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim16.Init.RepetitionCounter = 0;
  htim16.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim16) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM16_Init 2 */

  /* USER CODE END TIM16_Init 2 */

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
  huart2.Init.BaudRate = 9600;
  huart2.Init.WordLength = UART_WORDLENGTH_8B;
  huart2.Init.StopBits = UART_STOPBITS_1;
  huart2.Init.Parity = UART_PARITY_NONE;
  huart2.Init.Mode = UART_MODE_TX_RX;
  huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart2.Init.OverSampling = UART_OVERSAMPLING_16;
  huart2.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
  huart2.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
  if (HAL_UART_Init(&huart2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART2_Init 2 */

  /* USER CODE END USART2_Init 2 */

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
  HAL_GPIO_WritePin(blue_LED_GPIO_Port, blue_LED_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOA, green_LED_Pin|yellow_LED_Pin|Board_LED_Pin|white_LED_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOB, red_LED_Pin|buzzer_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pins : Register_Data_Pin toggle_password_Pin */
  GPIO_InitStruct.Pin = Register_Data_Pin|toggle_password_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_RISING;
  GPIO_InitStruct.Pull = GPIO_PULLDOWN;
  HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

  /*Configure GPIO pin : blue_LED_Pin */
  GPIO_InitStruct.Pin = blue_LED_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(blue_LED_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pins : green_LED_Pin yellow_LED_Pin Board_LED_Pin white_LED_Pin */
  GPIO_InitStruct.Pin = green_LED_Pin|yellow_LED_Pin|Board_LED_Pin|white_LED_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pins : red_LED_Pin buzzer_Pin */
  GPIO_InitStruct.Pin = red_LED_Pin|buzzer_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /*Configure GPIO pin : reed_switch_Pin */
  GPIO_InitStruct.Pin = reed_switch_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(reed_switch_GPIO_Port, &GPIO_InitStruct);

  /* EXTI interrupt init*/
  HAL_NVIC_SetPriority(EXTI0_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(EXTI0_IRQn);

  HAL_NVIC_SetPriority(EXTI9_5_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(EXTI9_5_IRQn);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin){

	unsigned long timeRightNow = HAL_GetTick(); // get current time in milliseconds
	unsigned long timeSinceLastButton = timeRightNow - lastButtonPressTime; // how long since last time

	if (GPIO_Pin == Register_Data_Pin){

		// only count this one if it has been more than 100 ms since the last one
		if (timeSinceLastButton > 250){

			buttonPressed = 1;

			// update time
			lastButtonPressTime = timeRightNow;
		}
	}else if(GPIO_Pin == toggle_password_Pin){
		if (timeSinceLastButton > 500){
			if (show_password){
				show_password = false;
				load_password = true;
			}else{
				show_password = true;
				load_password = true;
			}
			lastButtonPressTime = timeRightNow;
		}
	}
}

uint8_t potentiometer_decode(){
	uint8_t key = 0;

	HAL_ADC_Start(&hadc1);
	HAL_ADC_PollForConversion(&hadc1, HAL_MAX_DELAY);
	uint16_t knobStepNumber = HAL_ADC_GetValue(&hadc1);
	HAL_ADC_Stop(&hadc1);

	if (knobStepNumber < 16){
		key = 0;
	}else if(knobStepNumber < 524){
		key = 1;
	}else if(knobStepNumber < 1032){
		key = 2;
	}else if(knobStepNumber < 1540){
		key = 3;
	}else if(knobStepNumber < 2048){
		key = 4;
	}else if(knobStepNumber < 2556){
		key = 5;
	}else if(knobStepNumber < 3064){
		key = 6;
	}else if(knobStepNumber < 3572){
		key = 7;
	}else if(knobStepNumber < 4080){
		key = 8;
	}else if(knobStepNumber < 4096){
		key = 9;
	}

	return key;
}

void Decode_Print(uint8_t key)
{
	int8_t letter = key + 0x30;
	CharLCD_Send_Data(letter);
}

void Locked_Protocol(){

	HAL_GPIO_WritePin(red_LED_GPIO_Port, red_LED_Pin, 0);
	HAL_GPIO_WritePin(yellow_LED_GPIO_Port, yellow_LED_Pin, 0);
	HAL_GPIO_WritePin(green_LED_GPIO_Port, green_LED_Pin, 0);
	HAL_GPIO_WritePin(blue_LED_GPIO_Port, blue_LED_Pin, 1);
	CharLCD_Set_Cursor(0,7); // Set cursor to row 0, column 7
	CharLCD_Write_String("LOCKED   ");
	locked = true;
	num_attempts = 0;
	HAL_GPIO_WritePin(buzzer_GPIO_Port, buzzer_Pin, 1);
	HAL_Delay(75);
	HAL_GPIO_WritePin(buzzer_GPIO_Port, buzzer_Pin, 0);
	HAL_Delay(25);
	HAL_GPIO_WritePin(buzzer_GPIO_Port, buzzer_Pin, 1);
	HAL_Delay(50);
	HAL_GPIO_WritePin(buzzer_GPIO_Port, buzzer_Pin, 0);
}

void Unlocked_Protocol(){

	HAL_GPIO_WritePin(red_LED_GPIO_Port, red_LED_Pin, 0);
	HAL_GPIO_WritePin(buzzer_GPIO_Port, buzzer_Pin, 0);
	HAL_GPIO_WritePin(yellow_LED_GPIO_Port, yellow_LED_Pin, 0);
	HAL_GPIO_WritePin(blue_LED_GPIO_Port, blue_LED_Pin, 0);
	HAL_GPIO_WritePin(green_LED_GPIO_Port, green_LED_Pin, 1);
	CharLCD_Set_Cursor(0,7); // Set cursor to row 0, column 7
	CharLCD_Write_String("UNLOCKED ");
	locked = false;
	num_attempts = 0;
	HAL_GPIO_WritePin(buzzer_GPIO_Port, buzzer_Pin, 1);
	HAL_Delay(250);
	HAL_GPIO_WritePin(buzzer_GPIO_Port, buzzer_Pin, 0);
}

void LED_Blink(GPIO_TypeDef* GPIOx, uint16_t GPIO_Pin, uint32_t time){

	uint32_t timeRightNow = HAL_GetTick(); // get current time in milliseconds

	if ((timeRightNow - lastLedBlink) > time){
		HAL_GPIO_TogglePin(GPIOx, GPIO_Pin); // Makes the red alarm LED blink
		lastLedBlink = timeRightNow;
		blinks++;
	}
}

void Lockdown_Protocol(){

	HAL_NVIC_DisableIRQ(EXTI0_IRQn);
	HAL_GPIO_WritePin(yellow_LED_GPIO_Port, yellow_LED_Pin, 0);
	HAL_GPIO_WritePin(green_LED_GPIO_Port, green_LED_Pin, 0);
	HAL_GPIO_WritePin(blue_LED_GPIO_Port, blue_LED_Pin, 0);
	CharLCD_Set_Cursor(0,7); // Set cursor to row 0, column 7
	CharLCD_Write_String("BREACH   ");
	lockdown = true;
	strncpy((char*)to_putty, "System Locked Down\n\r", MAX_MESSAGE_SIZE);
	HAL_UART_Transmit(&huart2, to_putty, strlen((char*)to_putty), UART_DELAY);
	memset(to_putty,  0, sizeof(to_putty));
	memset((void*)from_putty, 0, sizeof(from_putty));   			// Clears buffer and resets index for puTTY
	buffer_position = 0;

}

void Lockdown_Overriden(){

	lockdown = false;
	Unlocked_Protocol();

	set_system = true;

	__HAL_GPIO_EXTI_CLEAR_IT(Register_Data_Pin);
	HAL_NVIC_ClearPendingIRQ(EXTI0_IRQn);
	HAL_NVIC_EnableIRQ(EXTI0_IRQn);
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart){
	if (huart == &huart2){

		if ((uart2_byte != '\r') && (uart2_byte != '\n') && (uart2_byte != '\0')){

			if (buffer_position < (sizeof(from_putty) - 1U)){
				from_putty[buffer_position] = uart2_byte;
				buffer_position++;
				from_putty[buffer_position] = '\0';
			}
		}else if (buffer_position == 0){
			// Ignore extra \r or \n on an empty buffer
		}else if (awaiting_admin == true){
			if (strcmp((char*)from_putty, "EXIT") == 0){
				awaiting_admin = false;
			}else if (reset_password_a){
				if (buffer_position == 5){
					bool all_digits = true;
					for (int i = 0; i < 5; i++){
						if (from_putty[i] < '1' || from_putty[i] > '9'){
							all_digits = false;
							break;
						}
					}

					if (!all_digits){
						strncpy((char*)to_putty, "Invalid Password (parameters: 5 positive digits.)\n\r", MAX_MESSAGE_SIZE);
					} else {
						for (int i = 0; i < 5; i++){
							current_password[i] = from_putty[i] - '0';
						}
						awaiting_admin = false;
						reset_password_a = false;
						changed = true;
						strncpy((char*)to_putty, "Password Successfully Changed \n\r\n\r", MAX_MESSAGE_SIZE);
					}
				}else{
					strncpy((char*)to_putty, "Invalid Password (parameters: 5 positive digits.)\n\r", MAX_MESSAGE_SIZE);
				}

				HAL_UART_Transmit(&huart2, to_putty, strlen((char*)to_putty), UART_DELAY);
				memset(to_putty, 0, sizeof(to_putty));
				memset((void*)from_putty, 0, sizeof(from_putty));
				buffer_position = 0;
			}else if(change_attempts){
				if (buffer_position == 1){
					bool all_digits = true;
					if (from_putty[0] < '1' || from_putty[0] > '9'){
						all_digits = false;
					}

					if (!all_digits){
						strncpy((char*)to_putty, "Invalid Entry (Attempt Parameters: 1 positive digit.)\n\r", MAX_MESSAGE_SIZE);
					} else {
						allowed_attempts = from_putty[0] - '0';
						blinks = allowed_attempts;
						awaiting_admin = false;
						strncpy((char*)to_putty, "Allowed Attempts Successfully Changed \n\r\n\r", MAX_MESSAGE_SIZE);
					}
				}
				else{
					strncpy((char*)to_putty, "Invalid Entry (Attempt Parameters: 1 positive digit.)\n\r", MAX_MESSAGE_SIZE);
				}

				HAL_UART_Transmit(&huart2, to_putty, strlen((char*)to_putty), UART_DELAY);
				memset(to_putty, 0, sizeof(to_putty));
				memset((void*)from_putty, 0, sizeof(from_putty));
				buffer_position = 0;
			}
		}else{
			if (strcmp((char*)from_putty, "OVERRIDE") == 0){
				override = true;
				strncpy((char*)to_putty, "Lockdown Protocol Overridden \n\r\n\r", MAX_MESSAGE_SIZE);
			}else if(strcmp((char*)from_putty, "HIDE_PW") == 0){
				show_password = false;
				load_password = true;
				strncpy((char*)to_putty, "Password Hidden \n\r\n\r", MAX_MESSAGE_SIZE);
			}else if(strcmp((char*)from_putty, "SHOW_PW") == 0){
				show_password = true;
				load_password = true;
				strncpy((char*)to_putty, "Password Shown \n\r\n\r", MAX_MESSAGE_SIZE);
			}else if(strcmp((char*)from_putty, "RST_PWU") == 0){
				changed = true;
				reset_password_u = true;
				strncpy((char*)to_putty, "Reset Password. Awaiting User Password \n\r\n\r", MAX_MESSAGE_SIZE);
			}else if(strcmp((char*)from_putty, "RST_PWA") == 0){
				awaiting_admin = true;
				changed = true;
				reset_password_a = true;
				strncpy((char*)to_putty, "Reset Password. Awaiting Admin Password: ", MAX_MESSAGE_SIZE);
			}else if(strcmp((char*)from_putty, "ATTEMPTS") == 0){
				awaiting_admin = true;
				change_attempts = true;
				strncpy((char*)to_putty, "Change Attempts Allowed. Awaiting Number: ", MAX_MESSAGE_SIZE);
			}else if(strcmp((char*)from_putty, "HELP") == 0){
				strncpy((char*)to_putty, "OVERRIDE -> Overrides Lockdown \n\r"
										 "HIDE_PW --> Hides Entered Digits \n\r", MAX_MESSAGE_SIZE);
				HAL_UART_Transmit(&huart2, to_putty, strlen((char*)to_putty), UART_DELAY);
				memset(to_putty, 0, sizeof(to_putty));

				strncpy((char*)to_putty, "SHOW_PW --> Shows Entered Digits \n\r"
										 "RST_PWU --> Allows User to Change Password \n\r", MAX_MESSAGE_SIZE);
				HAL_UART_Transmit(&huart2, to_putty, strlen((char*)to_putty), UART_DELAY);
				memset(to_putty, 0, sizeof(to_putty));

				strncpy((char*)to_putty, "RST_PWA --> Allows Admin to Change Password \n\r"
										 "ATTEMPTS -> Allows Admin to Change Attempt Amount \n\r", MAX_MESSAGE_SIZE);
				HAL_UART_Transmit(&huart2, to_putty, strlen((char*)to_putty), UART_DELAY);
				memset(to_putty, 0, sizeof(to_putty));

				strncpy((char*)to_putty, "EXIT -----> Cancels 'awaiting_admin' \n\r\n\r", MAX_MESSAGE_SIZE);
			}else if(strcmp((char*)from_putty, "GET_PASSWORD") == 0){
				strncpy((char*)to_putty, "Current Password Is: ", MAX_MESSAGE_SIZE);
				for (int i = 0; i < 5; i++){
				    to_putty[21 + i] = current_password[i] + '0';
				}
				to_putty[26] = '\r';
				to_putty[27] = '\n';
				to_putty[28] = '\0';
			}else{
				strncpy((char*)to_putty, "Task Unrecognized \n\r\n\r", MAX_MESSAGE_SIZE);
			}

			HAL_UART_Transmit(&huart2, to_putty, strlen((char*)to_putty), UART_DELAY);
			memset(to_putty, 0, sizeof(to_putty));
			memset((void*)from_putty, 0, sizeof(from_putty));
			buffer_position = 0;
		}

		HAL_UART_Receive_IT(&huart2, (uint8_t*)&uart2_byte, 1);
	}
}

void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim){

	// Check which timer triggered this callback
	// if the triggered timer was Timer 16
	if (htim == &htim16){
		update = true;
	}
}


/**
 * @brief Write a 4-bit nibble to the LCD via I2C
 * @param nibble: 4-bit data to send (lower 4 bits)
 * @param dc: data/command (1 = data, 0 = command)
 * @retval None
 */
void CharLCD_Write_Nibble(uint8_t nibble, uint8_t dc){
	uint8_t data = nibble << D4_BIT; // Shift nibble to D4-D7 position
	data |= dc << DC_BIT; // Set DC bit for data/command selection
	data |= 1 << BL_BIT; // Include backlight state in data
	data |= 1 << EN_BIT; // Set enable bit high
	HAL_I2C_Master_Transmit(&hi2c1, I2C_ADDR << 1, &data, 1, 100); // Send data with EN high
	HAL_Delay(1); // Wait for data setup
	data &= ~(1 << EN_BIT); // Clear enable bit (falling edge triggers LCD)
	HAL_I2C_Master_Transmit(&hi2c1, I2C_ADDR << 1, &data, 1, 100); // Send data with EN low
}

/**
 * @brief Send command to LCD
 * @param cmd: 8-bit command to send to LCD controller
 * @retval None
 */
void CharLCD_Send_Cmd(uint8_t cmd){
	uint8_t upper_nibble = cmd >> 4; // Extract upper 4 bits
	uint8_t lower_nibble = cmd & 0x0F; // Extract lower 4 bits
	CharLCD_Write_Nibble(upper_nibble, 0); // Send upper nibble (DC=0 for command)
	CharLCD_Write_Nibble(lower_nibble, 0); // Send lower nibble (DC=0 for command)
	if (cmd == 0x01 || cmd == 0x02){ // Clear display or return home commands
		HAL_Delay(2); // These commands need extra time
	}
}

/**
 * @brief Send data (character) to LCD
 * @param data: 8-bit character data to display
 * @retval None
 */
void CharLCD_Send_Data(uint8_t data) {
	uint8_t upper_nibble = data >> 4; // Extract upper 4 bits
	uint8_t lower_nibble = data & 0x0F; // Extract lower 4 bits
	CharLCD_Write_Nibble(upper_nibble, 1); // Send upper nibble (DC=1 for data)
	CharLCD_Write_Nibble(lower_nibble, 1); // Send lower nibble (DC=1 for data)
}

/**
 * @brief Initialize LCD in 4-bit mode via I2C
 * @param None
 * @retval None
 */
void CharLCD_Init(){
	HAL_Delay(50); // Wait for LCD power-on reset (>40ms)
	CharLCD_Write_Nibble(0x03, 0); // Function set: 8-bit mode (first attempt)
	HAL_Delay(5); // Wait >4.1ms
	CharLCD_Write_Nibble(0x03, 0); // Function set: 8-bit mode (second attempt)
	HAL_Delay(1); // Wait >100us
	CharLCD_Write_Nibble(0x03, 0); // Function set: 8-bit mode (third attempt)
	HAL_Delay(1); // Wait >100us
	CharLCD_Write_Nibble(0x02, 0); // Function set: switch to 4-bit mode
	CharLCD_Send_Cmd(0x28); // Function set: 4-bit, 2 lines, 5x8 font
	CharLCD_Send_Cmd(0x0C); // Display control: display on/cursor off/blink off
	CharLCD_Send_Cmd(0x06); // Entry mode: increment cursor, no shift
	CharLCD_Send_Cmd(0x01); // Clear display
	HAL_Delay(2); // Wait for clear display command
}

/**
 * @brief Write string to LCD at current cursor position
 * @param str: Pointer to null-terminated string
 * @retval None
 */
void CharLCD_Write_String(char *str){
	while (*str){ // Loop until null terminator
	CharLCD_Send_Data(*str++); // Send each character and increment pointer
	}
}

/**
 * @brief Set cursor position on LCD
 * @param row: Row number (0 or 1 for 2-line display)
 * @param column: Column number (0 to display width - 1)
 * @retval None
 */
void CharLCD_Set_Cursor(uint8_t row, uint8_t column){
	uint8_t address;
	switch (row){
	case 0:
		address = 0x00; break; // First line starts at address 0x00
	case 1:
		address = 0x40; break; // Second line starts at address 0x40
	default:
		address = 0x00; // Default to first line for invalid row
	}
	address += column; // Add column offset
	CharLCD_Send_Cmd(0x80 | address); // Set DDRAM address command (0x80 + address)
}

/**
 * @brief Clear LCD display and return cursor to home position
 * @param None
 * @retval None
 */
void CharLCD_Clear(void){
	CharLCD_Send_Cmd(0x01); // Clear display command
	HAL_Delay(2); // Wait for command execution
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
