#pragma once
#include "main.hpp"

#define JOYSTICK_SW_ENTER (1U << 0)
#define JOYSTICK_SW_BACK (1U << 1)

extern volatile uint16_t joystick_adc_buf[2]; // 0 -- sp, 1 -- x
extern volatile bool joystick_button_enter_active;
extern volatile bool joystick_button_back_active; 

enum JoystikDir {
    JOY_CENTER = 0,
    JOY_RIGHT,
    JOY_LEFT,
    JOY_UP,
    JOY_DOWN
};

extern TaskHandle_t xInputTaskHandle;

void vInputTask(void *pvParameters);
JoystikDir read_joystick_x_dir();
JoystikDir read_joystick_sp_dir();
uint16_t joystick_read_x();
uint16_t joystick_read_sp();
uint32_t joystick_read_hz_x(const coefficients_t &coef);
uint32_t joystick_read_hz_sp(const coefficients_t &coef);

void init_joystick();
