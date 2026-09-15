#include "driver_joystick.hpp"

#define JOYSTICK_SW_ENTER (1U << 0)
#define JOYSTICK_SW_BACK (1U << 1)

volatile uint16_t joystick_adc_buf[2] = { 0 };
TaskHandle_t xInputTaskHandle = NULL;

extern "C" {
    void EXTI2_IRQHandler(){
        EXTI->PR |= EXTI_PR_PR2;
        BaseType_t xHigherPriorityTaskWoken = pdFALSE;
        if(xInputTaskHandle != NULL)
        {
            xTaskNotifyFromISR(xInputTaskHandle, JOYSTICK_SW_ENTER, eSetBits, &xHigherPriorityTaskWoken);
            portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
        }
    }
}


extern "C" {
    void EXTI9_5_IRQHandler(){
        EXTI->PR |= EXTI_PR_PR6;
        BaseType_t xHigherPriorityTaskWoken = pdFALSE;
        if(xInputTaskHandle != NULL)
        {
            xTaskNotifyFromISR(xInputTaskHandle, JOYSTICK_SW_BACK, eSetBits, &xHigherPriorityTaskWoken);
            portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
        }
    }
}

void vInputTask(void *pvParameters)
{
    (void)pvParameters;
    xInputTaskHandle = xTaskGetCurrentTaskHandle();

    uint32_t ulInputNotifiedValue = 0;
    TickType_t xLastClickTickEnter = 0;
    TickType_t xLastClickTickBack = 0;
    const TickType_t xDebounceDelay = pdMS_TO_TICKS(250);

    while(1)
    {
        if(xTaskNotifyWait(0, ULONG_MAX, &ulInputNotifiedValue, portMAX_DELAY) == pdTRUE)
        {
            TickType_t xCurrentTick = xTaskGetTickCount();

            if(ulInputNotifiedValue & JOYSTICK_SW_ENTER)
            {
                if((xCurrentTick - xLastClickTickEnter) > xDebounceDelay)
                {
                    if (led_x != nullptr) {
                        LED_TOGGLE();
                    }
                    xLastClickTickEnter = xCurrentTick;
                }
            }
            if(ulInputNotifiedValue & JOYSTICK_SW_BACK)
            {
                if((xCurrentTick - xLastClickTickBack) > xDebounceDelay)
                {
                    if (led_y != nullptr) {
                        LED_TOGGLE();
                    }
                    xLastClickTickBack = xCurrentTick;
                }
            }
        }
    }
}

