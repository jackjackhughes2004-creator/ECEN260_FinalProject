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

// Section 1 of 3 (Start: Code Witten by Jacob Hughes) *This is the only section that contains some code not written
// by me, but I didn't want to have 100 different sections for the parts of code split up. However, most of this section
// written by just me with the occasional part or piece from past labs.
volatile int password_index = 0, num_attempts = 0, allowed_attempts = 3, blinks = 0;
int temporary_password[5]; // Holds what user types to compare with password
int current_password[5] = {1, 1, 1, 1, 1}; // Default password that will be changed immediately
// A lot of bools that each do different things.
// Mostly used to for having something be called in a function and happen in while loop
volatile bool locked = false, correct = true, lockdown = false, override = false, update = true, show_password = true;
volatile bool set_system = false, reset_password_u = true, changed = true, awaiting_admin = false, load_password = false;
volatile bool reset_password_a = false, change_attempts = false;
// End of bools
volatile uint8_t buttonPressed = 0; // Changed by an interrupt and show button press in While Loop
volatile unsigned long lastButtonPressTime; // Measures last time a button interrupt was called for debounce
uint32_t lastLedBlink; // Measures last time the "LED_Blink" was called
volatile uint8_t from_putty[MAX_MESSAGE_SIZE] = {0}; // Char array to store message received
uint8_t to_putty[MAX_MESSAGE_SIZE] = {0}; // Char array to store response message
volatile uint8_t uart2_byte; // Byte received from UART2
volatile uint8_t buffer_position = 0; // How many bytes received so far in message

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_ADC1_Init(void);
static void MX_I2C1_Init(void);
static void MX_USART2_UART_Init(void);
static void MX_TIM16_Init(void);
/* USER CODE BEGIN PFP */

