#pragma once
#include "main.hpp"

extern TaskHandle_t xMotorsManuTaskHandle;
extern TaskHandle_t xZeroSearchTaskHandle;
extern TaskHandle_t xAutoWindingTaskHandle;

extern int32_t coil_turns; // Количество витков катушки
extern int32_t coil_len_start; // Стартовая координата намотки
extern int32_t coil_len_end; // Конечная координата намотки

extern uint32_t saved_turns; // Сохраненные авто витки для ручного ввода витков  


extern volatile int32_t sp_full_turns;
extern volatile int32_t sp_tens;

extern std::atomic<bool> auto_winding_paused; // Потокобезопасный флаг паузы намотки
extern std::atomic<bool> auto_winding_active; // Потокобезопасный флаг активности намотки. Пока true намотка продолжается
extern std::atomic<bool> auto_winding_spindle_stopped; // Флаг полной остановки
// Флаги поиска нуля
extern std::atomic<bool> zero_search_active;
extern std::atomic<bool> home_is_found;



void vMotorsManuTask(void *pvParameters);
void vZeroSearchTask(void *pvParameters);

// Линейная ось
void motor_x_pwm_set(uint32_t hz);
void motor_x_pwm_stop();
void motor_x_dir_right();
void motor_x_dir_left();
uint32_t motor_x_pwm_set_from_to(uint32_t hz_from, uint32_t hz_to, const coefficients_t &coef);

// Шпиндель
void motor_sp_pwm_set(uint32_t hz);
void motor_sp_pwm_stop();
void motor_sp_dir_clockwise();
void motor_sp_dir_anticlockwise();
uint32_t motor_sp_pwm_set_from_to(uint32_t hz_from, uint32_t hz_to, const coefficients_t &coef);


void motors_enable();
void motors_disable();

void init_motor();

[[maybe_unused]] void vCoordTestTask(void *pvParameters);
[[maybe_unused]] void vAutoWindingTask(void* pvParamaters);


int32_t coord_get_sp_full();
int32_t coord_get_sp_tens();
void coord_reset_to_zero_x();

inline int32_t coord_get_x(){
    return (int32_t)TIM5->CNT;
}