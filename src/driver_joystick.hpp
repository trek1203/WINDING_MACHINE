#pragma once
#include "main.hpp"

extern volatile uint16_t joystick_adc_buf[2];
extern TaskHandle_t xInputTaskHandle;

void vInputTask(void *pvParameters);
