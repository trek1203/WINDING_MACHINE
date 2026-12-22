#include "driver_switch.hpp"

static const char *TAG = "SWITCH";

std::atomic<bool> estop_active{false};
std::atomic<bool> start_button_pressed_flag{false};

static TaskHandle_t xEStopTaskHandle = nullptr;

TaskHandle_t xSwitchTaskHandle = NULL;

volatile bool sw_start_active = false;
volatile bool sw_limit_active = false;

[[maybe_unused]] static void vSwitchTask(void *pvParameters)
{
    (void)pvParameters;

    xSwitchTaskHandle = xTaskGetCurrentTaskHandle();

    uint32_t ulSwitchNotifiedValue = 0U;
    TickType_t xLastClickTickEnter = 0;
    TickType_t xLastLimitTick = 0;

    const TickType_t xDebounceDelay = pdMS_TO_TICKS(250);
    const TickType_t xHoldDelay = pdMS_TO_TICKS(50);

    // Инициализируем начальное состояние концевика по реальному уровню на пине PB1
    bool last_stable_limit_state = ((GPIOB->IDR & GPIO_IDR_IDR_1) == 0U);

    while (1)
    {
        if (xTaskNotifyWait(0U, ULONG_MAX, &ulSwitchNotifiedValue, pdMS_TO_TICKS(10)) == pdTRUE)
        {
            const TickType_t xCurrentTick = xTaskGetTickCount();

            if ((ulSwitchNotifiedValue & SW_START) != 0U)
            {
                vTaskDelay(pdMS_TO_TICKS(20));

                if ((GPIOB->IDR & GPIO_IDR_IDR_1) == 0U)
                {
                    if ((xCurrentTick - xLastClickTickEnter) > xDebounceDelay)
                    {
                        LOG_I("START", "Was pressed");
                        sw_start_active = true;
                        xLastClickTickEnter = xTaskGetTickCount();

                        if (active_screen == SCR_HOME &&
                            xZeroSearchTaskHandle == nullptr &&
                            !zero_search_active.load(std::memory_order_acquire))
                        {
                            xTaskCreate(vZeroSearchTask, "ZeroTask", 256, nullptr, tskIDLE_PRIORITY + 5, &xZeroSearchTaskHandle);
                        }
                        else if (active_screen == SCR_AUTO || active_screen == SCR_AUTO_TURNS)
                        {
                            // Запускаем автонамотку
                            start_button_pressed_flag.store(true, std::memory_order_release);
                        }
                        else if (active_screen == SCR_AUTO_WINDING)
                        {
                            const uint8_t current_progress = auto_bar_value.load(std::memory_order_acquire);
                            const bool is_running = auto_winding_active.load(std::memory_order_acquire);

                            if (current_progress >= 100U && !is_running && xAutoWindingTaskHandle == nullptr)
                            {
                                // Намотка завершена — перезапускаем экран и новый цикл
                                start_button_pressed_flag.store(true, std::memory_order_release);
                            }
                            else if (is_running && current_progress < 100U)
                            {
                                const bool paused = auto_winding_paused.load(std::memory_order_acquire);
                                const bool is_stopped = auto_winding_spindle_stopped.load(std::memory_order_acquire);

                                // Если станок на паузе, но шпиндель еще дотормаживает — игнорируем повторное нажатие
                                if (paused && !is_stopped) {
                                    LOG_W(TAG, "Spindle is still stopping, please wait");
                                } else {
                                    auto_winding_paused.store(!paused, std::memory_order_release);
                                    LOG_I(TAG, paused ? "Winding continued" : "Winding paused by operator");
                                }
                            }
                        }
                    }
                }
                // Очищаем дребезг в EXTI и NVIC за время сна
                EXTI->PR = EXTI_PR_PR10;
                NVIC_ClearPendingIRQ(EXTI15_10_IRQn);
            }

            if ((ulSwitchNotifiedValue & SW_LIMIT) != 0U)
            {
                vTaskDelay(pdMS_TO_TICKS(15));

                const bool current_physical_state = ((GPIOB->IDR & GPIO_IDR_IDR_8) == 0U);

                if (current_physical_state != last_stable_limit_state)
                {
                    last_stable_limit_state = current_physical_state;
                    xLastLimitTick = xTaskGetTickCount();

                    TaskHandle_t zero_handle = xZeroSearchTaskHandle;
                    if (current_physical_state)
                    {
                        LOG_I("Limit", "Was pressed");
                        sw_limit_active = true;
                        if (zero_handle != nullptr && zero_search_active.load(std::memory_order_acquire)) {
                            xTaskNotify(zero_handle, SW_LIMIT_PRESSED, eSetBits);
                        }
                    }
                    else
                    {
                        LOG_I("Limit", "Was released");
                        sw_limit_active = false;
                        if (zero_handle != nullptr && zero_search_active.load(std::memory_order_acquire)) {
                            xTaskNotify(zero_handle, SW_LIMIT_RELEASED, eSetBits);
                        }
                    }
                }
                EXTI->PR = EXTI_PR_PR1;
                NVIC_ClearPendingIRQ(EXTI1_IRQn);
            }
        }

        const TickType_t xNow = xTaskGetTickCount();
        if (sw_start_active && ((xNow - xLastClickTickEnter) > xHoldDelay)) {
            sw_start_active = false;
        }
        if (sw_limit_active && ((xNow - xLastLimitTick) > xHoldDelay)) {
            sw_limit_active = false;
        }
    }
}


