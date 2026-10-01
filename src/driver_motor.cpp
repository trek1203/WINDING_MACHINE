#include "driver_motor.hpp"

void vMotorsTestTask(void *pvParameters)
{
    (void)pvParameters;
    motors_enable();
    motor_x_pwm_set(20000);
    motor_sp_pwm_set(15000);

    while(1)
    {
        vTaskDelay(pdMS_TO_TICKS(3000));
        motor_sp_dir_clockwise();
        motor_x_dir_right();

        vTaskDelay(pdMS_TO_TICKS(3000));
        motor_sp_dir_clockwise();
        motor_x_dir_left();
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
    GPIOA->BSRR |= GPIO_BSRR_BR15;
}

void motor_x_dir_left()
{
    GPIOA->BSRR |= GPIO_BSRR_BS15;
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