// Initializes all needed and used functions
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
  CharLCD_Init(); // Initializes the LCD
  CharLCD_Set_Cursor(0,0); // Sets cursor to row 0, column 0
  CharLCD_Write_String("STATUS:"); // Displays "STATUS" on LCD (address above)
  CharLCD_Set_Cursor(1,0); // Sets cursor to row 1, column 0
  CharLCD_Write_String("PASSWORD:"); // Displays "PASSWORD" on LCD (address above)
  CharLCD_Set_Cursor(1,14); // Sets cursor to row 1, column 3
  CharLCD_Write_String("#"); // Displays ">" on LCD (address above)
  lastButtonPressTime = HAL_GetTick(); // Gets current time in milliseconds
  HAL_TIM_Base_Start_IT(&htim16); // Starts Timer16
  HAL_UART_Receive_IT(&huart2, (uint8_t*)&uart2_byte, 1); // Starts UART2 to receive interrupts
  blinks = allowed_attempts; // Initiallizes yellow light blink amount.
  // Section 1 of 3 (End: Code Written by Jacob Hughes)
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
	  // Section 2 of 3 (Start: Code Written by Jacob Hughes)

	  // Checks if variable "buttonPressed" was changed by the register data interrupt in "HAL_GPIO_EXTI_Callback" function
	  if (buttonPressed){
		  buttonPressed = 0; // Reset "buttonPressed" for next interrupt
		  int potentiometer_number = potentiometer_decode(); // Set variable after button press to avoid a changing number

		  // Checks if the user is typing a "0" in case a mistake was entered.
		  if (potentiometer_number == 0){
			  set_system = true; // Changes bool checked later in the while loop to set up system again

		  // If any other number was entered, does following logic
		  }else{

			  // Depending on the variable "show_password"'s status shows astrics instead of numbers
			  // Checks if "show_password" is on and shows password being typed
			  if(show_password){
				  CharLCD_Set_Cursor(1,9+password_index); // Cursor to row 1 and column 9 or more depending on password_index
				  Decode_Print(potentiometer_number); // Display number entered in cursor spot
			  // If show_password isn't on this hides the password being typed
			  }else{
				  CharLCD_Set_Cursor(1,9+password_index); // Cursor to row 1 and column 9 or more depending on password_index
				  CharLCD_Write_String("*"); // Displays astric on LCD instead of number when number is entered in cursor spot
			  }

			  // Checks if numbers entered is under 5
			  if (password_index < 5){
				  temporary_password[password_index++] = potentiometer_number; // Adds chosen number to temporary_password
			  }

			  // Checks if numbers entered is over or equal to 5
			  if (password_index >= 5){

				  // Checks if the variable "reset_password_u" is on
		    	  if(reset_password_u){
		    		  for (int i = 0; i < 5; i++){current_password[i] = temporary_password[i];} // Stores new password
		    		  reset_password_u = false; //Turns of reset_password_u so this if/else statement won't run it again
		    		  HAL_GPIO_WritePin(white_LED_GPIO_Port, white_LED_Pin, 1); // Makes the white LED turn on and stay on
		    		  CharLCD_Set_Cursor(0,7); // Set cursor to row 0, column 7
		    		  CharLCD_Write_String("SET     "); // Displays "SET" on LCD to indicate that the password exsists

		    	  // If "reset_password_u" is off, does the following logic instead
		    	  }else{
		    		  correct = true; // Sets correct as true with the intention to potentially change it later

		    		  // Itereates through each number in the "temporary_password"'s and "current_password's array and
		    		  // if at any point the numbers don't match, correct is made false and it stops checking numbers.
		    		  for (int i = 0; i < 5; i++){
		    			  if (current_password[i] != temporary_password[i]){
		    				  correct = false;
		    				  break;
		    			  }
		    		  }

		    		  // Checks if the password is correct and the system is locked
		    		  if (correct & !locked){
		    			  Locked_Protocol(); // Unlocks the system

		    		  // Checks if the password is correct and the system is unlocked
		    		  }else if (correct & locked){
		    			  Unlocked_Protocol(); // Locks the system

		    		  // Checks if the password is incorrect
		    		  }else{

		    			  num_attempts++; // Add an incorrect attempt to tracker

		    			  // Compares the attempts made versus the attempts allowed
		    			  if (num_attempts >= allowed_attempts){
		    				  Lockdown_Protocol(); // If the attempts have been exceeded, enters lockdown mode
		    			  }else if (num_attempts == (allowed_attempts - 1)){
		    				  HAL_GPIO_WritePin(yellow_LED_GPIO_Port, yellow_LED_Pin, 1); // If 1 attempt left, yellow LED on
		    			  }else{
		    				  blinks = 0; // If anything else, set's blink to zero for later in while loop.
		    			  }

		    		  }
		    	  }
		    	  HAL_Delay(250); // Delays 250ms for incorrect passcode to not disappear immediately
		    	  set_system = true; // Changes bool for later while loop to set up the system again
		      }
		  }
	  }

	  // Checks the amount of blinks and compares it to the number of attempts left
  	  if (blinks < (allowed_attempts - num_attempts) * 2){
  		  LED_Blink(yellow_LED_GPIO_Port, yellow_LED_Pin, 200); // Blinks yellow LED each time for number of attempts left
  	  }

  	  // Checks if the system is supposed to be locked down via "lockdown" variable
	  if (lockdown){
		  LED_Blink(GPIOB, red_LED_Pin | buzzer_Pin, 250); // Blinks Red LED and buzzer until system is unlocked
      }

	  // Checks if the lockdown needs to be overriden via "override" variable
	  if (override){
		  override = false; // Makes the override variable false to stop repeats
		  Lockdown_Overriden(); // Runs the "Lockdown_Overriden" function to complete all associated processes
	  }

	  // Checks if a timer has called for the system to be updated via "update" variable
	  if (update){

		  // Checks if the Reed switch was opened while the system was locks
		  if (locked && (HAL_GPIO_ReadPin(reed_switch_GPIO_Port, reed_switch_Pin)) && !lockdown){
			  Lockdown_Protocol(); // Calls "Lockdown_Protocol to lock down system
		  }
		  CharLCD_Set_Cursor(1,15); // Set cursor to row 1, column 15
		  Decode_Print(potentiometer_decode()); // Displays current location of potentiometer for live view of number selected
		  // Turns board LED on if the button is being pressed
		  HAL_GPIO_WritePin(Board_LED_GPIO_Port, Board_LED_Pin, HAL_GPIO_ReadPin(Register_Data_GPIO_Port, Register_Data_Pin));
		  update = false; // Makes the "update" variable false in order to stop polling and properly use timer
	  }

	  // Checks if the system default needs to be set properly again via "set_system" variable
	  if (set_system){
		  set_system = false; // Makes the "set_system" variable false to not repeat content
		  password_index = 0; // Sets the password index to 0 for a fresh temporary password to be typed
		  CharLCD_Set_Cursor(1,9); // Sets cursor to row 1, column 9
		  CharLCD_Write_String("     "); // Displays all blanks on LCD to erase old typed characters (address above)
	  }

	  // Checks if either of the reset password variables are true
	  if (reset_password_u | reset_password_a){

		  // Checks if they were just recently changed and runs code once
		  if(changed){
			  changed = false; // Makes the "changed" variabe false to not repeat if statement
			  set_system = true; // Makes "set_system" true to clear temporary contents on next loop
			  Unlocked_Protocol(); // Calls "Unlocked_Protocol" function to unlock system and do all associated processes
			  CharLCD_Set_Cursor(0,7); // Set cursor to row 0, column 7
			  current_password[0] = 0; // Makes the first digit of current_password a 0 temporarily which is non-enterable
			  CharLCD_Write_String("UNSET   "); // Displays "UNSET" LCD indicating that there is currently no password
			  HAL_GPIO_WritePin(yellow_LED_GPIO_Port, yellow_LED_Pin, 0);
		  }
		  LED_Blink(white_LED_GPIO_Port, white_LED_Pin, 500); // Blinks white LED until new password is chosen

	  // Checks if the admin reset variable was made false
	  }else if(!reset_password_a){
		  // Ensures that it was made false recently
		  if(changed){
			  changed = false; // Makes the "changed" variabe false to not repeat if statement
    		  HAL_GPIO_WritePin(white_LED_GPIO_Port, white_LED_Pin, 1); // Makes the white LED turn on and stay on
    		  CharLCD_Set_Cursor(0,7); // Set cursor to row 0, column 7
    		  CharLCD_Write_String("SET     "); // Displays "SET" on LCD to indicate that the password exsists (address above)
    		  HAL_GPIO_WritePin(yellow_LED_GPIO_Port, yellow_LED_Pin, 0);
		  }
	  }

	  // Checks if show_password is on
	  if (show_password){

		  // Checks if it was just turned on
		  if (load_password){
			  load_password = false; // Makes the "load_password" variable false to prevent if statement from repeating
			  CharLCD_Set_Cursor(1,9); // Set cursor to row 1, column 9
			  // Displays what the user has typed so far in the appropriate numbers to LCD
			  for (int i = 0; i < password_index; i++){
				  Decode_Print(temporary_password[i]);
			  }
		  }

      // If show password is not on
	  }else{

		  // Checks if "show_password" was just turned off
		  if (load_password){
			  CharLCD_Set_Cursor(1,9); // Set cursor to row 1, column 9
			  // Displays what the user has typed so far in atricks to LCD
			  for (int i = 0; i < password_index; i++){
				  CharLCD_Write_String("*");
			  }
		  }
	  }
	  // Section 2 of 3 (End: Code Written by Jacob Hughes)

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

