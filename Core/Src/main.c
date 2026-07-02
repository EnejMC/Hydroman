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
#include "DCDC.h"
#include "bq25756e.h"
#include "timing_utils.h"
#include <stdio.h>
#include "mlx90614.h"
#include "nrf24_conncheck.h"
//#include "apb2.h"	//za apb2 series tlačni senzor, ko bo delal
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define MIN_PURGE_PERIOD 20000 //10000
#define PURGE_LENGTH 150

#define SERIES_RESISTOR 10000.0f
#define NOMINAL_RESISTANCE 10000.0f
#define NOMINAL_TEMP 25.0f
#define B_COEFFICIENT 3380.0f	//CHECK AGAIN

/* LPF smoothing factor N: output += (input - output) / N
 * Larger N = more smoothing / lower cutoff. */
#define LPF_N_PRESS  	16
#define LPF_N_TEMPM   	16
#define LPF_N_TEMPH2	16
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
ADC_HandleTypeDef hadc1;

I2C_HandleTypeDef hi2c1;
I2C_HandleTypeDef hi2c2;

IWDG_HandleTypeDef hiwdg;

SPI_HandleTypeDef hspi1;

TIM_HandleTypeDef htim3;
TIM_HandleTypeDef htim15;

UART_HandleTypeDef huart3;

/* USER CODE BEGIN PV */
static MLX90614_t mlx;
//static char uart_buf[64];
static uint8_t purging = 0;
uint16_t low_iset_set = 1500;
uint16_t max_iset_set = 6500;

/* Runtime-adjustable via nRF24 control; #defines above are the power-on
 * defaults. Changed live by apply_control() from PC commands. */
uint16_t purge_period_ms = MIN_PURGE_PERIOD;
uint16_t purge_time_ms   = PURGE_LENGTH;

stopwatch_handle_t stopwatch1;
stopwatch_handle_t stopwatch_fan;

//int16_t FAN_PWM = 50;	//should be in % pwm for fan

float pressH2 = 0;
float tempM = 0;

static uint16_t g_reset_cause = 0;   /* captured once at boot */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_ADC1_Init(void);
static void MX_USART3_UART_Init(void);
static void MX_I2C2_Init(void);
static void MX_I2C1_Init(void);
static void MX_SPI1_Init(void);
static void MX_TIM3_Init(void);
static void MX_TIM15_Init(void);
static void MX_IWDG_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
/* Read one ADC channel (single-conversion, software trigger).
 * Reconfigures Rank-1 each call — works with ScanConvMode=DISABLE. */
static uint16_t adc_read_ch(uint32_t channel)
{
    ADC_ChannelConfTypeDef cfg = {
        .Channel      = channel,
        .Rank         = ADC_REGULAR_RANK_1,
        .SamplingTime = ADC_SAMPLETIME_247CYCLES_5, //increase to 614 cycles
        .SingleDiff   = ADC_SINGLE_ENDED,
        .OffsetNumber = ADC_OFFSET_NONE,
        .Offset       = 0,
    };
    HAL_ADC_ConfigChannel(&hadc1, &cfg);
    HAL_ADC_Start(&hadc1);
    HAL_ADC_PollForConversion(&hadc1, 10);
    uint16_t v = (uint16_t)HAL_ADC_GetValue(&hadc1);
    HAL_ADC_Stop(&hadc1);
    return v;
}

float convert_ntc_temp(uint16_t adc_value) {
    // Prevent division by zero
    if (adc_value == 0)    adc_value = 1;
    if (adc_value >= 4095) adc_value = 4094;

    // Calculate thermistor resistance
    float resistance = SERIES_RESISTOR * (float)adc_value / (4095.0f - (float)adc_value);

//    tempM = adc_read_ch(ADC_CHANNEL_4) * 3300U / 4095U; //v mV

    // Steinhart-Hart / Beta equation
    float steinhart;
    steinhart = resistance / NOMINAL_RESISTANCE;     // (R/Ro)
    steinhart = log(steinhart);                      // ln(R/Ro)
    steinhart /= B_COEFFICIENT;                      // ln(R/Ro) / B
    steinhart += 1.0f / (NOMINAL_TEMP + 273.15f); // + (1/To)
    steinhart = 1.0f / steinhart;                    // Invert

    // Convert Kelvin to Celsius
    float temperature_c = steinhart - 273.15f;

    return temperature_c;
}

static float lpf(float input, float *state, uint8_t n)
{
    *state += (input - *state) / n;
    return *state;
}

