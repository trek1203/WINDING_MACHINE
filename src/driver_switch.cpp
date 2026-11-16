#include "driver_switch.hpp"

static const char *TAG = "SWITCH";

std::atomic<bool> start_button_pressed_flag{false};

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

                if ((GPIOB->IDR & GPIO_IDR_IDR_10) == 0U)
                {
                    if((xCurrentTick - xLastClickTickEnter) > xDebounceDelay)
                    {
                        LOG_I("START", "Was pressed");
                        sw_start_active = true;
                        xLastClickTickEnter = xTaskGetTickCount(); 

                        if(active_screen == SCR_HOME && xZeroSearchTaskHandle == nullptr){
                            xTaskCreate(vZeroSearchTask, "ZeroTask", 256, NULL, tskIDLE_PRIORITY + 5, &xZeroSearchTaskHandle);
                        }
                        else if(active_screen == SCR_AUTO || active_screen == SCR_AUTO_TURNS){ // Если в режиме авто нажали ENTER запускаем намотку
                            start_button_pressed_flag.store(true, std::memory_order_release);
                        }
                        else if(active_screen == SCR_AUTO_WINDING){
                            const uint8_t current_progress = auto_bar_value.load(std::memory_order_relaxed);
                            const bool is_running = auto_winding_active.load(std::memory_order_acquire);
                            if(current_progress >= 100 && !is_running && xAutoWindingTaskHandle == nullptr)
                            { 
                                // Намотка завершена — просим vDisplayTask перезапустить экран и намотку
                                start_button_pressed_flag.store(true, std::memory_order_release);
                            }
                            else if(is_running && current_progress < 100U)// Пауза / Продолжение
                            {
                                const bool paused = auto_winding_paused.load(std::memory_order_relaxed);
                                auto_winding_paused.store(!paused, std::memory_order_release);
                                LOG_I(TAG, paused ? "Winding continued" : "Winding paused by operator");
                            }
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