// Section 3 of 3 (Start: Code Written By Just Jacob Hughes)

// Function called by interrupt register a button press correctly
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin){

	unsigned long timeRightNow = HAL_GetTick(); // Get current time in milliseconds
	unsigned long timeSinceLastButton = timeRightNow - lastButtonPressTime; // Get how long since last time

	// Check if the button that was pressed is meant to register data
	if (GPIO_Pin == Register_Data_Pin){

		// Check if it has been more than 250ms since last button press
		if (timeSinceLastButton > 250){

			buttonPressed = 1; // Change button press variable to run in while loop
			lastButtonPressTime = timeRightNow; // Update time
		}

	// Check if the button that was pressed is meant to toggle password visibility
	}else if(GPIO_Pin == toggle_password_Pin){

		// Check if it has been more than 500ms since last button press (This button was finicky)
		if (timeSinceLastButton > 500){

			// Check if the password is currently being shown
			if (show_password){
				show_password = false; // Turns show password off by changing bool "show_password" so while loop runs process
				load_password = true; // Loads what has already been typed into LCD in form of "*"

			// If the password is not being shown
			}else{
				show_password = true; // Turns show password on by changing bool "show_password" so while loop runs process
				load_password = true; // Loads what has already been typed into LCD in the true appropriate numbers
			}
			lastButtonPressTime = timeRightNow; // Update time
		}
	}
}

