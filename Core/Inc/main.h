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
#include "stm32f4xx_hal.h"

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

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

/* USER CODE BEGIN EFP */

/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define TFT_RST_Pin GPIO_PIN_2
#define TFT_RST_GPIO_Port GPIOE
#define BTN_UP_Pin GPIO_PIN_3
#define BTN_UP_GPIO_Port GPIOE
#define BTN_DOWN_Pin GPIO_PIN_4
#define BTN_DOWN_GPIO_Port GPIOE
#define BTN_OK_Pin GPIO_PIN_5
#define BTN_OK_GPIO_Port GPIOE
#define BTN_BACK_Pin GPIO_PIN_6
#define BTN_BACK_GPIO_Port GPIOE
#define ADC_SENSOR_10_Pin GPIO_PIN_0
#define ADC_SENSOR_10_GPIO_Port GPIOC
#define ADC_SENSOR_11_Pin GPIO_PIN_1
#define ADC_SENSOR_11_GPIO_Port GPIOC
#define ADC_SENSOR_12_Pin GPIO_PIN_2
#define ADC_SENSOR_12_GPIO_Port GPIOC
#define ADC_PWR_3V3_Pin GPIO_PIN_3
#define ADC_PWR_3V3_GPIO_Port GPIOC
#define ADC_PWR_24V_Pin GPIO_PIN_3
#define ADC_PWR_24V_GPIO_Port GPIOA
#define ADC_PWR_5V_Pin GPIO_PIN_4
#define ADC_PWR_5V_GPIO_Port GPIOA
#define SPI1_SCK_Pin GPIO_PIN_5
#define SPI1_SCK_GPIO_Port GPIOA
#define SPI1_MISO_Pin GPIO_PIN_6
#define SPI1_MISO_GPIO_Port GPIOA
#define SPI1_MOSI_Pin GPIO_PIN_7
#define SPI1_MOSI_GPIO_Port GPIOA
#define FLASH_CS_Pin GPIO_PIN_7
#define FLASH_CS_GPIO_Port GPIOE
#define TMC_PDN_UART_Pin GPIO_PIN_10
#define TMC_PDN_UART_GPIO_Port GPIOB
#define SPI2_SCK_Pin GPIO_PIN_13
#define SPI2_SCK_GPIO_Port GPIOB
#define SPI2_MISO_Pin GPIO_PIN_14
#define SPI2_MISO_GPIO_Port GPIOB
#define SPI2_MOSI_Pin GPIO_PIN_15
#define SPI2_MOSI_GPIO_Port GPIOB
#define TFT_BL_Pin GPIO_PIN_6
#define TFT_BL_GPIO_Port GPIOC
#define USB_VBUS_SENSE_Pin GPIO_PIN_9
#define USB_VBUS_SENSE_GPIO_Port GPIOA
#define USB_DM_Pin GPIO_PIN_11
#define USB_DM_GPIO_Port GPIOA
#define USB_DP_Pin GPIO_PIN_12
#define USB_DP_GPIO_Port GPIOA
#define RTD_CS_SUCTION_Pin GPIO_PIN_0
#define RTD_CS_SUCTION_GPIO_Port GPIOD
#define RTD_CS_LIQUID_Pin GPIO_PIN_1
#define RTD_CS_LIQUID_GPIO_Port GPIOD
#define RTD_CS_DISCHARGE_Pin GPIO_PIN_2
#define RTD_CS_DISCHARGE_GPIO_Port GPIOD
#define RS485_DE_Pin GPIO_PIN_3
#define RS485_DE_GPIO_Port GPIOD
#define USB_VBUS_EN_Pin GPIO_PIN_4
#define USB_VBUS_EN_GPIO_Port GPIOD
#define RS485_TX_Pin GPIO_PIN_5
#define RS485_TX_GPIO_Port GPIOD
#define RS485_RX_Pin GPIO_PIN_6
#define RS485_RX_GPIO_Port GPIOD
#define TMC_STEP_Pin GPIO_PIN_4
#define TMC_STEP_GPIO_Port GPIOB
#define TMC_DIR_Pin GPIO_PIN_5
#define TMC_DIR_GPIO_Port GPIOB
#define TMC_EN_Pin GPIO_PIN_6
#define TMC_EN_GPIO_Port GPIOB
#define TMC_DIAG_Pin GPIO_PIN_7
#define TMC_DIAG_GPIO_Port GPIOB
#define TMC_DIAG_EXTI_IRQn EXTI9_5_IRQn
#define RTC_SCL_Pin GPIO_PIN_8
#define RTC_SCL_GPIO_Port GPIOB
#define RTC_SDA_Pin GPIO_PIN_9
#define RTC_SDA_GPIO_Port GPIOB
#define TFT_CS_Pin GPIO_PIN_0
#define TFT_CS_GPIO_Port GPIOE
#define TFT_DC_Pin GPIO_PIN_1
#define TFT_DC_GPIO_Port GPIOE
#define DI_COMPRESSOR_Pin GPIO_PIN_7
#define DI_COMPRESSOR_GPIO_Port GPIOD
#define DI_REMOTE_ENABLE_Pin GPIO_PIN_8
#define DI_REMOTE_ENABLE_GPIO_Port GPIOD
#define DI_EXTERNAL_FAULT_Pin GPIO_PIN_9
#define DI_EXTERNAL_FAULT_GPIO_Port GPIOD
#define DI_HP_LP_INTERLOCK_Pin GPIO_PIN_10
#define DI_HP_LP_INTERLOCK_GPIO_Port GPIOD
#define DI_BACKUP_STATUS_Pin GPIO_PIN_11
#define DI_BACKUP_STATUS_GPIO_Port GPIOD
#define DI_SERVICE_Pin GPIO_PIN_12
#define DI_SERVICE_GPIO_Port GPIOD
#define DI_SPARE_1_Pin GPIO_PIN_13
#define DI_SPARE_1_GPIO_Port GPIOD
#define DI_SPARE_2_Pin GPIO_PIN_14
#define DI_SPARE_2_GPIO_Port GPIOD
#define DO_STATUS_LED_Pin GPIO_PIN_8
#define DO_STATUS_LED_GPIO_Port GPIOE
#define DO_FAULT_LED_Pin GPIO_PIN_9
#define DO_FAULT_LED_GPIO_Port GPIOE
#define DO_COMM_LED_Pin GPIO_PIN_10
#define DO_COMM_LED_GPIO_Port GPIOE
#define DO_BACKUP_TRIGGER_Pin GPIO_PIN_11
#define DO_BACKUP_TRIGGER_GPIO_Port GPIOE
#define DO_SPARE_1_Pin GPIO_PIN_12
#define DO_SPARE_1_GPIO_Port GPIOE
#define DO_SPARE_2_Pin GPIO_PIN_13
#define DO_SPARE_2_GPIO_Port GPIOE

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
