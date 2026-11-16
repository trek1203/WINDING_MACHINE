#include "driver_motor.hpp"

static const char* TAG = "MOTOR";

TaskHandle_t xMotorsManuTaskHandle = nullptr;
TaskHandle_t xZeroSearchTaskHandle = nullptr;
TaskHandle_t xAutoWindingTaskHandle = nullptr;

int32_t coil_turns; 
int32_t coil_len_start;
int32_t coil_len_end;

volatile int32_t coord_sp_full_turns = 0;
volatile int32_t coord_sp_tens = 0;
bool home_is_found = false;
std::atomic<bool> auto_winding_active{false}; // Потокобезопасный флаг активности намотки. Пока true намотка продолжается
std::atomic<bool> auto_winding_paused{false}; // Потокобезопасный флаг паузы намотки. Пока true намотка на паузе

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

void vZeroSearchTask(void *pvParameters)
{
    (void)pvParameters;

    uint32_t ulNotifiedValue = 0;
    uint32_t current_hz_x = 0;

    home_is_found = false;

    lv_obj_send_event(active_screen_container, (lv_event_code_t)EVENT_HOME_SHOW_SPINNER, nullptr);
    lv_obj_send_event(active_screen_container, (lv_event_code_t)EVENT_HOME_STATE_HOME, nullptr);

    motors_enable();
    motor_x_dir_right();
    current_hz_x = motor_x_pwm_set_from_to(coef.motor_x_freq_home_min, coef.motor_x_freq_home_max, coef); // Начинаем движение вправо

    while(1){
        if(xTaskNotifyWait(0, ULONG_MAX, &ulNotifiedValue, pdMS_TO_TICKS(coef.motor_x_limit_find_timeout_ms)) == pdTRUE){ // Таймаут на выход в 0
            if(ulNotifiedValue & SW_LIMIT_PRESSED){ // Если наехали на концевик
                current_hz_x = motor_x_pwm_set_from_to(current_hz_x, 0, coef);
                motor_x_dir_left();
                current_hz_x = motor_x_pwm_set_from_to(current_hz_x, coef.motor_x_freq_limit_sw_exit, coef); // Запуск съезда с концевика
            }
            if(ulNotifiedValue & SW_LIMIT_RELEASED){ // Если съехали с концевика
                current_hz_x = motor_x_pwm_set_from_to(current_hz_x, 0, coef);
                home_is_found = true; // Обнуление координат
                coord_reset_to_zero_x(); 
                coord_sp_full_turns = 0;
                coord_sp_tens = 0;                
                goto EXIT;
            }
        } else { // Если таймаут вышел останавливаем моторы и уничтожаем задачу
            EXIT:
            motor_x_pwm_stop();
            motors_disable();
            xZeroSearchTaskHandle = nullptr;
            lv_obj_send_event(active_screen_container, (lv_event_code_t)EVENT_HOME_HIDE_SPINNER, nullptr);
            lv_obj_send_event(active_screen_container, (lv_event_code_t)EVENT_HOME_STATE_HOME, nullptr);
            vTaskDelete(NULL);
        }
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

    TIM4->ARR = (12800 / 2) / 10 - 1; // Число шагов для одной десятой оборота шпинделя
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

[[maybe_unused]] void vAutoWindingTask(void* pvParamaters)
{
    (void)pvParamaters;

    if (coil_turns <= 0 || coil_len_start == coil_len_end) {
        auto_bar_value.store(static_cast<uint8_t>(100), std::memory_order_relaxed);
        auto_winding_active.store(false, std::memory_order_release);
        xAutoWindingTaskHandle = nullptr;
        vTaskDelete(nullptr);
        return;
    }
    
    motors_enable();

    //uint32_t current_speed_x = 0;
    uint32_t current_speed_sp = 0;

    if(coord_get_x() > coil_len_end || coord_get_x() < coil_len_start){ // Если мы не в пределах катушки выезжаем в ее начало
        if (!move_x_to_start_pos(coil_len_start, coil_len_end, coef)) {
            motor_x_pwm_stop();
            motors_disable();
            auto_winding_active.store(false, std::memory_order_release);
            xAutoWindingTaskHandle = nullptr;
            vTaskDelete(nullptr);
            return;
        }
    }
    
    coord_sp_tens = 0; // Обнуляем шпиндель
    coord_sp_full_turns = 0;

    uint32_t total_x_steps = std::abs(static_cast<long>(coil_len_end - coil_len_start)); // Количество шагов на поверхность намотки 
    LOG_I(TAG, "Steps x: %u", total_x_steps);
    uint32_t total_sp_ticks = coil_turns * 10; // Количество шагов чтобы выполнить нужное кол-во оборотов шпинделя
    LOG_I(TAG, "Ticks sp: %u", total_sp_ticks);

    // 64 битный шаг фазы. Вычисляем скольок шагов Х приходится на тик шпинделя
    uint64_t phase_increment = (((static_cast<uint64_t>(total_x_steps)) << 32) / total_sp_ticks);
    uint64_t phase_accumulator = 0; // Аккумулятор накапливающий дробные части шагов

    int32_t last_sp_tens = coord_sp_tens;
    bool moving_forward = (coil_len_end > coil_len_start); // Определяем направление координат намотки 

    if(moving_forward) motor_x_dir_left(); else motor_x_dir_right(); // Выставляем направления моторов
    motor_sp_dir_anticlockwise();

     // Рассчитываем идеальную синхронную частоту шагов укладчика под текущую скорость шпинделя
    // Частота_Х = Частота_SP * (Шаги_Х / Тики_SP)
    uint32_t sync_hz_x = static_cast<uint32_t>((static_cast<uint64_t>(coef.motor_sp_freq_auto_max) * total_x_steps) / total_sp_ticks);
    if (sync_hz_x > coef.motor_x_freq_auto_max) sync_hz_x = coef.motor_x_freq_auto_max;
    if (sync_hz_x < coef.motor_x_freq_auto_min) sync_hz_x = coef.motor_x_freq_auto_min;

    // Базовая (максимальная) рабочая частота синхронизации X
    uint32_t base_sync_hz_x = static_cast<uint32_t>((static_cast<uint64_t>(coef.motor_sp_freq_auto_max) * total_x_steps) / total_sp_ticks);
    if (base_sync_hz_x > coef.motor_x_freq_auto_max) base_sync_hz_x = coef.motor_x_freq_auto_max;
    
    auto_winding_active.store(true, std::memory_order_release); // Разрешаем работу цикла

    if(auto_winding_active.load(std::memory_order_relaxed)) { // Включаем шпиндель если разрешена работа
        current_speed_sp = motor_sp_pwm_set_from_to(current_speed_sp, coef.motor_sp_freq_auto_max, coef); // Разгон шпинделя
    }

    while(auto_winding_active.load(std::memory_order_relaxed)){ // Если потокобезопасная переменная == true то продолжаем мотать
        int32_t current_sp_tens_snap = coord_sp_tens;

        if(total_sp_ticks > 0)
        { // Работа с прогресс баром
            uint32_t progress = (static_cast<uint32_t>(current_sp_tens_snap > 0 ? current_sp_tens_snap : 0) * 100U) / total_sp_ticks;
            if(progress > 100U){
                progress = 99U; // Для избежания гонок и завершения цикла
            }
            auto_bar_value.store(static_cast<uint8_t>(progress), std::memory_order_relaxed);
        }

        if(current_sp_tens_snap >= static_cast<int32_t>(total_sp_ticks)) break; // Проверка окончания намотки по достижению заданного числа витков  

        // --- БЛОК ОБРАБОТКИ ПАУЗЫ --- //
        if(auto_winding_paused.load(std::memory_order_relaxed))
        {
            // 1. Останавливаем шпиндель и укладчик
            motor_x_pwm_stop();
            current_speed_sp = motor_sp_pwm_set_from_to(current_speed_sp, 0, coef);
            motor_sp_pwm_stop();
            motors_disable();

            // 2. Уходим в циклическое ожидание снятия паузы
            while(auto_winding_paused.load(std::memory_order_relaxed))
            {
                if(!auto_winding_active.load(std::memory_order_relaxed)) break; // Если во время паузы решили выйти из автонамотки -- прекращаем цикл
                vTaskDelay(pdMS_TO_TICKS(10));
            }

            // 3. Вышли из паузы (возобновляем работу)
            if(auto_winding_active.load(std::memory_order_relaxed))
            {
                motors_enable();
                current_speed_sp = motor_sp_pwm_set_from_to(current_speed_sp, coef.motor_sp_freq_auto_max, coef);
                last_sp_tens = coord_sp_tens;
            }
            
            continue; // Возвращаемся в начало основного цикла
        }
        
        if(current_sp_tens_snap != last_sp_tens) // Проверяем изменилась ли координата намотки шпинделя
        {
            uint32_t delta_ticks = static_cast<uint32_t>(std::abs(current_sp_tens_snap - last_sp_tens)); // Получаем количество тиков
            last_sp_tens = current_sp_tens_snap;

            // --- ЯДРО ЦИФРОВОГО РЕДУКТОРА (АККУМУЛЯТОР) --- //
            phase_accumulator += phase_increment * delta_ticks; // Вычисляем сколько шагов Х надо сделать
            uint32_t steps_to_move_x = static_cast<uint32_t>(phase_accumulator >> 32);
            phase_accumulator &= 0xFFFFFFFFU; // Сброс целой части

            if(steps_to_move_x > 0) // Если еще есть куда ехать
            {
                int32_t current_x = coord_get_x();
                uint32_t dynamic_hz_x = base_sync_hz_x;

                // --- Вычисление дистанции до рампы торможения --- //
                int32_t distance_to_edge = 0;
                if(moving_forward){
                    distance_to_edge = coil_len_end - current_x;
                } else {
                    distance_to_edge = current_x - coil_len_start;
                }

                // Если вошли в зону рампы плавно тормозим
                if(distance_to_edge <= RAMP_ZONE_STEPS && distance_to_edge > 0){
                    // Линейная интерполяция частоты от base_sync_hz_x до motor_x_freq_auto_min
                    uint32_t hz_range = base_sync_hz_x - coef.motor_x_freq_auto_min;
                    dynamic_hz_x = coef.motor_x_freq_auto_min + ((hz_range * distance_to_edge) / RAMP_ZONE_STEPS);
                }

                if((moving_forward && (current_x >= coil_len_end)) || (!moving_forward && (current_x <= coil_len_start))) // ДОСТИГНУТ КРАЙ. Делаем разворот каретки
                {
                    motor_x_pwm_stop();
                    motor_x_backlash_steps(coef); // Выбираем люфт
                    moving_forward = !moving_forward;

                    // Пересчитываем дистанцию заново для корректного старта рампы разгона
                    current_x = coord_get_x();
                    distance_to_edge = moving_forward ? (coil_len_end - current_x) : (current_x - coil_len_start);
                    dynamic_hz_x = coef.motor_x_freq_auto_min;
                }
                // Если мы только что развернулись и отъезжаем от края — плавно разгоняемся
                int32_t distance_from_start_edge = total_x_steps - distance_to_edge;
                if (distance_from_start_edge <= RAMP_ZONE_STEPS && distance_from_start_edge > 0) {
                    uint32_t hz_range = base_sync_hz_x - coef.motor_x_freq_auto_min;
                    dynamic_hz_x = coef.motor_x_freq_auto_min + ((hz_range * distance_from_start_edge) / RAMP_ZONE_STEPS);
                }

                // Защитная проверка лимитов частоты перед отправкой в таймер
                if (dynamic_hz_x < coef.motor_x_freq_auto_min) dynamic_hz_x = coef.motor_x_freq_auto_min;
                if (dynamic_hz_x > base_sync_hz_x) dynamic_hz_x = base_sync_hz_x;

                // Выдаем шаги на динамически рассчитанной «гладкой» частоте
                motor_x_steps(steps_to_move_x, dynamic_hz_x);            
            }
        }

        vTaskDelay(pdMS_TO_TICKS(1));
    }
    auto_winding_active.store(false, std::memory_order_release); // Запрещаем работу цикла автонамотки
    motor_x_pwm_stop(); // Останавливаемся 
    motor_sp_pwm_set_from_to(current_speed_sp, 0, coef);
    motors_disable();
    if(xAutoWindingTaskHandle != nullptr) xAutoWindingTaskHandle = nullptr;
    auto_bar_value.store(100U, std::memory_order_release); // Только теперь разрешаем UI считать намотку завершенной!
    vTaskDelete(NULL);
}