// Decodes the potentiometer's values to numbers 1-10
uint8_t potentiometer_decode(){

	uint8_t key = 0; // Sets key variable to 0
	HAL_ADC_Start(&hadc1); // Starts the conversion
	HAL_ADC_PollForConversion(&hadc1, HAL_MAX_DELAY); // Wait for the conversion to stop
	uint16_t knobStepNumber = HAL_ADC_GetValue(&hadc1); // Assign the variable "knobStepNumber" to be the ADC value
	HAL_ADC_Stop(&hadc1); // Stops the conversion

	// Logic to assign numbers to potentiometer values.
	// (The first number and last number have smaller step sizes because they are easier to get to)
	// 1&9 are 16 long. 2-8 are 508 long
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

	return key; // Returns where the numbers that the potentiometer is on
}

// Makes the number displayable and displays it
void Decode_Print(uint8_t key)
{
	int8_t letter = key + 0x30; // By adding 30 in hex we can make any number allowed be converted to it's ASCII code
	CharLCD_Send_Data(letter); // The new ASCII code is then displayed to the LCD
}

// Runs everything that should happen when the system locks
void Locked_Protocol(){

	// Turns any LEDs that might not need to be on, off
	HAL_GPIO_WritePin(red_LED_GPIO_Port, red_LED_Pin, 0);
	HAL_GPIO_WritePin(yellow_LED_GPIO_Port, yellow_LED_Pin, 0);
	HAL_GPIO_WritePin(green_LED_GPIO_Port, green_LED_Pin, 0);
	HAL_GPIO_WritePin(buzzer_GPIO_Port, buzzer_Pin, 0);

	// Turns the lock indicator LED on
	HAL_GPIO_WritePin(blue_LED_GPIO_Port, blue_LED_Pin, 1);

	CharLCD_Set_Cursor(0,7); // Set cursor to row 0, column 7
	CharLCD_Write_String("LOCKED   "); // Displays "Locked" on LCD
	locked = true; // Changes bool to make sure that anything that should happen when system is locked actually happens
	num_attempts = 0; // Resets how many attempts have been made

	// Chirps the buzzer twice to indicate change of state to "LOCKED"
	HAL_GPIO_WritePin(buzzer_GPIO_Port, buzzer_Pin, 1);
	HAL_Delay(75);
	HAL_GPIO_WritePin(buzzer_GPIO_Port, buzzer_Pin, 0);
	HAL_Delay(25);
	HAL_GPIO_WritePin(buzzer_GPIO_Port, buzzer_Pin, 1);
	HAL_Delay(50);
	HAL_GPIO_WritePin(buzzer_GPIO_Port, buzzer_Pin, 0);
}

