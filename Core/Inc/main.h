/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   This file contains the common defines of the application.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2025 STMicroelectronics.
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
#include "stm32h7xx_hal.h"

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
#include <stdarg.h>
void dbg_printf(const char *fmt, ...);
/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define ATTEN_DATA_Pin GPIO_PIN_0
#define ATTEN_DATA_GPIO_Port GPIOB
#define ATTEN_CLK_Pin GPIO_PIN_2
#define ATTEN_CLK_GPIO_Port GPIOB
#define ATTEN_LE1_Pin GPIO_PIN_7
#define ATTEN_LE1_GPIO_Port GPIOE
#define ATTEN_LE2_Pin GPIO_PIN_8
#define ATTEN_LE2_GPIO_Port GPIOE
#define PLL_MOD_Pin GPIO_PIN_13
#define PLL_MOD_GPIO_Port GPIOE
#define PA_EN_Pin GPIO_PIN_10
#define PA_EN_GPIO_Port GPIOD
#define PLL_EN_Pin GPIO_PIN_11
#define PLL_EN_GPIO_Port GPIOD
#define PLL_CS_Pin GPIO_PIN_12
#define PLL_CS_GPIO_Port GPIOD
#define PMW3901_RST_Pin GPIO_PIN_15
#define PMW3901_RST_GPIO_Port GPIOA
#define PMW3901_MOTION_Pin GPIO_PIN_0
#define PMW3901_MOTION_GPIO_Port GPIOD
#define VL53_GPIO1_Pin GPIO_PIN_5
#define VL53_GPIO1_GPIO_Port GPIOB


#define AT7456_RESET_Pin GPIO_PIN_8
#define AT7456_RESET_GPIO_Port GPIOB
#define AT7456_CS_Pin GPIO_PIN_9
#define AT7456_CS_GPIO_Port GPIOB

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