void init_switch() // PB8 -- концевик, PB1 -- кнопка старт
{
    GPIOB->OSPEEDR |= (0b11U << GPIO_OSPEEDR_OSPEED8_Pos) | (0b11U << GPIO_OSPEEDR_OSPEED1_Pos); // Fast speed
    GPIOB->PUPDR |= (0b01U << GPIO_PUPDR_PUPD8_Pos) | (0b01U << GPIO_PUPDR_PUPD1_Pos); // Pull-up

    SYSCFG->EXTICR[0] |= SYSCFG_EXTICR1_EXTI1_PB;
    SYSCFG->EXTICR[2] |= SYSCFG_EXTICR3_EXTI8_PB; 
    
    EXTI->FTSR |= EXTI_FTSR_TR1 | EXTI_FTSR_TR8; // Falling trigger
    EXTI->RTSR |= EXTI_RTSR_TR8 ; // Rising trigger

    EXTI->IMR |= EXTI_IMR_IM1 | EXTI_IMR_IM8; // Interrupt enable 

    NVIC_SetPriority (EXTI1_IRQn, 6); 
    NVIC_SetPriority (EXTI9_5_IRQn, 6);
    NVIC_EnableIRQ(EXTI1_IRQn);
    NVIC_EnableIRQ(EXTI9_5_IRQn);

    xTaskCreate(vSwitchTask, "Switch task", 512, NULL, tskIDLE_PRIORITY + 2, &xSwitchTaskHandle);

}
extern "C" {
    void EXTI9_5_IRQHandler(){ // Концевик
        // Проверяем линию EXTI8 (Концевик на PB8)
        BaseType_t xHigherPriorityTaskWoken = pdFALSE;

        if ((EXTI->PR & EXTI_PR_PR8) != 0U) {
            EXTI->PR = EXTI_PR_PR8;

            if(xSwitchTaskHandle != nullptr)
            {
                xTaskNotifyFromISR(xSwitchTaskHandle, SW_LIMIT, eSetBits, &xHigherPriorityTaskWoken); // Если отпущен
                portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
            }
        }
        if((EXTI->PR & EXTI_PR_PR6) != 0U) {
            EXTI->PR = EXTI_PR_PR6;
            if(xInputTaskHandle != nullptr)
            {
                xTaskNotifyFromISR(xInputTaskHandle, JOYSTICK_SW_BACK, eSetBits, &xHigherPriorityTaskWoken);
                portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
            }
        }
        portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
    }
}

extern "C" {
    void EXTI1_IRQHandler(){ // Старт
        if ((EXTI->PR & EXTI_PR_PR1) != 0U) {
            EXTI->PR |= EXTI_PR_PR1;
            BaseType_t xHigherPriorityTaskWoken = pdFALSE;
            if (xSwitchTaskHandle != nullptr) {
                xTaskNotifyFromISR(xSwitchTaskHandle, SW_START, eSetBits, &xHigherPriorityTaskWoken);
            }
            portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
        }
    }
}


