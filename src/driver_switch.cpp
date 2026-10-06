#include "driver_switch.hpp"

TaskHandle_t xSwitchTaskHandle = NULL;

#define SW_START (1U << 0)
#define SW_LIMIT (1U << 1)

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

    while(1)
    {
        if(xTaskNotifyWait(0, ULONG_MAX, &ulSwitchNotifiedValue, pdMS_TO_TICKS(10)) == pdTRUE)
        {
            TickType_t xCurrentTick = xTaskGetTickCount();

            if(ulSwitchNotifiedValue & SW_START)
            {
                if((xCurrentTick - xLastClickTickEnter) > xDebounceDelay)
                {
                    LOG_I("START", "Was pressed");
                    sw_start_active = true;
                    xLastClickTickEnter = xCurrentTick;
                }
            }
            if(ulSwitchNotifiedValue & SW_LIMIT)
            {
                if((xCurrentTick - xLastClickTickBack) > xDebounceDelay)
                {
                    LOG_I("Limit", "Was pressed");
                    sw_limit_active = true;
                    xLastClickTickBack = xCurrentTick;
                }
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
        if(xSwitchTaskHandle != NULL)
        {
            xTaskNotifyFromISR(xSwitchTaskHandle, SW_LIMIT, eSetBits, &xHigherPriorityTaskWoken);
            void coord_reset_to_zero_x();
            portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
        }
    }
}


extern "C" {
    void EXTI15_10_IRQHandler(){ // Кнопка старт
        EXTI->PR |= EXTI_PR_PR10;
        BaseType_t xHigherPriorityTaskWoken = pdFALSE;
        if(xSwitchTaskHandle != NULL)
        {
            xTaskNotifyFromISR(xSwitchTaskHandle, SW_START, eSetBits, &xHigherPriorityTaskWoken);
            portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
        }
    }
}