/* Reset-cause bitmask reported in telemetry (reset_cause field). */
#define RSTF_IWDG   (1u << 0)   /* independent watchdog — the hang catcher */
#define RSTF_WWDG   (1u << 1)   /* window watchdog                        */
#define RSTF_SOFT   (1u << 2)   /* software reset (NVIC_SystemReset)      */
#define RSTF_PIN    (1u << 3)   /* external NRST pin                      */
#define RSTF_POR    (1u << 4)   /* power-on / brown-out                   */
#define RSTF_LPWR   (1u << 5)   /* illegal low-power / option-byte load   */

/* Read the RCC reset-cause flags once at boot, then clear them so the value
 * reflects only the most recent reset. Must be called before anything else
 * clears the flags. */
static uint16_t read_reset_cause(void)
{
    uint16_t cause = 0;
    if (__HAL_RCC_GET_FLAG(RCC_FLAG_IWDGRST)) cause |= RSTF_IWDG;
    if (__HAL_RCC_GET_FLAG(RCC_FLAG_WWDGRST)) cause |= RSTF_WWDG;
    if (__HAL_RCC_GET_FLAG(RCC_FLAG_SFTRST))  cause |= RSTF_SOFT;
    if (__HAL_RCC_GET_FLAG(RCC_FLAG_PINRST))  cause |= RSTF_PIN;
    if (__HAL_RCC_GET_FLAG(RCC_FLAG_BORRST))  cause |= RSTF_POR;
    if (__HAL_RCC_GET_FLAG(RCC_FLAG_LPWRRST) ||
        __HAL_RCC_GET_FLAG(RCC_FLAG_OBLRST))  cause |= RSTF_LPWR;
    __HAL_RCC_CLEAR_RESET_FLAGS();
    return cause;
}

/* Apply a control command received over nRF24. Only masked fields are touched,
 * and every value is clamped here so a bad/garbled packet can never drive the
 * hardware out of its safe range. */
static void apply_control(const ControlPacket_t *c)
{
    if (c->mask & CTRL_MASK_ISET) {
        uint16_t v = c->max_iset_mA;
        if (v > 10000) v = 10000;                /* 0..10000 mA */
        max_iset_set = v;
    }
    if (c->mask & CTRL_MASK_PPERIOD) {
        uint16_t v = c->purge_period_ms;
        if (v < 1000)  v = 1000;                 /* 1000..40000 ms */
        if (v > 40000) v = 40000;
        purge_period_ms = v;
    }
    if (c->mask & CTRL_MASK_PTIME) {
        uint16_t v = c->purge_time_ms;
        if (v < 50)  v = 50;                      /* 50..500 ms, always < period */
        if (v > 500) v = 500;
        purge_time_ms = v;
    }
}


uint8_t fan_speed(uint8_t temp_celica, uint8_t min_pwm, uint8_t max_pwm, uint8_t target_temp){
	static uint8_t slope = 1;
	static uint8_t fan_pwm = 0;
	static uint32_t ramp_interval = 40;	//20
	static uint8_t min_hys = 40;
	static uint8_t max_hys = 0;
	min_hys = target_temp;
	max_hys = target_temp;


	if((temp_celica > max_hys) && (fan_pwm != max_pwm) && TIMUT_stopwatch_has_X_ms_passed(&stopwatch_fan, ramp_interval)){
		//ramp-up fan
		fan_pwm += slope;
		TIMUT_stopwatch_set_time_mark(&stopwatch_fan);

	} else if ((temp_celica < min_hys) && (fan_pwm != min_pwm) && TIMUT_stopwatch_has_X_ms_passed(&stopwatch_fan, ramp_interval)){
		//ramp_down fan
		fan_pwm -= slope;
		TIMUT_stopwatch_set_time_mark(&stopwatch_fan);
	}

	  uint16_t ccr2_fan = (uint16_t)(2000L * fan_pwm / 100);
	  __HAL_TIM_SET_COMPARE(&htim15, TIM_CHANNEL_2, ccr2_fan);

	return fan_pwm;
}