extern "C" void EXTI15_10_IRQHandler()
{
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;

    // Проверяем линию EXTI12 (Аварийный грибок E-STOP на PB12)
    if ((EXTI->PR & EXTI_PR_PR12) != 0U) {
        EXTI->PR = EXTI_PR_PR12;

        // Мгновенно глушим TIM2/TIM3 и ставим nEN=1 (PA12)
        TIM2->CR1 &= ~TIM_CR1_CEN;
        TIM3->CR1 &= ~TIM_CR1_CEN;
        GPIOA->BSRR = GPIO_BSRR_BS12;

        if (xEStopTaskHandle != nullptr) {
            vTaskNotifyGiveFromISR(xEStopTaskHandle, &xHigherPriorityTaskWoken);
        }
    }
    portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
}

// Задача высшего приоритета для отработки нажатия «грибка» и перезагрузки после отжатия
[[maybe_unused]] static void vEStopTask(void *pvParameters)
{
    (void)pvParameters;
    xEStopTaskHandle = xTaskGetCurrentTaskHandle();

    while (1) {
        // Ждем сигнала от прерывания EXTI2 (фронт +3.3В на PB2)
        // Ждем уведомления ТОЛЬКО если флаг аварии еще не взведен при старте
        if (!estop_active.load(std::memory_order_acquire) && ((GPIOB->IDR & GPIO_IDR_IDR_12) == 0U)) {
            ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        }
        vTaskDelay(pdMS_TO_TICKS(20)); // Антидребезг 20 мс

        // Проверяем, что пин PB12 действительно в высоком уровне (грибок нажат)
        if ((GPIOB->IDR & GPIO_IDR_IDR_12) != 0U) {
            LOG_E("ESTOP", "EMERGENCY STOP PRESSED!");

            // 1. Взводим глобальный флаг аварии и останавливаем все рабочие циклы
            estop_active.store(true, std::memory_order_release);
            auto_winding_active.store(false, std::memory_order_release);
            auto_winding_paused.store(false, std::memory_order_release);
            zero_search_active.store(false, std::memory_order_release);

            // 2. Гарантированно глушим ШИМ и снимаем удержание драйверов
            motor_x_pwm_stop();
            motor_sp_pwm_stop();
            motors_disable();

            // 3. Ждем, пока оператор отожмет грибок (уровень на PB2 вернется в 0)
            while ((GPIOB->IDR & GPIO_IDR_IDR_12) != 0U) {
                vTaskDelay(pdMS_TO_TICKS(50));
            }

            LOG_W("ESTOP", "E-STOP released. Rebooting MCU...");
            // 4. Пауза 200 мс для стабилизации питания 24В на драйверах после замыкания NC-контактов
            vTaskDelay(pdMS_TO_TICKS(200));
            NVIC_SystemReset();
        }

        EXTI->PR = EXTI_PR_PR12;
        NVIC_ClearPendingIRQ(EXTI15_10_IRQn);
    }
}

void init_estop()
{
    // Настройка PB12 как цифровой вход с подтяжкой к земле (Pull-Down)
    GPIOB->MODER &= ~GPIO_MODER_MODER12_Msk;
    GPIOB->PUPDR &= ~GPIO_PUPDR_PUPD12_Msk;
    GPIOB->PUPDR |= (0b10U << GPIO_PUPDR_PUPD12_Pos); // Pull-down (0В в норме, +3.3В при нажатии)

    // Привязываем PB12 к линии EXTI12 (регистр EXTICR[3], индекс 3)
    SYSCFG->EXTICR[3] &= ~SYSCFG_EXTICR4_EXTI12_Msk;
    SYSCFG->EXTICR[3] |= SYSCFG_EXTICR4_EXTI12_PB;

    // Прерывание по нарастающему фронту (0 -> +3.3В при нажатии грибка)
    EXTI->RTSR |= EXTI_RTSR_TR12;
    EXTI->FTSR &= ~EXTI_FTSR_TR12;
    EXTI->PR = EXTI_PR_PR12;
    EXTI->IMR |= EXTI_IMR_IM12;

    // Вектор EXTI15_10_IRQn уже включен в init_switch(), обновляем приоритет на 5
    NVIC_SetPriority(EXTI15_10_IRQn, 5);
    NVIC_EnableIRQ(EXTI15_10_IRQn);

    xTaskCreate(vEStopTask, "EStopTask", 256, nullptr, tskIDLE_PRIORITY + 6, &xEStopTaskHandle);
}
