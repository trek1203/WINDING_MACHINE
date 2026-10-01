#pragma once
#include "main.hpp"

void vMotorsTestTask(void *pvParameters);

void motor_x_pwm_set(uint32_t hz);
void motor_x_pwm_stop();
void motor_x_dir_right();
void motor_x_dir_left();

void motor_sp_pwm_set(uint32_t hz);
void motor_sp_pwm_stop();
void motor_sp_dir_clockwise();
void motor_sp_dir_anticlockwise();

void motors_enable();
void motors_disable();






