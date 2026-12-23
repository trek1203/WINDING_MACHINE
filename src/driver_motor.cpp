#include "driver_motor.hpp"

[[maybe_unused]] static const char* TAG = "MOTOR";

TaskHandle_t xMotorsManuTaskHandle = nullptr;
TaskHandle_t xZeroSearchTaskHandle = nullptr;
TaskHandle_t xAutoWindingTaskHandle = nullptr;

int32_t coil_turns; 
int32_t coil_len_start;
int32_t coil_len_end;

volatile int32_t coord_sp_full_turns = 0;
volatile int32_t coord_sp_tens = 0;
std::atomic<bool> auto_winding_active{false}; // Потокобезопасный флаг активности намотки. Пока true намотка продолжается
std::atomic<bool> auto_winding_paused{false}; // Потокобезопасный флаг паузы намотки. Пока true намотка на паузе
std::atomic<bool> auto_winding_spindle_stopped{true};
std::atomic<bool> zero_search_active{false};
std::atomic<bool> home_is_found{false};

static constexpr int32_t RAMP_ZONE_STEPS = 500; // Дистанция для гашения инерции каретки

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
    static bool current_dir_is_right = true;

    while(1)
    {        
    x = joystick_read_x();
    if((CENTER + DEAD_ZONE) < x){ // Ехать вправо

        if ((TIM2->CR1 & TIM_CR1_CEN) && !current_dir_is_right) { // Торможение если реверс
                current_hz_x = motor_x_pwm_set_from_to(current_hz_x, 0, coef);
                motor_x_pwm_stop();
            }

        motor_x_dir_right();
        current_dir_is_right = true;
        current_hz_x = motor_x_pwm_set_from_to(current_hz_x, joystick_read_hz_x(coef), coef);

    }
    else if((CENTER - DEAD_ZONE) > x){ // Ехать влево

        if ((TIM2->CR1 & TIM_CR1_CEN) && current_dir_is_right) { // Торможение если реверс
                current_hz_x = motor_x_pwm_set_from_to(current_hz_x, 0, coef);
                motor_x_pwm_stop();
            }

        motor_x_dir_left();
        current_dir_is_right = false;
        current_hz_x = motor_x_pwm_set_from_to(current_hz_x, joystick_read_hz_x(coef), coef);


    } else {
        if(current_hz_x > 0){
            motor_x_pwm_set_from_to(current_hz_x, 0, coef);
        }
        motor_x_pwm_stop(); // Останов
        current_hz_x = 0;
    } 

    sp = joystick_read_sp();
    if((CENTER + DEAD_ZONE) < sp){ // Крутить по часовой

        if ((TIM3->CR1 & TIM_CR1_CEN) && (GPIOB->ODR & GPIO_ODR_ODR_5) == 0) { // Торможение если реверс
                current_hz_sp = motor_sp_pwm_set_from_to(current_hz_sp, 0, coef);
            }

        motor_sp_dir_clockwise();
        current_hz_sp = motor_sp_pwm_set_from_to(current_hz_sp, joystick_read_hz_sp(coef), coef);
    }
    else if((CENTER - DEAD_ZONE) > sp){ // Крутить против часовой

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

void vZeroSearchTask(void *pvParameters)
{
    (void)pvParameters;

    uint32_t ulNotifiedValue = 0U;
    uint32_t current_hz_x = 0U;

    home_is_found.store(false, std::memory_order_release);
    zero_search_active.store(true, std::memory_order_release);

    motors_enable();

    // Проверяем, не зажат ли концевик уже на старте
    if ((GPIOB->IDR & GPIO_IDR_IDR_8) == 0U) {
        motor_x_dir_left();
        current_hz_x = coef.motor_x_freq_limit_sw_exit;
        motor_x_pwm_set(current_hz_x); // Сразу запускаем плавный съезд влево
    } else {
        motor_x_dir_right();
        current_hz_x = motor_x_pwm_set_from_to(coef.motor_x_freq_home_min, coef.motor_x_freq_home_max, coef);
    }

    while (zero_search_active.load(std::memory_order_acquire)) {
        if (xTaskNotifyWait(0U, ULONG_MAX, &ulNotifiedValue, pdMS_TO_TICKS(coef.motor_x_limit_find_timeout_ms)) == pdTRUE) {
            // Если оператор нажал BACK — немедленно прерываем поиск нуля
            if ((ulNotifiedValue & SW_LIMIT_ABORT) != 0U || !zero_search_active.load(std::memory_order_acquire)) {
                break;
            }

            if ((ulNotifiedValue & SW_LIMIT_PRESSED) != 0U) {
                // 1. Останавливаем движение вправо
                motor_x_pwm_stop();
                vTaskDelay(pdMS_TO_TICKS(30)); // Короткая пауза для гашения инерции механики

                if (!zero_search_active.load(std::memory_order_acquire)) {
                    break;
                }

                // 2. Включаем реверс влево и запускаем ШИМ на скорости съезда с концевика
                motor_x_dir_left();
                current_hz_x = coef.motor_x_freq_limit_sw_exit;
                motor_x_pwm_set(current_hz_x);
            }

            if ((ulNotifiedValue & SW_LIMIT_RELEASED) != 0U) {
                motor_x_pwm_stop();
                coord_reset_to_zero_x();
                coord_sp_full_turns = 0;
                coord_sp_tens = 0;
                home_is_found.store(true, std::memory_order_release);
                break;
            }
        } else {
            // Вышел таймаут
            break;
        }
    }

    motor_x_pwm_stop();
    motors_disable();
    zero_search_active.store(false, std::memory_order_release);
    xZeroSearchTaskHandle = nullptr;
    vTaskDelete(nullptr);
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

void motor_x_pwm_stop()
{
    TIM2->CR1 &= ~TIM_CR1_CEN;
    TIM2->CCER &= ~TIM_CCER_CC2E;
}

void motor_x_dir_left()
{
    GPIOA->BSRR |= GPIO_BSRR_BS15;
    TIM5->CR1 &= ~TIM_CR1_DIR; // Счёт в минус при движении вправо
}

void motor_x_dir_right()
{
    GPIOA->BSRR |= GPIO_BSRR_BR15;
    TIM5->CR1 |= TIM_CR1_DIR; // Счёт в плюс при движении влево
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

void motor_x_backlash_steps(const coefficients_t &cfg) // Вызывается после останова каретки
{
    bool was_moving_left = (GPIOA->ODR & GPIO_ODR_ODR_15) != 0;

    TIM5->CR1 &= ~TIM_CR1_CEN; // Настраиваем таймер на подсчет шагов люфта
    uint32_t start_backlash_cnt = TIM5->CNT; // Сохраняем текущую координату
    TIM5->CR1 |= TIM_CR1_CEN;
    
    if(was_moving_left){
        motor_x_dir_right();
    } else {
        motor_x_dir_left();
    }

    motor_x_pwm_set(coef.motor_x_freq_limit_sw_exit); // Запускаем ШИМ на безопасной частоте выборки люфта 

    uint32_t target_steps = cfg.motor_x_backlash_steps;
    for (;;) {
        uint32_t current_cnt = TIM5->CNT;
        uint32_t delta = 0;

        if (was_moving_left) {
            // Если мы переключились на движение вправо, TIM5 теперь считает ВНИЗ.
            // Дельта = Стартовое значение - Текущее (уменьшающееся) значение
            delta = start_backlash_cnt - current_cnt;
        } else {
            // Если мы переключились на движение влево, TIM5 теперь считает ВВЕРХ.
            // Дельта = Текущее (растущее) значение - Стартовое значение
            delta = current_cnt - start_backlash_cnt;
        }

        if (delta >= target_steps) {
            break; // Ровно заданное количество микрошагов люфта выбрано физически!
        }
        __NOP(); // Аппаратная пауза конвейера процессора
    }

    motor_x_pwm_stop();
    
    TIM5->CR1 &= ~TIM_CR1_CEN;
    TIM5->CNT = start_backlash_cnt; // Возвращаем текущее значение координаты 
    TIM5->CR1 |= TIM_CR1_CEN;
}

uint32_t motor_x_steps(uint32_t steps, uint32_t hz_target)
{
    if(steps == 0) return 0;
   
    int32_t current_coord_x = static_cast<int32_t>(TIM5->CNT);
    bool was_moving_left = (GPIOA->ODR & GPIO_ODR_ODR_15) != 0;

    motor_x_pwm_set(hz_target);

    // Аппаратное неблокирующео ожидание выполнения пачки импульсов
    for(;;)
    {
        int32_t check_x = coord_get_x();
        uint32_t steps_done = 0;

        if(was_moving_left){
            steps_done = static_cast<uint32_t>(current_coord_x - check_x);
        } else {
            steps_done = static_cast<uint32_t>(check_x - current_coord_x);
        }

        if(steps_done >= steps){
            break; // Пачка импульсов отработана
        }

        __NOP(); // Пауза конвейера Cortex-M4
    }
    return hz_target;
}

void init_motor()
{
    GPIOB->MODER |= (0b10U << GPIO_MODER_MODE4_Pos) | (0b10U << GPIO_MODER_MODE3_Pos); // PB3 && PB4 == Alternate func
    GPIOB->AFR[0] &= ~((0xFU << GPIO_AFRL_AFSEL3_Pos) | (0xFU << GPIO_AFRL_AFSEL4_Pos));
    GPIOB->AFR[0] |= (0b0001U << GPIO_AFRL_AFSEL3_Pos);
    GPIOB->AFR[0] |= (0b0010U << GPIO_AFRL_AFSEL4_Pos);
    GPIOB->OSPEEDR &= ~(GPIO_OSPEEDR_OSPEED3_Msk | GPIO_OSPEEDR_OSPEED4_Msk); // Очистка
    GPIOB->OSPEEDR |= (0b11U << GPIO_OSPEEDR_OSPEED3_Pos) | (0b11U << GPIO_OSPEEDR_OSPEED4_Pos);

    // PB3 X
    TIM2->PSC = 10 - 1; // 10 MHz
    TIM2->ARR = 1000 - 1; // Задает частоту
    TIM2->CCR2 = 500 - 1; // Заполнение

    TIM2->CCMR1 &= ~TIM_CCMR1_CC2S_Msk; // Канал 2 выход
    TIM2->CCMR1 |= (0b110U << TIM_CCMR1_OC2M_Pos); // PWM mode 1
    TIM2->CCMR1 |= TIM_CCMR1_OC2PE; // Preload
    TIM2->CR1 |= TIM_CR1_ARPE; // Буферизация
    
    // PB4 SP
    TIM3->PSC = 10 - 1; // 10 MHz
    TIM3->ARR = 1000 - 1; // Задает частоту
    TIM3->CCR1 = 500 - 1; // Заполнение

    TIM3->CCMR1 &= ~TIM_CCMR1_CC1S_Msk; // Канал 2 выход
    TIM3->CCMR1 |= (0b110U << TIM_CCMR1_OC1M_Pos); // PWM mode 1
    TIM3->CCMR1 |= TIM_CCMR1_OC1PE; // Preload
    TIM3->CR1 |= TIM_CR1_ARPE; // Буферизация

    // PA15 X DIR
    GPIOA->MODER &= ~(0b11U << GPIO_MODER_MODER15_Pos);
    GPIOA->MODER |= (0b01U << GPIO_MODER_MODER15_Pos); // Output
    GPIOA->OSPEEDR |= (0b10U << GPIO_OSPEEDR_OSPEED15_Pos); // Fast speed
    GPIOA->BSRR |= GPIO_BSRR_BR15;
    // PB5 SP DIR
    GPIOB->MODER |= (0b01U << GPIO_MODER_MODER5_Pos); // Output
    GPIOB->OSPEEDR |= (0b10U << GPIO_OSPEEDR_OSPEED5_Pos); // Fast speed
    GPIOB->BSRR |= GPIO_BSRR_BR5;
    // PA12 EN
    GPIOA->MODER |= (0b01U << GPIO_MODER_MODER12_Pos); // Output
    GPIOA->OSPEEDR |= (0b10U << GPIO_OSPEEDR_OSPEED12_Pos); // Fast speed
    GPIOA->BSRR |= GPIO_BSRR_BS12;

    // Таймера считающие координаты
    TIM2->CR2 |= (0b010U << TIM_CR2_MMS_Pos); // Update 
    TIM3->CR2 |= (0b010U << TIM_CR2_MMS_Pos);

    TIM4->SMCR &= ~(TIM_SMCR_TS | TIM_SMCR_SMS);
    TIM5->SMCR &= ~(TIM_SMCR_TS | TIM_SMCR_SMS);

    TIM4->SMCR |= (0b010U << TIM_SMCR_TS_Pos); // ITR2 от TIM3 SP
    TIM5->SMCR &= ~(0b111U << TIM_SMCR_TS_Pos); // ITR0 от TIM2 X

    TIM4->SMCR |= (0b111U << TIM_SMCR_SMS_Pos); // External clock
    TIM5->SMCR |= (0b111U << TIM_SMCR_SMS_Pos);

    TIM4->CNT = 0; // 12800 шагов означает полный оборот шпинделя
    TIM5->CNT = 0; // Содержит количество шагов оси Х

    TIM4->ARR = ((12800 / 2) / 10 - 1) / 2; // Число шагов для одной десятой оборота шпинделя для 1/16
    TIM5->ARR = 0xFFFFFFFFU;

    TIM4->SR &= ~TIM_SR_UIF;
    TIM4->DIER |= TIM_DIER_UIE; // Update interrupt enable

    TIM4->CR1 |= TIM_CR1_CEN;
    TIM5->CR1 |= TIM_CR1_CEN;

    NVIC_SetPriority(TIM4_IRQn, 5); // Вкл прерывание по обновлению таймера
    NVIC_EnableIRQ(TIM4_IRQn);
}

extern "C"{
    void TIM4_IRQHandler(){
        if(TIM4->SR & TIM_SR_UIF)
        {
            TIM4->SR &= ~TIM_SR_UIF;
            if(GPIOB->ODR & GPIO_ODR_OD5){
                coord_sp_tens--;
            } else {
                coord_sp_tens++;
            }
        }
    }
}

bool move_x_to_start_pos(int32_t start_x, int32_t end_x, const coefficients_t &cfg) noexcept
{
    int32_t current_x = coord_get_x();
    if (current_x == start_x) {
        return true;
    }

    // Определяем, в какую сторону пойдет первый рабочий проход намотки
    const bool first_pass_left = (end_x > start_x);
    const int32_t backlash = static_cast<int32_t>(cfg.motor_x_backlash_steps);

    // Если мы подъезжаем к start_x со стороны рабочей зоны (противоположно первому проходу),
    // делаем перебег за start_x на величину люфта, чтобы зайти в точку старта в рабочем направлении
    const bool approach_from_work_zone = first_pass_left ? (current_x > start_x) : (current_x < start_x);
    const int32_t target_1 = (approach_from_work_zone && backlash > 0)
                                 ? (first_pass_left ? (start_x - backlash) : (start_x + backlash))
                                 : start_x;

    // Лямбда для безопасного линейного переезда в конкретную точку
    auto drive_to = [&cfg](int32_t dest_x) noexcept -> bool {
        int32_t pos = coord_get_x();
        if (pos == dest_x) {
            return true;
        }

        const bool move_left = (dest_x > pos); // motor_x_dir_left() -> TIM5 считает вверх (+)
        if (move_left) {
            motor_x_dir_left();
        } else {
            motor_x_dir_right();
        }

        const uint32_t min_hz = cfg.motor_x_freq_auto_min;
        const uint32_t max_hz = cfg.motor_x_freq_auto_max;
        const uint32_t accel = (cfg.motor_x_acceleration_rate > 0U) ? cfg.motor_x_acceleration_rate : 10U;
        uint32_t current_hz = min_hz;

        motor_x_pwm_set(current_hz);

        while (true) {
            // Защита от наезда на концевик или отмены намотки
            if (!auto_winding_active.load(std::memory_order_acquire)) {
                motor_x_pwm_stop();
                return false;
            }

            pos = coord_get_x();
            const int32_t dist_left = move_left ? (dest_x - pos) : (pos - dest_x);

            // Проверка достижения или минимального перелета цели (<= 0 вместо !=)
            if (dist_left <= 0) {
                motor_x_pwm_stop();
                return true;
            }

            // Трапецеидальный профиль скорости (разгон и торможение у цели)
            uint32_t target_hz = max_hz;
            if (dist_left < RAMP_ZONE_STEPS) {
                const uint32_t span = (max_hz > min_hz) ? (max_hz - min_hz) : 0U;
                target_hz = min_hz + ((span * static_cast<uint32_t>(dist_left)) / static_cast<uint32_t>(RAMP_ZONE_STEPS));
            }

            if (current_hz < target_hz) {
                current_hz = ((target_hz - current_hz) > accel) ? (current_hz + accel) : target_hz;
            } else if (current_hz > target_hz) {
                current_hz = ((current_hz - target_hz) > accel) ? (current_hz - accel) : target_hz;
            }

            motor_x_pwm_set(current_hz);
            vTaskDelay(pdMS_TO_TICKS(1));
        }
    };

    // Этап 1: Едем в точку старта (или в точку перебега за старт)
    if (!drive_to(target_1)) {
        return false;
    }

    // Этап 2: Если был перебег для выборки люфта — возвращаемся точно в start_x
    if (target_1 != start_x) {
        vTaskDelay(pdMS_TO_TICKS(20)); // Пауза для стабилизации механики перед реверсом
        if (!drive_to(start_x)) {
            return false;
        }
    }

    return true;
}

[[maybe_unused]] void vCoordTestTask(void *pvParameters){
    (void)pvParameters;
    LOG_I("Coord", "Task started");
    while(1)
    {
        LOG_I("Coord", "X: %i", coord_get_x());
        LOG_I("Coord", "SP: %i", coord_get_sp_tens());
        LOG_I("Coord", "SP_full: %i", coord_get_sp_full());

        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

void coord_reset_to_zero_x(){
    TIM5->CNT = 0;
}

int32_t coord_get_sp_tens(){
    return coord_sp_tens;
}

int32_t coord_get_sp_full(){
    return coord_sp_tens / 10;
}

namespace {

// Плавное изменение частоты шпинделя с S-профилем (уменьшенное ускорение в нижней четверти скоростей)
// Плавное изменение частоты шпинделя с S-профилем (уменьшенное ускорение для защиты тонкого провода)
uint32_t step_sp_smooth(uint32_t current_hz, uint32_t target_hz, const coefficients_t &cfg, uint32_t dt_ms) noexcept
{
    const uint32_t min_hz = (cfg.motor_sp_freq_auto_min > 0U) ? cfg.motor_sp_freq_auto_min : 100U;
    const uint32_t max_hz = (cfg.motor_sp_freq_auto_max >= min_hz) ? cfg.motor_sp_freq_auto_max : min_hz;

    if (target_hz > 0U) {
        if (target_hz > max_hz) {
            target_hz = max_hz;
        }
        if (target_hz < min_hz) {
            target_hz = min_hz;
        }
    }

    if (current_hz == target_hz) {
        return current_hz;
    }

    if (dt_ms == 0U) {
        dt_ms = 1U;
    }

    // Берем делитель плавности из настроек (определяет во сколько раз авторежим плавнее ручного)
    const uint32_t accel_div = (cfg.motor_sp_auto_accel_div > 0U) ? cfg.motor_sp_auto_accel_div : 1U;
    const uint32_t raw_accel = (cfg.motor_sp_acceleration_rate > 0U) ? cfg.motor_sp_acceleration_rate : 5U;
    const uint32_t base_accel = (raw_accel > accel_div) ? (raw_accel / accel_div) : 1U;

    // В первой половине диапазона скоростей дополнительно снижаем ускорение в 3 раза (S-кривая)
    const uint32_t soft_zone = min_hz + ((max_hz - min_hz) >> 1U);
    const uint32_t effective_accel = (current_hz < soft_zone)
                                         ? ((base_accel > 3U) ? (base_accel / 3U) : 1U)
                                         : base_accel;

    const uint32_t step = effective_accel * dt_ms;

    if (current_hz < target_hz) { // Разгон
        if (current_hz < min_hz) {
            current_hz = min_hz;
        } else {
            const uint32_t diff = target_hz - current_hz;
            current_hz += (diff > step) ? step : diff;
        }
    } else { // Торможение
        const uint32_t diff = current_hz - target_hz;
        current_hz -= (diff > step) ? step : diff;
        if (target_hz == 0U && current_hz < min_hz) {
            current_hz = 0U;
        }
    }

    motor_sp_pwm_set(current_hz); // Применяем к железу
    return current_hz;
}



// Блокирующий мягкий разгон или останов шпинделя (для старта, паузы и финиша)
uint32_t ramp_sp_smooth_blocking(uint32_t current_hz, uint32_t target_hz, const coefficients_t &cfg) noexcept
{
    while (current_hz != target_hz) {
        current_hz = step_sp_smooth(current_hz, target_hz, cfg, 1U);
        vTaskDelay(pdMS_TO_TICKS(1));
    }
    return current_hz;
}

struct AutoWindingGuard { // Страж отвечает за корректный выход из run_auto_winding_cycle()
    uint32_t &sp_speed_ref;
    bool mark_finished_100;

    explicit AutoWindingGuard(uint32_t &speed_ref) noexcept
        : sp_speed_ref(speed_ref), mark_finished_100(false) {}

    ~AutoWindingGuard() noexcept { // Деструктор гарантированно вызывается при выходе из run_auto_winding_cycle()
        motor_x_pwm_stop();
        if (sp_speed_ref > 0U && !estop_active.load(std::memory_order_acquire)) {
            ramp_sp_smooth_blocking(sp_speed_ref, 0U, coef); // Мягкий S-стоп шпинделя
        }
        motor_sp_pwm_stop();
        motors_disable();

        auto_winding_active.store(false, std::memory_order_release);
        auto_winding_paused.store(false, std::memory_order_release);
        auto_winding_spindle_stopped.store(true, std::memory_order_release);
        xAutoWindingTaskHandle = nullptr;

        if (mark_finished_100) {
            auto_bar_value.store(100U, std::memory_order_release);
        }
    }

    AutoWindingGuard(const AutoWindingGuard &) = delete;
    AutoWindingGuard &operator=(const AutoWindingGuard &) = delete;
};

// Расчет количества тиков (1/10 об.) шпинделя, необходимых для плавного торможения с current_hz до 0
int32_t calc_sp_brake_ticks(uint32_t current_hz, const coefficients_t &cfg) noexcept
{
    if (current_hz == 0U) {
        return 0;
    }

    const uint32_t accel_div = (cfg.motor_sp_auto_accel_div > 0U) ? cfg.motor_sp_auto_accel_div : 1U;
    const uint32_t raw_accel = (cfg.motor_sp_acceleration_rate > 0U) ? cfg.motor_sp_acceleration_rate : 5U;
    const uint32_t base_accel_ms = (raw_accel > accel_div) ? (raw_accel / accel_div) : 1U;

    // Учитываем реальную S-кривую (ускорение в нижней половине меньше в 3 раза -> среднее ~ base_accel * 1000 / 3)
    const uint32_t avg_accel_sec = (base_accel_ms * 1000U) / 3U;
    if (avg_accel_sec == 0U) {
        return 1;
    }

    // Число импульсов шпинделя до полной остановки: S = F^2 / (2 * a)
    const uint64_t brake_pulses = (static_cast<uint64_t>(current_hz) * current_hz) / (2ULL * avg_accel_sec);

    const uint32_t pulses_per_tick = (TIM4->ARR + 1U) * 2U;
    if (pulses_per_tick == 0U) {
        return 1;
    }

    return static_cast<int32_t>(brake_pulses / pulses_per_tick) + 2;
}


void run_auto_winding_cycle() noexcept
{
    uint32_t current_hz_x = 0U;
    TickType_t last_accel_tick = xTaskGetTickCount();
    uint32_t current_speed_sp = 0U;
    AutoWindingGuard guard(current_speed_sp);

    if (coil_turns <= 0 || coil_len_start == coil_len_end) {
        guard.mark_finished_100 = true;
        return;
    }

    // Определяем левую и правую границы катушки независимо от порядка задания start и end
    const int32_t min_x = (coil_len_start < coil_len_end) ? coil_len_start : coil_len_end;
    const int32_t max_x = (coil_len_start > coil_len_end) ? coil_len_start : coil_len_end;

    motors_enable();

    const int32_t cur_x = coord_get_x();
    bool moving_to_max = (coil_len_end > coil_len_start);

    // Если каретка вне рабочей зоны — выбираем ближайшую границу (min_x или max_x) и выезжаем к ней
    if (cur_x < min_x || cur_x > max_x) {
        const int32_t dist_to_min = (cur_x < min_x) ? (min_x - cur_x) : (cur_x - min_x);
        const int32_t dist_to_max = (cur_x < max_x) ? (max_x - cur_x) : (cur_x - max_x);

        const int32_t entry_x    = (dist_to_min <= dist_to_max) ? min_x : max_x;
        const int32_t opposite_x = (entry_x == min_x) ? max_x : min_x;

        if (!move_x_to_start_pos(entry_x, opposite_x, coef)) {
            return;
        }
        // Начинаем намотку от выбранной ближней границы в сторону противоположной
        moving_to_max = (entry_x == min_x);
    }

    coord_sp_tens = 0;
    coord_sp_full_turns = 0;

    const uint32_t total_x_steps = static_cast<uint32_t>(max_x - min_x);
    const uint32_t total_sp_ticks = static_cast<uint32_t>(coil_turns) * 10U;

    const uint64_t phase_increment = ((static_cast<uint64_t>(total_x_steps) << 32U) / total_sp_ticks);
    uint64_t phase_accumulator = 0ULL;

    int32_t last_sp_tens = coord_sp_tens;

    if (moving_to_max) {
        motor_x_dir_left();
    } else {
        motor_x_dir_right();
    }
    motor_sp_dir_anticlockwise();

    uint32_t base_sync_hz_x = static_cast<uint32_t>(
        (static_cast<uint64_t>(coef.motor_sp_freq_auto_max) * total_x_steps) / total_sp_ticks);
    if (base_sync_hz_x > coef.motor_x_freq_auto_max) {
        base_sync_hz_x = coef.motor_x_freq_auto_max;
    }
    if (base_sync_hz_x < coef.motor_x_freq_auto_min) {
        base_sync_hz_x = coef.motor_x_freq_auto_min;
    }

    // Берем параметры профиля движения из NVS-конфигурации coef
    const uint32_t accel_x = (coef.motor_x_acceleration_rate > 0U) ? coef.motor_x_acceleration_rate : 10U;
    const int32_t finish_decel_ticks = (coef.motor_sp_finish_decel_ticks > 0U)
                                           ? static_cast<int32_t>(coef.motor_sp_finish_decel_ticks)
                                           : 1;
    const int32_t ramp_zone_steps = (coef.motor_x_ramp_zone_steps > 0U)
                                        ? static_cast<int32_t>(coef.motor_x_ramp_zone_steps)
                                        : 1;
    const uint32_t center_pct = (coef.motor_x_center_speed_pct >= 50U && coef.motor_x_center_speed_pct <= 100U)
                                    ? coef.motor_x_center_speed_pct
                                    : 100U;

    bool is_finishing = false; // Флаг фазы плавного торможения перед финишем

    auto_winding_active.store(true, std::memory_order_release);
    auto_winding_spindle_stopped.store(false, std::memory_order_release);
    TickType_t last_sp_tick = xTaskGetTickCount();

    while (auto_winding_active.load(std::memory_order_acquire)) {
        const TickType_t now_loop_tick = xTaskGetTickCount();
        const uint32_t sp_dt_ms = static_cast<uint32_t>(now_loop_tick - last_sp_tick) * portTICK_PERIOD_MS;
        last_sp_tick = now_loop_tick;

        const int32_t current_sp_tens_snap = coord_sp_tens;

        uint32_t progress = (static_cast<uint32_t>(current_sp_tens_snap > 0 ? current_sp_tens_snap : 0) * 100U) / total_sp_ticks;
        if (progress >= 100U) {
            progress = 99U; // Для изменения UI только после полной остановки, чтобы исключить перезапуск намотки поверх вращающегося мотора
        }
        auto_bar_value.store(static_cast<uint8_t>(progress), std::memory_order_relaxed);

                // --- ОБРАБОТКА ПАУЗЫ (СИНХРОННОЕ ТОРМОЖЕНИЕ ОБЕИХ ОСЕЙ С РАЗВОРОТОМ НА ГРАНИЦАХ) ---
        if (auto_winding_paused.load(std::memory_order_acquire)) {
            const uint32_t sp_at_pause = (current_speed_sp > 0U) ? current_speed_sp : 1U;
            const uint32_t x_at_pause  = current_hz_x;

            // Плавно тормозим шпиндель и пропорционально ему замедляем каретку X до 0 Гц,
            // не давая каретке выехать за пределы [min_x .. max_x]
            while (current_speed_sp > 0U && !estop_active.load(std::memory_order_acquire)) {
                current_speed_sp = step_sp_smooth(current_speed_sp, 0U, coef, 1U);

                if (x_at_pause > 0U) {
                    const int32_t cur_pause_x = coord_get_x();

                    // Проверяем, не уперлась ли каретка в край катушки во время торможения
                    if (moving_to_max && (cur_pause_x >= max_x)) {
                        motor_x_pwm_stop();
                        vTaskDelay(pdMS_TO_TICKS(15));
                        motor_x_backlash_steps(coef);
                        moving_to_max = false;
                        motor_x_dir_right();
                    } else if (!moving_to_max && (cur_pause_x <= min_x)) {
                        motor_x_pwm_stop();
                        vTaskDelay(pdMS_TO_TICKS(15));
                        motor_x_backlash_steps(coef);
                        moving_to_max = true;
                        motor_x_dir_left();
                    }

                    uint32_t next_hz_x = static_cast<uint32_t>(
                        (static_cast<uint64_t>(x_at_pause) * current_speed_sp) / sp_at_pause);

                    // Притормаживаем у краев зоны [min_x .. max_x], чтобы разворот на паузе был мягким
                    const int32_t dist_edge = moving_to_max ? (max_x - cur_pause_x) : (cur_pause_x - min_x);
                    if (dist_edge > 0 && dist_edge <= ramp_zone_steps && next_hz_x > coef.motor_x_freq_auto_min) {
                        const uint32_t range = next_hz_x - coef.motor_x_freq_auto_min;
                        next_hz_x = coef.motor_x_freq_auto_min +
                                    ((range * static_cast<uint32_t>(dist_edge)) / static_cast<uint32_t>(ramp_zone_steps));
                    }

                    if (next_hz_x == 0U) {
                        motor_x_pwm_stop();
                    } else {
                        motor_x_pwm_set(next_hz_x);
                    }
                    current_hz_x = next_hz_x;
                }

                // Продолжаем обновлять прогресс-бар, пока шпиндель докручивает витки на торможении
                const int32_t pause_sp_snap = coord_sp_tens;
                uint32_t pause_progress = (static_cast<uint32_t>(pause_sp_snap > 0 ? pause_sp_snap : 0) * 100U) / total_sp_ticks;
                if (pause_progress >= 100U) {
                    pause_progress = 99U;
                }
                auto_bar_value.store(static_cast<uint8_t>(pause_progress), std::memory_order_relaxed);

                vTaskDelay(pdMS_TO_TICKS(1));
            }

            motor_x_pwm_stop();
            current_hz_x = 0U;
            motor_sp_pwm_stop();
            motors_disable();
            auto_winding_spindle_stopped.store(true, std::memory_order_release);

            // Ожидаем снятия с паузы
            while (auto_winding_paused.load(std::memory_order_acquire)) {
                if (!auto_winding_active.load(std::memory_order_acquire)) {
                    break;
                }
                vTaskDelay(pdMS_TO_TICKS(10));
            }

            // Возобновляем намотку после снятия с паузы
            if (auto_winding_active.load(std::memory_order_acquire)) {
                motors_enable();
                current_hz_x = 0U;
                current_speed_sp = 0U;
                last_sp_tens = coord_sp_tens;
                last_sp_tick = xTaskGetTickCount();
                if (moving_to_max) {
                    motor_x_dir_left();
                } else {
                    motor_x_dir_right();
                }
                auto_winding_spindle_stopped.store(false, std::memory_order_release);
            }
            continue;
        }


        // --- УПРАВЛЕНИЕ СКОРОСТЬЮ ШПИНДЕЛЯ (ПЛАВНЫЙ ДОЕЗД ПО ОСТАТКУ ВИТКОВ ДО MIN_HZ, ЗАТЕМ СТОП) ---
        const int32_t ticks_left = static_cast<int32_t>(total_sp_ticks) - current_sp_tens_snap;
        const int32_t dynamic_brake_ticks = calc_sp_brake_ticks(coef.motor_sp_freq_auto_max, coef);
        const int32_t start_brake_threshold = (dynamic_brake_ticks > finish_decel_ticks)
                                                  ? dynamic_brake_ticks
                                                  : finish_decel_ticks;

        uint32_t desired_sp_hz = coef.motor_sp_freq_auto_max;

        if (ticks_left <= 0 || is_finishing) {
            // Заданные витки достигнуты — к этому моменту скорость уже снижена до min_hz,
            // теперь мягко доводим до 0 Гц без рывка!
            is_finishing = true;
            desired_sp_hz = 0U;
        } else if (ticks_left <= start_brake_threshold) {
            // На участке торможения плавно снижаем целевую скорость от max_hz до min_hz
            // строго пропорционально оставшимся тикам (ticks_left)
            const uint32_t sp_span = (coef.motor_sp_freq_auto_max > coef.motor_sp_freq_auto_min)
                                         ? (coef.motor_sp_freq_auto_max - coef.motor_sp_freq_auto_min)
                                         : 0U;
            desired_sp_hz = coef.motor_sp_freq_auto_min +
                            ((sp_span * static_cast<uint32_t>(ticks_left)) / static_cast<uint32_t>(start_brake_threshold));
        }

        current_speed_sp = step_sp_smooth(current_speed_sp, desired_sp_hz, coef, sp_dt_ms);

        // Непрерывное пропорциональное замедление каретки X каждую мс во время торможения SP
        if ((ticks_left <= start_brake_threshold || is_finishing) && current_hz_x > 0U) {
            const uint32_t sp_max = (coef.motor_sp_freq_auto_max > 0U) ? coef.motor_sp_freq_auto_max : 1U;
            const uint32_t proportional_x = static_cast<uint32_t>(
                (static_cast<uint64_t>(base_sync_hz_x) * current_speed_sp) / sp_max);
            if (proportional_x < current_hz_x) {
                current_hz_x = proportional_x;
                if (current_hz_x == 0U) {
                    motor_x_pwm_stop();
                } else {
                    motor_x_pwm_set(current_hz_x);
                }
            }
        }

        // Выходим из цикла ТОЛЬКО когда шпиндель физически дотормозил до 0 Гц (без обрыва по ticks_left <= 0!)
        if (is_finishing && current_speed_sp == 0U) {
            motor_x_pwm_stop();
            motor_sp_pwm_stop();
            guard.mark_finished_100 = true;
            break;
        }


        // --- СИНХРОНИЗАЦИЯ ОСИ X (МАСШТАБИРУЕТСЯ ОТ РЕАЛЬНОЙ СКОРОСТИ ШПИНДЕЛЯ) ---
        if (current_sp_tens_snap != last_sp_tens) {
            const int32_t diff_ticks = current_sp_tens_snap - last_sp_tens;
            const uint32_t delta_ticks = static_cast<uint32_t>(diff_ticks < 0 ? -diff_ticks : diff_ticks);
            last_sp_tens = current_sp_tens_snap;

            phase_accumulator += phase_increment * delta_ticks;
            const uint32_t steps_to_move_x = static_cast<uint32_t>(phase_accumulator >> 32U);
            phase_accumulator &= 0xFFFFFFFFULL;

            if (steps_to_move_x > 0U) {
                int32_t current_x = coord_get_x();

                // Пропорциональная рабочая частота X под текущую скорость шпинделя (на разгоне и торможении)
                const uint32_t sp_max = (coef.motor_sp_freq_auto_max > 0U) ? coef.motor_sp_freq_auto_max : 1U;
                uint32_t scaled_base_hz_x = static_cast<uint32_t>(
                    (static_cast<uint64_t>(base_sync_hz_x) * current_speed_sp) / sp_max);

                if (!is_finishing && scaled_base_hz_x < coef.motor_x_freq_auto_min) {
                    scaled_base_hz_x = coef.motor_x_freq_auto_min;
                }

                // Учет коррекции скорости в центре (100% — равномерно, <100% — плавное замедление в центре)
                uint32_t target_hz_x = scaled_base_hz_x;
                if (center_pct < 100U && total_x_steps > 0U) {
                    const int32_t d_max = max_x - current_x;
                    const int32_t d_min = current_x - min_x;
                    int32_t dist_nearest = (d_max < d_min) ? d_max : d_min;
                    if (dist_nearest < 0) {
                        dist_nearest = 0;
                    }
                    const int32_t half_span = static_cast<int32_t>(total_x_steps >> 1U);
                    if (half_span > 0) {
                        const uint32_t factor = 100U - (((100U - center_pct) * static_cast<uint32_t>(dist_nearest)) / static_cast<uint32_t>(half_span));
                        target_hz_x = (scaled_base_hz_x * factor) / 100U;
                    }
                }

                int32_t distance_to_edge = moving_to_max ? (max_x - current_x) : (current_x - min_x);
                const uint32_t edge_min_hz = is_finishing ? 0U : coef.motor_x_freq_auto_min;
                const uint32_t hz_range = (target_hz_x > edge_min_hz) ? (target_hz_x - edge_min_hz) : 0U;

                if (distance_to_edge <= ramp_zone_steps && distance_to_edge > 0) {
                    target_hz_x = edge_min_hz +
                                  ((hz_range * static_cast<uint32_t>(distance_to_edge)) / static_cast<uint32_t>(ramp_zone_steps));
                }

                // Разворот на краю и выборка люфтов
                if ((moving_to_max && (current_x >= max_x)) || 
                    (!moving_to_max && (current_x <= min_x))) {
                    motor_x_pwm_stop();
                    motor_x_backlash_steps(coef);
                    current_hz_x = 0U;
                    moving_to_max = !moving_to_max;
                    current_x = coord_get_x();
                    distance_to_edge = moving_to_max ? (max_x - current_x) : (current_x - min_x);
                    target_hz_x = edge_min_hz;
                }

                const int32_t distance_from_start_edge = static_cast<int32_t>(total_x_steps) - distance_to_edge;
                if (distance_from_start_edge <= ramp_zone_steps && distance_from_start_edge > 0) {
                    target_hz_x = edge_min_hz +
                                  ((hz_range * static_cast<uint32_t>(distance_from_start_edge)) / static_cast<uint32_t>(ramp_zone_steps));
                }

                if (!is_finishing && target_hz_x < coef.motor_x_freq_auto_min) {
                    target_hz_x = coef.motor_x_freq_auto_min;
                }
                if (target_hz_x > scaled_base_hz_x) {
                    target_hz_x = scaled_base_hz_x;
                }

                const TickType_t now_tick = xTaskGetTickCount();
                if (!is_finishing && current_hz_x < coef.motor_x_freq_auto_min) {
                    current_hz_x = coef.motor_x_freq_auto_min;
                    last_accel_tick = now_tick;
                } else if (current_hz_x < target_hz_x) {
                    uint32_t dt_ms = static_cast<uint32_t>(now_tick - last_accel_tick) * portTICK_PERIOD_MS;
                    if (dt_ms == 0U) {
                        dt_ms = 1U;
                    }
                    last_accel_tick = now_tick;

                    const uint32_t accel_step = accel_x * dt_ms;
                    const uint32_t diff_hz = target_hz_x - current_hz_x;
                    current_hz_x += (diff_hz > accel_step) ? accel_step : diff_hz;
                } else {
                    current_hz_x = target_hz_x;
                    last_accel_tick = now_tick;
                }

                // Восстанавливаем рабочее направление (обязательно после motor_x_backlash_steps)
                if (moving_to_max) {
                    motor_x_dir_left();
                } else {
                    motor_x_dir_right();
                }

                if (current_hz_x == 0U) {
                    motor_x_pwm_stop();
                } else {
                    motor_x_steps(steps_to_move_x, current_hz_x);
                }
            }
        }
        vTaskDelay(pdMS_TO_TICKS(1));
    }
}      
} // namespace


[[maybe_unused]] void vAutoWindingTask(void *ctx)
{
    (void)ctx;
    run_auto_winding_cycle();
    vTaskDelete(nullptr);
}
