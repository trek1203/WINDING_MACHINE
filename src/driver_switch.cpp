#include "driver_switch.hpp"

static const char *TAG = "SWITCH";

TaskHandle_t xSwitchTaskHandle = NULL;

volatile bool sw_start_active = false;
volatile bool sw_limit_active = false;

[[maybe_unused]] static void vSwitchTask(void *pvParameters)
{
    (void)pvParameters;

    xSwitchTaskHandle = xTaskGetCurrentTaskHandle();

    uint32_t ulSwitchNotifiedValue = 0;
    TickType_t xLastClickTickEnter = 0;
    TickType_t xLastClickTickBack = 0;

    const TickType_t xDebounceDelay = pdMS_TO_TICKS(250);
    const TickType_t xHoldDelay = pdMS_TO_TICKS(50);
    
    bool last_stable_limit_state = false;

    while(1)
    {
        if(xTaskNotifyWait(0, ULONG_MAX, &ulSwitchNotifiedValue, pdMS_TO_TICKS(10)) == pdTRUE)
        {
            TickType_t xCurrentTick = xTaskGetTickCount();

            if(ulSwitchNotifiedValue & SW_START) 
            {
                vTaskDelay(pdMS_TO_TICKS(20));

                if ((GPIOB->IDR & GPIO_IDR_IDR_10) == 0)
                {
                    if((xCurrentTick - xLastClickTickEnter) > xDebounceDelay)
                    {
                        LOG_I("START", "Was pressed");
                        sw_start_active = true;
                        xLastClickTickEnter = xTaskGetTickCount(); 

                        if(active_screen == SCR_HOME && xZeroSearchTaskHandle == nullptr){
                            xTaskCreate(vZeroSearchTask, "ZeroTask", 256, NULL, tskIDLE_PRIORITY + 5, &xZeroSearchTaskHandle);
                        }
                        else if(active_screen == SCR_AUTO){ // Если в режиме авто нажали ENTER запускаем намотку
                            came_from_turns_screen = false;
                            auto_bar_value.store(0, std::memory_order_release);
                            auto_winding_paused.store(false, std::memory_order_release);
                            auto_winding_active.store(true, std::memory_order_release);
                            disp_switch_screen(SCR_AUTO_WINDING);
                        }
                        else if(active_screen == SCR_AUTO_WINDING){
                            uint8_t current_progress = auto_bar_value.load(std::memory_order_relaxed);
                            if(current_progress >= 100)
                            { // Если намотка завершена при нажатии START начинаем новую намотку 
                                display_auto_ui_winding_exit(); // Удаление таймеров обновление указателей
                                auto_bar_value.store(static_cast<uint8_t>(0), std::memory_order_relaxed); // Обнуление прогресс-бара для ui 
                            auto_winding_paused.store(false, std::memory_order_release);
                            auto_winding_active.store(true, std::memory_order_release);
                                disp_switch_screen(SCR_AUTO_WINDING);
                            }
                            else // Пауза / Продолжение
                            {
                                bool paused = auto_winding_paused.load(std::memory_order_relaxed);
                                auto_winding_paused.store(!paused, std::memory_order_release);
                                LOG_I(TAG, paused ? "Winding continued" : "Winding paused by opeator");
                            }
                        }
                        else if(active_screen == SCR_AUTO_TURNS)
                        {
                            if(auto_turns_spinbox != nullptr)
                            {
                                uint32_t val = static_cast<uint32_t>(lv_spinbox_get_value(auto_turns_spinbox));
                                auto_turns = val;
                                coil_turns = val;

                                parameter_editing = false;
                                auto_turns_spinbox = nullptr;
                                came_from_turns_screen = true;

                                auto_bar_value.store(0, std::memory_order_release);
                                auto_winding_paused.store(false, std::memory_order_release);
                                auto_winding_active.store(true, std::memory_order_release);
                                disp_switch_screen(SCR_AUTO_WINDING);
                            } 
                            else LOG_E(TAG, "auto_turns_spinbox == nullptr");
                        }
                    }
                }
                // Очищаем весь аппаратный мусор, настрелянный дребезгом в EXTI и NVIC за время сна
                EXTI->PR = EXTI_PR_PR10;
                NVIC_ClearPendingIRQ(EXTI15_10_IRQn);
            }
            
            if(ulSwitchNotifiedValue & SW_LIMIT)
            {
                vTaskDelay(pdMS_TO_TICKS(15));

                bool current_physical_state = !(GPIOB->IDR & GPIO_IDR_IDR_1);

                if(current_physical_state != last_stable_limit_state){
                    last_stable_limit_state = current_physical_state;
                    if(current_physical_state){
                        LOG_I("Limit", "Was pressed");
                        sw_limit_active = true;
                        if(xZeroSearchTaskHandle != nullptr){
                        xTaskNotify(xZeroSearchTaskHandle, SW_LIMIT_PRESSED, eSetBits); // Уведомляем задачу поиска нуля о нажатии на концевик
                        }
                    } else {
                        LOG_I("Limit", "Was released");
                        sw_limit_active = false;
                        if(xZeroSearchTaskHandle != nullptr){ 
                        xTaskNotify(xZeroSearchTaskHandle, SW_LIMIT_RELEASED, eSetBits); // Уведомляем задачу поиска нуля о съезде с концевика
                        }
                    }  
                } 
                EXTI->PR = EXTI_PR_PR1;
                NVIC_ClearPendingIRQ(EXTI1_IRQn); 
            }
        }             
        TickType_t xNow = xTaskGetTickCount();
        if(sw_start_active && ((xNow - xLastClickTickEnter) > xHoldDelay)) {
            sw_start_active = false;
        }
        if(sw_limit_active && ((xNow - xLastClickTickBack) > xHoldDelay)) {
            sw_limit_active = false;
        }
    }
}

