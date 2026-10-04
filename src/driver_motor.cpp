#include "driver_motor.hpp"

TaskHandle_t vMotorsManuTaskHandle = nullptr;

void vMotorsManuTask(void *pvParameters)
{
    (void)pvParameters;
    motors_enable();
    uint16_t DEAD_ZONE = 250;
    uint16_t CENTER = 2048;
    uint16_t x = 0;
    uint16_t sp = 0;
    uint32_t current_hz_sp = 0;
    uint32_t current_hz_x = 0;

    while(1)
    {        
    x = joystick_read_x();
    if((CENTER - DEAD_ZONE) > x){ // Ехать вправо

        if ((TIM2->CR1 & TIM_CR1_CEN) && (GPIOA->ODR & GPIO_ODR_ODR_15) == 0) { // Торможение если реверс
                current_hz_x = motor_x_pwm_set_from_to(current_hz_x, 0, coef);
            }

        motor_x_dir_right();
        current_hz_x = motor_x_pwm_set_from_to(current_hz_x, joystick_read_hz_x(coef), coef);

    }
    else if((CENTER + DEAD_ZONE) < x){ // Ехать влево

        if ((TIM2->CR1 & TIM_CR1_CEN) && (GPIOA->ODR & GPIO_ODR_ODR_15) != 0) { // Торможение если реверс
                current_hz_x = motor_x_pwm_set_from_to(current_hz_x, 0, coef);
            }

        motor_x_dir_left();
        current_hz_x = motor_x_pwm_set_from_to(current_hz_x, joystick_read_hz_x(coef), coef);


    } else {
        if(current_hz_x > 0){
            motor_x_pwm_set_from_to(current_hz_x, 0, coef);
        }
        motor_x_pwm_stop(); // Останов
        current_hz_x = 0;
    } 

    sp = joystick_read_sp();
    if((CENTER - DEAD_ZONE) > sp){ // Крутить по часовой

        if ((TIM3->CR1 & TIM_CR1_CEN) && (GPIOB->ODR & GPIO_ODR_ODR_5) == 0) { // Торможение если реверс
                current_hz_sp = motor_sp_pwm_set_from_to(current_hz_sp, 0, coef);
            }

        motor_sp_dir_clockwise();
        current_hz_sp = motor_sp_pwm_set_from_to(current_hz_sp, joystick_read_hz_sp(coef), coef);
    }
    else if((CENTER + DEAD_ZONE) < sp){ // Крутить против часовой

        if ((TIM3->CR1 & TIM_CR1_CEN) && (GPIOB->ODR & GPIO_ODR_ODR_5) != 0) { 
                current_hz_sp = motor_sp_pwm_set_from_to(current_hz_sp, 0, coef); // Торможение если реверс
            }

        motor_sp_dir_anticlockwise();
        current_hz_sp = motor_sp_pwm_set_from_to(current_hz_sp, joystick_read_hz_sp(coef), coef);
    } else {
        if(current_hz_sp > 0){
            motor_sp_pwm_set_from_to(current_hz_sp, 0, coef);
        }
        motor_sp_pwm_stop();
        current_hz_sp = 0;
    }

    vTaskDelay(pdMS_TO_TICKS(1));
    }
}





void motor_x_pwm_set(uint32_t hz)
{
    if(hz == 0){
        TIM2->CCER &= ~TIM_CCER_CC2E;
        TIM2->CR1 &= ~TIM_CR1_CEN;
        return;
    }

    uint32_t ticks = 10000000UL / hz;
    if(ticks < 2) ticks = 2;

    TIM2->ARR = ticks - 1;
    TIM2->CCR2 = ticks / 2;

    if (!(TIM2->CCER & TIM_CCER_CC2E)) {
        TIM2->CNT = 0;               // Сброс счетчика только при старте с нуля
        TIM2->CCER |= TIM_CCER_CC2E; // Включаем вывод на пин
        TIM2->CR1 |= TIM_CR1_CEN;    // Запуск таймера
    }
}