uint8_t IR_read() {
	float temp;
	static float temph2_state  = 0.0f;
	switch (MLX90614_ReadTobj1(&mlx, &temp))
	{
	  case MLX90614_OK:
		temp = lpf(temp, &temph2_state, LPF_N_TEMPH2);
		return (uint8_t)temp;
	  default:
		return 0xFF;  /* error sentinel — matches Pico ERR check */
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
  MX_ADC1_Init();
  MX_USART3_UART_Init();
  MX_I2C2_Init();
  MX_I2C1_Init();
  MX_SPI1_Init();
  MX_TIM3_Init();
  MX_TIM15_Init();
  MX_IWDG_Init();
  /* USER CODE BEGIN 2 */
  g_reset_cause = read_reset_cause();   /* capture before anything clears flags */
  printf("Kontroler laufa");
  nrf_telem_init();          /* tries 3x; continues even if radio absent */
  MLX90614_Init(&mlx, &hi2c2, MLX90614_DEFAULT_ADDR);
  HAL_Delay(500);

  HAL_TIM_PWM_Start(&htim15, TIM_CHANNEL_2);
  HAL_ADCEx_Calibration_Start(&hadc1, ADC_SINGLE_ENDED);
  HAL_IWDG_Refresh(&hiwdg);   /* long setup below; keep watchdog fed */

  //@100% 210mA
  //@95%  100mA
  //@90%  90mA
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  DCDC_init(&hi2c1);

  //PURGE ob začetku
  HAL_GPIO_WritePin(purge_valve_GPIO_Port, purge_valve_Pin, GPIO_PIN_SET);
  HAL_Delay(200);
  HAL_GPIO_WritePin(purge_valve_GPIO_Port, purge_valve_Pin, GPIO_PIN_RESET);
  TIMUT_stopwatch_set_time_mark(&stopwatch1);
  HAL_IWDG_Refresh(&hiwdg);   /* DCDC_init above can be slow on first run */

  TelemetryPacket_t tpkt = {0};

  while (1)
  {

	  uint8_t temp = IR_read();

		 DCDC_init(&hi2c1);
		 DCDC_routine(&tpkt.vac_mV, &tpkt.iac_mA, &tpkt.vbat_mV, &tpkt.ibat_mA, &tpkt.iset_mA, low_iset_set, max_iset_set);
	  // PWM FAN
//		  f_pwm = TIM_CLK / (PSC+1) / (ARR+1)
//		  CCR2  = (ARR+1) × duty% / 100
		  // 50% duty:
	  	  //uint16_t ccr2_fan = (uint16_t)(2000L * FAN_PWM / 100);
		  //__HAL_TIM_SET_COMPARE(&htim15, TIM_CHANNEL_2, ccr2_fan);


//		 DCDC_init(&hi2c2);
//		 DCDC_routine();

		//PURGE
		//Purganje na osnovi pretečenega časa

		if(TIMUT_stopwatch_has_X_ms_passed(&stopwatch1, purge_period_ms)){
			HAL_GPIO_WritePin(purge_valve_GPIO_Port, purge_valve_Pin, GPIO_PIN_SET);
			TIMUT_stopwatch_set_time_mark(&stopwatch1);
			purging = 1;
		}
		if(purging && TIMUT_stopwatch_has_X_ms_passed(&stopwatch1, purge_time_ms)){
			HAL_GPIO_WritePin(purge_valve_GPIO_Port, purge_valve_Pin, GPIO_PIN_RESET);
			TIMUT_stopwatch_set_time_mark(&stopwatch1);
			purging = 0;
		}

	    /* --- read sensor values -------------------------------------------- */
	    //TelemetryPacket_t tpkt = {0};
	    //DCDC_get_measurements(&tpkt.vac_mV, &tpkt.iac_mA, &tpkt.vbat_mV, &tpkt.ibat_mA);
	    /* ADC channels: PA2=IN3 (H2 pressure), PA3=IN4 (motor temp)
	    pressH2 -> od 0,5V do 2V pri 0,5bar ?? -> adc-500 *
	    moralo bi bit 1v na 0,5bar (range 4V, 2bar(30psi))
	    iz dtsh: output(V) = 0,8*5V/(range(2000mbar)) * (pressure (-Pmin)) + 0,1*5V
	    (adc-500mV) / (4000/2000) -> (adc-500)/2

	    rangi 1, 5, 15, 30, 60 psi, tudi +-
	    tudi 1,6bar ~23psi

	    tempM -> ntc 10k
	    */
	    static float press_state = 0.0f;
	    static float tempM_state  = 0.0f;

	    pressH2 = lpf(((float)adc_read_ch(ADC_CHANNEL_3) * 2900.0f / 4095.0f - 500.0f) / 4.0f,
	                  &press_state, LPF_N_PRESS);
	    tempM   = lpf(convert_ntc_temp(adc_read_ch(ADC_CHANNEL_4)),
	                  &tempM_state, LPF_N_TEMPM);
	    tpkt.Tmotor_cdeg = (uint8_t)(tempM + 0.5f);
	    tpkt.pressH_mbar = pressH2;
	    //tpkt.Tmotor_cdeg = tempM;
	    tpkt.fan1_pwm    = fan_speed(temp, 20, 100, 55);
	    tpkt.temp_cdeg = temp;
	    tpkt.reset_cause = g_reset_cause;
	    /* echo applied setpoints so the PC can confirm control changes */
	    tpkt.max_iset_mA     = max_iset_set;
	    tpkt.purge_period_ms = purge_period_ms;
	    tpkt.purge_time_ms   = purge_time_ms;
	    tpkt.arc_cnt          = nrf_get_arc_cnt();   /* lags by one packet */

	    /*
	    if(temp >= 55){
	    			DCDC_idle();
	    		} else if (temp <= 50){
	    			DCDC_race();
	    		}
		*/
//	    HAL_UART_Transmit(&huart3, (uint8_t *)uart_buf, (uint16_t)len, 100);

	    /* --- transmit telemetry + receive control via nRF24 (1 Hz) -------- */
	    ControlPacket_t ctrl;
	    if (nrf_telem_poll(&tpkt, &ctrl)) {
	        apply_control(&ctrl);
	    }

	    /* Kick the watchdog: if the loop hangs (e.g. stuck I2C) for longer
	     * than the IWDG timeout (~4 s) the MCU resets instead of freezing. */
	    HAL_IWDG_Refresh(&hiwdg);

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
  HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI|RCC_OSCILLATORTYPE_LSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.LSIState = RCC_LSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_NONE;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK)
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
  hadc1.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV2;
  hadc1.Init.Resolution = ADC_RESOLUTION_12B;
  hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  hadc1.Init.GainCompensation = 0;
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
  sConfig.Channel = ADC_CHANNEL_TEMPSENSOR_ADC1;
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
  hi2c1.Init.Timing = 0x00503D58;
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
  * @brief I2C2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_I2C2_Init(void)
{

  /* USER CODE BEGIN I2C2_Init 0 */

  /* USER CODE END I2C2_Init 0 */

  /* USER CODE BEGIN I2C2_Init 1 */

  /* USER CODE END I2C2_Init 1 */
  hi2c2.Instance = I2C2;
  hi2c2.Init.Timing = 0x00503D58;
  hi2c2.Init.OwnAddress1 = 0;
  hi2c2.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c2.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c2.Init.OwnAddress2 = 0;
  hi2c2.Init.OwnAddress2Masks = I2C_OA2_NOMASK;
  hi2c2.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c2.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&hi2c2) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Analogue filter
  */
  if (HAL_I2CEx_ConfigAnalogFilter(&hi2c2, I2C_ANALOGFILTER_ENABLE) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Digital filter
  */
  if (HAL_I2CEx_ConfigDigitalFilter(&hi2c2, 0) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN I2C2_Init 2 */

  /* USER CODE END I2C2_Init 2 */

}

/**
  * @brief IWDG Initialization Function
  * @param None
  * @retval None
  */
static void MX_IWDG_Init(void)
{

  /* USER CODE BEGIN IWDG_Init 0 */

  /* USER CODE END IWDG_Init 0 */

  /* USER CODE BEGIN IWDG_Init 1 */

  /* USER CODE END IWDG_Init 1 */
  hiwdg.Instance = IWDG;
  hiwdg.Init.Prescaler = IWDG_PRESCALER_256;
  hiwdg.Init.Window = 4095;
  hiwdg.Init.Reload = 500;
  if (HAL_IWDG_Init(&hiwdg) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN IWDG_Init 2 */

  /* USER CODE END IWDG_Init 2 */

}

/**
  * @brief SPI1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_SPI1_Init(void)
{

  /* USER CODE BEGIN SPI1_Init 0 */

  /* USER CODE END SPI1_Init 0 */

  /* USER CODE BEGIN SPI1_Init 1 */

  /* USER CODE END SPI1_Init 1 */
  /* SPI1 parameter configuration*/
  hspi1.Instance = SPI1;
  hspi1.Init.Mode = SPI_MODE_MASTER;
  hspi1.Init.Direction = SPI_DIRECTION_2LINES;
  hspi1.Init.DataSize = SPI_DATASIZE_8BIT;
  hspi1.Init.CLKPolarity = SPI_POLARITY_LOW;
  hspi1.Init.CLKPhase = SPI_PHASE_1EDGE;
  hspi1.Init.NSS = SPI_NSS_SOFT;
  hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_8;
  hspi1.Init.FirstBit = SPI_FIRSTBIT_MSB;
  hspi1.Init.TIMode = SPI_TIMODE_DISABLE;
  hspi1.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
  hspi1.Init.CRCPolynomial = 7;
  hspi1.Init.CRCLength = SPI_CRC_LENGTH_DATASIZE;
  hspi1.Init.NSSPMode = SPI_NSS_PULSE_ENABLE;
  if (HAL_SPI_Init(&hspi1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN SPI1_Init 2 */

  /* USER CODE END SPI1_Init 2 */

}

/**
  * @brief TIM3 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM3_Init(void)
{

  /* USER CODE BEGIN TIM3_Init 0 */

  /* USER CODE END TIM3_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  /* USER CODE BEGIN TIM3_Init 1 */

  /* USER CODE END TIM3_Init 1 */
  htim3.Instance = TIM3;
  htim3.Init.Prescaler = 0;
  htim3.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim3.Init.Period = 65535;
  htim3.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim3.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim3) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim3, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim3, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM3_Init 2 */

  /* USER CODE END TIM3_Init 2 */

}

/**
  * @brief TIM15 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM15_Init(void)
{

  /* USER CODE BEGIN TIM15_Init 0 */

  /* USER CODE END TIM15_Init 0 */

  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_OC_InitTypeDef sConfigOC = {0};
  TIM_BreakDeadTimeConfigTypeDef sBreakDeadTimeConfig = {0};

  /* USER CODE BEGIN TIM15_Init 1 */

  /* USER CODE END TIM15_Init 1 */
  htim15.Instance = TIM15;
  htim15.Init.Prescaler = 15;
  htim15.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim15.Init.Period = 1999;
  htim15.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim15.Init.RepetitionCounter = 0;
  htim15.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_PWM_Init(&htim15) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim15, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigOC.OCMode = TIM_OCMODE_PWM1;
  sConfigOC.Pulse = 0;
  sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
  sConfigOC.OCNPolarity = TIM_OCNPOLARITY_HIGH;
  sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
  sConfigOC.OCIdleState = TIM_OCIDLESTATE_RESET;
  sConfigOC.OCNIdleState = TIM_OCNIDLESTATE_RESET;
  if (HAL_TIM_PWM_ConfigChannel(&htim15, &sConfigOC, TIM_CHANNEL_2) != HAL_OK)
  {
    Error_Handler();
  }
  sBreakDeadTimeConfig.OffStateRunMode = TIM_OSSR_DISABLE;
  sBreakDeadTimeConfig.OffStateIDLEMode = TIM_OSSI_DISABLE;
  sBreakDeadTimeConfig.LockLevel = TIM_LOCKLEVEL_OFF;
  sBreakDeadTimeConfig.DeadTime = 0;
  sBreakDeadTimeConfig.BreakState = TIM_BREAK_DISABLE;
  sBreakDeadTimeConfig.BreakPolarity = TIM_BREAKPOLARITY_HIGH;
  sBreakDeadTimeConfig.BreakFilter = 0;
  sBreakDeadTimeConfig.AutomaticOutput = TIM_AUTOMATICOUTPUT_DISABLE;
  if (HAL_TIMEx_ConfigBreakDeadTime(&htim15, &sBreakDeadTimeConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM15_Init 2 */

  /* USER CODE END TIM15_Init 2 */
  HAL_TIM_MspPostInit(&htim15);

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
  __HAL_RCC_GPIOF_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOA, extra_out_Pin|purge_valve_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOB, SPI_CSN_Pin|SPI_CE_Pin|FAN_1_Pin|DCDC__CE_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pins : extra_out_Pin purge_valve_Pin */
  GPIO_InitStruct.Pin = extra_out_Pin|purge_valve_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pins : SPI_CSN_Pin SPI_CE_Pin FAN_1_Pin DCDC__CE_Pin */
  GPIO_InitStruct.Pin = SPI_CSN_Pin|SPI_CE_Pin|FAN_1_Pin|DCDC__CE_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /*Configure GPIO pins : SPI_IRQ_Pin RC_signal_Pin */
  GPIO_InitStruct.Pin = SPI_IRQ_Pin|RC_signal_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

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