// Runs everything that should happen when the system locks
void Unlocked_Protocol(){

	// Turns any LEDs that might not need to be on, off
	HAL_GPIO_WritePin(red_LED_GPIO_Port, red_LED_Pin, 0);
	HAL_GPIO_WritePin(buzzer_GPIO_Port, buzzer_Pin, 0);
	HAL_GPIO_WritePin(yellow_LED_GPIO_Port, yellow_LED_Pin, 0);
	HAL_GPIO_WritePin(blue_LED_GPIO_Port, blue_LED_Pin, 0);

	// Turns the lock indicator LED on
	HAL_GPIO_WritePin(green_LED_GPIO_Port, green_LED_Pin, 1);
	CharLCD_Set_Cursor(0,7); // Set cursor to row 0, column 7
	CharLCD_Write_String("UNLOCKED "); // Displays "Unlocked" on LCD (address above)
	locked = false; // Changes bool to make sure that anything that should happen when system is unlocked actually happens
	num_attempts = 0; // Resets how many attempts have been made

	// Chirps the buzzer once to indicate change of state to "UNLOCKED"
	HAL_GPIO_WritePin(buzzer_GPIO_Port, buzzer_Pin, 1);
	HAL_Delay(250);
	HAL_GPIO_WritePin(buzzer_GPIO_Port, buzzer_Pin, 0);
}

// Function created to make toggling a port timed and non blocking
void LED_Blink(GPIO_TypeDef* GPIOx, uint16_t GPIO_Pin, uint32_t time){

	uint32_t timeRightNow = HAL_GetTick(); // get current time in milliseconds

	// Checks if it's okay to blink the system again using the time given in the function call as the standard
	if ((timeRightNow - lastLedBlink) > time){
		HAL_GPIO_TogglePin(GPIOx, GPIO_Pin); // Toggles the chosen LED
		lastLedBlink = timeRightNow; // Updates the times that the LED was last blinked to right now
		blinks++; // Increments the "blink" variable by one each time the toggle happens to measure blink amount
	}
}

// Runs everything that should happen when the system locks down
void Lockdown_Protocol(){

	HAL_NVIC_DisableIRQ(EXTI0_IRQn); // Disables external interrupt so nothing can be entered (I asked AI for this function)

	// Turns any LEDs that might not need to be on, off
	HAL_GPIO_WritePin(yellow_LED_GPIO_Port, yellow_LED_Pin, 0);
	HAL_GPIO_WritePin(green_LED_GPIO_Port, green_LED_Pin, 0);
	HAL_GPIO_WritePin(blue_LED_GPIO_Port, blue_LED_Pin, 0);

	CharLCD_Set_Cursor(0,7); // Set cursor to row 0, column 7
	CharLCD_Write_String("BREACH   "); // Displays "BREACH" on LCD (address above)
	lockdown = true; // Changes bool to make sure that anything that should happen when system is in lockdown actually happens

	// Sends emergency message to PuTTY
	strncpy((char*)to_putty, "System Locked Down\n\r", MAX_MESSAGE_SIZE);
	HAL_UART_Transmit(&huart2, to_putty, strlen((char*)to_putty), UART_DELAY);
	memset(to_putty,  0, sizeof(to_putty));
	memset((void*)from_putty, 0, sizeof(from_putty)); // Clears buffer and resets index for puTTY
	buffer_position = 0;

}

// Runs everything necessary to undo/override a lockdown
void Lockdown_Overriden(){

	lockdown = false; // Sets bool lockdown to false so anything that was running in while loop stops
	Unlocked_Protocol(); // Calls function to unlock system and reset everything properly
	set_system = true; // Changes bool to empty LCD password characters and "password_index" to enable new password entering

	__HAL_GPIO_EXTI_CLEAR_IT(Register_Data_Pin); // Clears previous button press that might accidentally trigger an interrupt
	HAL_NVIC_ClearPendingIRQ(EXTI0_IRQn); // Clears any pending interrupts so the system doesn't falsely register one
	HAL_NVIC_EnableIRQ(EXTI0_IRQn); // Enables external interrupt so numbers can be entered (I asked AI for this function)
}