void motor_sp_pwm_set(uint32_t hz)
{
    if(hz == 0){
        TIM3->CCER &= ~TIM_CCER_CC1E;
        TIM3->CR1 &= ~TIM_CR1_CEN;
        return;
    }

    uint32_t ticks = 10000000UL / hz;
    if(ticks < 2) ticks = 2;
    if(ticks > 65536) {
        ticks = 65536; // Ограничиваем период аппаратным максимумом таймера TIM3 (~152.5 Гц)
    }

    TIM3->ARR = (uint16_t)(ticks - 1);
    TIM3->CCR1 = (uint16_t)(ticks / 2);

    if (!(TIM3->CCER & TIM_CCER_CC1E)) {
        TIM3->CNT = 0;               // Сброс счетчика только при старте с нуля
        TIM3->CCER |= TIM_CCER_CC1E; // Включаем вывод на пин
        TIM3->CR1 |= TIM_CR1_CEN;    // Запуск таймера
    }
}

inline void motor_x_pwm_stop()
{
    TIM2->CR1 &= ~TIM_CR1_CEN;
    TIM2->CCER &= ~TIM_CCER_CC2E;
}

void motor_x_dir_right()
{
    GPIOA->BSRR |= GPIO_BSRR_BS15;
}

void motor_x_dir_left()
{
    GPIOA->BSRR |= GPIO_BSRR_BR15;
}

void motor_sp_pwm_stop()
{
    TIM3->CR1 &= ~TIM_CR1_CEN;
    TIM3->CCER &= ~TIM_CCER_CC1E;
}

void motor_sp_dir_clockwise()
{
    GPIOB->BSRR |= GPIO_BSRR_BS5;
}

void motor_sp_dir_anticlockwise()
{
    GPIOB->BSRR |= GPIO_BSRR_BR5;
}

void motors_enable()
{
    GPIOA->BSRR |= GPIO_BSRR_BR12;
}

void motors_disable()
{
    GPIOA->BSRR |= GPIO_BSRR_BS12;
}

uint32_t motor_x_pwm_set_from_to(uint32_t hz_from, uint32_t hz_to, const coefficients_t &cfg)
{
    if(hz_to > cfg.motor_x_freq_manu_max) hz_to = cfg.motor_x_freq_manu_max;
    if(hz_to < cfg.motor_x_freq_manu_min) hz_to = cfg.motor_x_freq_manu_min;

    if(hz_from == hz_to) return hz_to;

    uint32_t acc_rate = cfg.motor_x_acceleration_rate;
    if(acc_rate == 0) acc_rate = 1;

    if(hz_to > hz_from) // Разгон
    {
        for( ; hz_from < hz_to; ){
            motor_x_pwm_set(hz_from);
            if((hz_to - hz_from) > acc_rate)
            {
                hz_from += acc_rate;
            } else {
                hz_from = hz_to;
            }
            vTaskDelay(pdMS_TO_TICKS(1));
        }
    }
    else if(hz_to < hz_from) // Торможение
    {
        for( ; hz_from > hz_to; ){
            motor_x_pwm_set(hz_from);
            if((hz_from - hz_to) > acc_rate)
            {
                hz_from -= acc_rate;
            } else {
                hz_from = hz_to;
            }
            vTaskDelay(pdMS_TO_TICKS(1));
        }
    }
    motor_x_pwm_set(hz_to);
    return hz_to;
}

uint32_t motor_sp_pwm_set_from_to(uint32_t hz_from, uint32_t hz_to, const coefficients_t &cfg)
{
    if(hz_to > cfg.motor_sp_freq_manu_max) hz_to = cfg.motor_sp_freq_manu_max;
    if(hz_to < cfg.motor_sp_freq_manu_min) hz_to = cfg.motor_sp_freq_manu_min;

    if(hz_from == hz_to) return hz_to;

    uint32_t acc_rate = cfg.motor_sp_acceleration_rate;
    if(acc_rate == 0) acc_rate = 1;

    if(hz_to > hz_from) // Разгон
    {
        for( ; hz_from < hz_to; ){
            motor_sp_pwm_set(hz_from);
            if((hz_to - hz_from) > acc_rate)
            {
                hz_from += acc_rate;
            } else {
                hz_from = hz_to;
            }
            vTaskDelay(pdMS_TO_TICKS(1));
        }
    }
    else if(hz_to < hz_from) // Торможение
    {
        for( ; hz_from > hz_to; ){
            motor_sp_pwm_set(hz_from);
            if((hz_from - hz_to) > acc_rate)
            {
                hz_from -= acc_rate;
            } else {
                hz_from = hz_to;
            }
            vTaskDelay(pdMS_TO_TICKS(1));
        }
    }
    motor_sp_pwm_set(hz_to);
    return hz_to;
}