void init_switch() // PB1 -- концевик, PB10 -- кнопка старт
{
    GPIOB->OSPEEDR |= (0b11U << GPIO_OSPEEDR_OSPEED10_Pos) | (0b11U << GPIO_OSPEEDR_OSPEED1_Pos); // Fast speed
    GPIOB->PUPDR |= (0b01U << GPIO_PUPDR_PUPD10_Pos) | (0b01U << GPIO_PUPDR_PUPD1_Pos); // Pull-up

    SYSCFG->EXTICR[0] |= SYSCFG_EXTICR1_EXTI1_PB;
    SYSCFG->EXTICR[2] |= SYSCFG_EXTICR3_EXTI10_PB; 
    
    EXTI->FTSR |= EXTI_FTSR_TR1 | EXTI_FTSR_TR10; // Falling trigger
    EXTI->RTSR |= EXTI_RTSR_TR1; // Rising trigger

    EXTI->IMR |= EXTI_IMR_IM1 | EXTI_IMR_IM10; // Interrupt enable 

    NVIC_SetPriority (EXTI1_IRQn, 6); 
    NVIC_SetPriority (EXTI15_10_IRQn, 6);
    NVIC_EnableIRQ(EXTI1_IRQn);
    NVIC_EnableIRQ(EXTI15_10_IRQn);

    xTaskCreate(vSwitchTask, "Switch task", 512, NULL, tskIDLE_PRIORITY + 2, &xSwitchTaskHandle);
}

extern "C" {
    void EXTI1_IRQHandler(){ // Концевик
        EXTI->PR |= EXTI_PR_PR1;
        BaseType_t xHigherPriorityTaskWoken = pdFALSE;
        if(xSwitchTaskHandle != nullptr)
        {
            xTaskNotifyFromISR(xSwitchTaskHandle, SW_LIMIT, eSetBits, &xHigherPriorityTaskWoken); // Если отпущен
            portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
        }
    }
}


extern "C" {
    void EXTI15_10_IRQHandler(){ // Кнопка старт
        EXTI->PR |= EXTI_PR_PR10;
        BaseType_t xHigherPriorityTaskWoken = pdFALSE;
        if(xSwitchTaskHandle != nullptr)
        {
            xTaskNotifyFromISR(xSwitchTaskHandle, SW_START, eSetBits, &xHigherPriorityTaskWoken);
            portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
        }
    }
}