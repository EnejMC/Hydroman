/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   This file contains the common defines of the application.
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

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32g4xx_hal.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */

/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
/* USER CODE BEGIN EC */

/* USER CODE END EC */

/* Exported macro ------------------------------------------------------------*/
/* USER CODE BEGIN EM */

/* USER CODE END EM */

void HAL_TIM_MspPostInit(TIM_HandleTypeDef *htim);

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

/* USER CODE BEGIN EFP */

/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define pressH_Pin GPIO_PIN_2
#define pressH_GPIO_Port GPIOA
#define tempMotor_Pin GPIO_PIN_3
#define tempMotor_GPIO_Port GPIOA
#define extra_out_Pin GPIO_PIN_4
#define extra_out_GPIO_Port GPIOA
#define SPI_CSN_Pin GPIO_PIN_0
#define SPI_CSN_GPIO_Port GPIOB
#define SPI_CE_Pin GPIO_PIN_1
#define SPI_CE_GPIO_Port GPIOB
#define SPI_IRQ_Pin GPIO_PIN_2
#define SPI_IRQ_GPIO_Port GPIOB
#define FAN_1_Pin GPIO_PIN_13
#define FAN_1_GPIO_Port GPIOB
#define FAN_2_Pin GPIO_PIN_15
#define FAN_2_GPIO_Port GPIOB
#define purge_valve_Pin GPIO_PIN_10
#define purge_valve_GPIO_Port GPIOA
#define RC_signal_Pin GPIO_PIN_3
#define RC_signal_GPIO_Port GPIOB
#define DCDC__CE_Pin GPIO_PIN_6
#define DCDC__CE_GPIO_Port GPIOB

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
