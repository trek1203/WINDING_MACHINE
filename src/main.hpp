#pragma once
#include "stm32f4xx.h"
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <cmath>
#include <atomic>

#include "lvgl.h"

#include "core_log.hpp"
#include "common_types.hpp"
#include "init.hpp"
#include "driver_protocols.hpp"
#include "driver_st7789.hpp"
#include "driver_int.hpp"
#include "driver_display.hpp"
#include "driver_joystick.hpp"
#include "driver_motor.hpp"
#include "driver_switch.hpp"
#include "driver_flash.hpp"

#ifdef __cplusplus
extern "C" {
#endif

extern coefficients_t coef; // Структура коэффициентов

// Макросы для светодиодов (активный высокий уровень - светодиод включается при 1)
#define LED_OFF()    (GPIOC->BSRR = GPIO_BSRR_BS13)    // PC13 ON
#define LED_ON()   (GPIOC->BSRR = GPIO_BSRR_BR13)    // PC13 OFF
#define LED_TOGGLE() (GPIOC->ODR ^= GPIO_ODR_ODR_13)  // PC13 TOGGLE

void delay_ms(uint32_t ms);

// FreeRTOS хуки (минимальные заглушки)
void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName);
void vApplicationMallocFailedHook(void);
void vApplicationIdleHook(void);

#ifdef __cplusplus
}
#endif