// All the UART communication. As in all the commands that the "admin" can use to manipulate security system
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart){

	// Checks if a specific UART connection was triggered
	if (huart == &huart2){

		// Checks if the message is over or not
		if ((uart2_byte != '\r') && (uart2_byte != '\n') && (uart2_byte != '\0')){

			if (buffer_position < (sizeof(from_putty) - 1U)){
				from_putty[buffer_position] = uart2_byte;
				buffer_position++;
				from_putty[buffer_position] = '\0';
			}

		// Ignores extra \r or \n on an empty buffer
		}else if (buffer_position == 0){

		// Checks if the UART is waiting for a specific response
		}else if (awaiting_admin == true){

			// Checks if the puTTY sent the word exit
			if (strcmp((char*)from_putty, "EXIT") == 0){

				awaiting_admin = false; // changes bool to leave awaiting admin mode

			// Checks if we are awaiting admin for a new password
			}else if (reset_password_a){

				// Checks if the message entered is 5 chars long
				if (buffer_position == 5){

					bool all_digits = true; // Makes all digits true with potential to later change it

					// Checks each number in the message to see if it is anything besides 1-9. If, at any point,
					// there is something different, "all_digits" is made false and it stops checking message.
					for (int i = 0; i < 5; i++){
						if (from_putty[i] < '1' || from_putty[i] > '9'){
							all_digits = false;
							break;
						}
					}

					// If "all digits" is false it reminds the admin of the paramenters
					if (!all_digits){
						strncpy((char*)to_putty, "Invalid Password (parameters: 5 positive digits.)\n\r", MAX_MESSAGE_SIZE);

					// Checks if the digits as a password
					}else{

						// Saves the password that the admin entered
						for (int i = 0; i < 5; i++){
							current_password[i] = from_putty[i] - '0';
						}

						awaiting_admin = false; // Changes bool to be able to type other commands again
						reset_password_a = false; // Changes bool to stop white LED blinking in while loop
						changed = true; // Changes bool to show that a new password has been set

						// Copys a confirmation message to send to PuTTY
						strncpy((char*)to_putty, "Password Successfully Changed \n\r\n\r", MAX_MESSAGE_SIZE);
					}

				// If the message is not equal to 5, reminds admin of password parameters
				}else{
					strncpy((char*)to_putty, "Invalid Password (parameters: 5 positive digits.)\n\r", MAX_MESSAGE_SIZE);
				}

				HAL_UART_Transmit(&huart2, to_putty, strlen((char*)to_putty), UART_DELAY); // Transmits message to puTTY
				memset(to_putty, 0, sizeof(to_putty)); // Resets memory to prepare for another message to puTTY
				memset((void*)from_putty, 0, sizeof(from_putty)); // Resets memory to prepare for another message from puTTY
				buffer_position = 0; // Resets log of how much has been typed

			// Check if awaiting admin for a different amount of attempts
			}else if(change_attempts){

				// Check if the message entered is one digit
				if (buffer_position == 1){
					bool all_digits = true;

					// Check if message is between 1 and 9
					if (from_putty[0] < '1' || from_putty[0] > '9'){
						all_digits = false;
					}

					// Check if any digits were wrong
					if (!all_digits){

						// Prepare a message to puTTY reminding the admin of the attempt parameters
						strncpy((char*)to_putty, "Invalid Entry (Attempt Parameters: 1 positive digit.)\n\r", MAX_MESSAGE_SIZE);
					}else{
						allowed_attempts = from_putty[0] - '0'; // Changes allowed attempts to be number entered by admin
						blinks = allowed_attempts; // Updates yellow light blinking
						awaiting_admin = false; // turns off awaiting admin
						// Prepare a message to puTTY to confirm change
						strncpy((char*)to_putty, "Allowed Attempts Successfully Changed \n\r\n\r", MAX_MESSAGE_SIZE);
					}
				}
				else{
					// Prepare a message to puTTY reminding the admin of the attempt parameters
					strncpy((char*)to_putty, "Invalid Entry (Attempt Parameters: 1 positive digit.)\n\r", MAX_MESSAGE_SIZE);
				}

				HAL_UART_Transmit(&huart2, to_putty, strlen((char*)to_putty), UART_DELAY); // Transmits message to puTTY
				memset(to_putty, 0, sizeof(to_putty)); // Resets memory to prepare for another message to puTTY
				memset((void*)from_putty, 0, sizeof(from_putty)); // Resets memory to prepare for another message from puTTY
				buffer_position = 0; // Resets log of how much has been typed
			}

		// If not awaiting admin, all other commands are avaiable
		}else{

			// If user types "OVERRIDE", override lockdown and prepare confirmation message
			if (strcmp((char*)from_putty, "OVERRIDE") == 0){
				override = true;
				strncpy((char*)to_putty, "Lockdown Protocol Overridden \n\r\n\r", MAX_MESSAGE_SIZE);

			// If user times "HIDE_PW", hide the password and prepare confirmation message
			}else if(strcmp((char*)from_putty, "HIDE_PW") == 0){
				show_password = false;
				load_password = true;
				strncpy((char*)to_putty, "Password Hidden \n\r\n\r", MAX_MESSAGE_SIZE);

			// If user types "SHOW_PW", show password and prepare confirmation message
			}else if(strcmp((char*)from_putty, "SHOW_PW") == 0){
				show_password = true;
				load_password = true;
				strncpy((char*)to_putty, "Password Shown \n\r\n\r", MAX_MESSAGE_SIZE);

			// If user types "RST_PWU", allow the user to reset the password and prepare confirmation message
			}else if(strcmp((char*)from_putty, "RST_PWU") == 0){
				changed = true;
				reset_password_u = true;
				strncpy((char*)to_putty, "Reset Password. Awaiting User Password \n\r\n\r", MAX_MESSAGE_SIZE);

			// If user types "RST_PWA", allow admin to change the password and prepare confirmation message
			}else if(strcmp((char*)from_putty, "RST_PWA") == 0){
				awaiting_admin = true;
				changed = true;
				reset_password_a = true;
				strncpy((char*)to_putty, "Reset Password. Awaiting Admin Password: ", MAX_MESSAGE_SIZE);

			// If user types "ATTEMPTS" change the amount of attempts allowed and prepare confirmation message
			}else if(strcmp((char*)from_putty, "ATTEMPTS") == 0){
				awaiting_admin = true;
				change_attempts = true;
				HAL_GPIO_WritePin(yellow_LED_GPIO_Port, yellow_LED_Pin, 0);
				strncpy((char*)to_putty, "Change Attempts Allowed. Awaiting Number: ", MAX_MESSAGE_SIZE);

			// If user types "HELP", list all things admin can do in the puTTY.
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

			// If user types "GET_PASSWORD", iterate through the passcode and prepare confirmation message
			}else if(strcmp((char*)from_putty, "GET_PASSWORD") == 0){
				strncpy((char*)to_putty, "Current Password Is: ", MAX_MESSAGE_SIZE);
				for (int i = 0; i < 5; i++){
				    to_putty[21 + i] = current_password[i] + '0';
				}
				to_putty[26] = '\r';
				to_putty[27] = '\n';
				to_putty[28] = '\0';

			// If user types anything else, tell them that the task is not recognized
			}else{
				strncpy((char*)to_putty, "Task Unrecognized \n\r\n\r", MAX_MESSAGE_SIZE);
			}

			HAL_UART_Transmit(&huart2, to_putty, strlen((char*)to_putty), UART_DELAY); // Transmits message to puTTY
			memset(to_putty, 0, sizeof(to_putty)); // Resets memory to prepare for another message to puTTY
			memset((void*)from_putty, 0, sizeof(from_putty)); // Resets memory to prepare for another message from puTTY
			buffer_position = 0; // Resets log of how much has been typed
		}
		HAL_UART_Receive_IT(&huart2, (uint8_t*)&uart2_byte, 1); // Prepares to receive another message
	}
}

// Runs every time the timer triggers a call
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim){

	// Check which timer triggered this callback
	// If the triggered timer was Timer 16
	if (htim == &htim16){
		update = true; // Changes update to true so that it runs in the while loop and refreshes the system periodically
	}
}
// Section 3 of 3 (End: Code Written by Jacob Hughes)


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
