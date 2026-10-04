#include "driver_joystick.hpp"

#define JOYSTICK_SW_ENTER (1U << 0)
#define JOYSTICK_SW_BACK (1U << 1)

volatile uint16_t joystick_adc_buf[2] = { 0 };
volatile bool joystick_button_enter_active = false;
volatile bool joystick_button_back_active = false;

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
    const TickType_t xHoldDelay = pdMS_TO_TICKS(50); 

    while(1)
    {
        if(xTaskNotifyWait(0, ULONG_MAX, &ulInputNotifiedValue, pdMS_TO_TICKS(10)) == pdTRUE)
        {
            TickType_t xCurrentTick = xTaskGetTickCount();

            if(ulInputNotifiedValue & JOYSTICK_SW_ENTER)
            {
                if((xCurrentTick - xLastClickTickEnter) > xDebounceDelay)
                {
                    joystick_button_enter_active = true;
                    xLastClickTickEnter = xCurrentTick;
                }
            }
            if(ulInputNotifiedValue & JOYSTICK_SW_BACK)
            {
                if((xCurrentTick - xLastClickTickBack) > xDebounceDelay)
                {
                    joystick_button_back_active = true;
                    xLastClickTickBack = xCurrentTick;
                }
            }
        }
        TickType_t xNow = xTaskGetTickCount();
        if(joystick_button_enter_active && ((xNow - xLastClickTickEnter) > xHoldDelay)) {
            joystick_button_enter_active = false;
        }
        if(joystick_button_back_active && ((xNow - xLastClickTickBack) > xHoldDelay)) {
            joystick_button_back_active = false;
        }
    }
}



JoystikDir read_joystick_x_dir(){
    uint16_t DEAD_ZONE = 250;
    uint16_t CENTER = 2048;
    uint16_t x_val = joystick_adc_buf[0];

    if((CENTER - DEAD_ZONE) > x_val) return JOY_RIGHT;
    if((CENTER + DEAD_ZONE) < x_val) return JOY_LEFT;
    return JOY_CENTER;
}

JoystikDir read_joystick_sp_dir(){
    const uint16_t DEAD_ZONE = 250;
    const uint16_t CENTER = 2048;
    uint16_t sp_val = joystick_adc_buf[1];

    if((CENTER - DEAD_ZONE) > sp_val) return JOY_UP;
    if((CENTER + DEAD_ZONE) < sp_val) return JOY_DOWN;
    return JOY_CENTER;
}

uint16_t joystick_read_x(){
    return joystick_adc_buf[1];
}

uint16_t joystick_read_sp(){
    return joystick_adc_buf[0];
}

uint32_t joystick_read_hz_x(const coefficients_t &cfg){
    uint32_t x_adc = joystick_read_x();
    const uint16_t DEAD_ZONE = 250;
    const uint16_t CENTER = 2048;
    const uint32_t MAX_DEFLECTION = CENTER - DEAD_ZONE;

    uint32_t delta_hz = cfg.motor_x_freq_manu_max - cfg.motor_x_freq_manu_min;
    uint32_t current_deflection = 0;

    if(x_adc > (CENTER + DEAD_ZONE)){ // Джойстик отколен вправо
        current_deflection = x_adc - (CENTER + DEAD_ZONE);
    }
    else if (x_adc < (CENTER - DEAD_ZONE)){
        current_deflection = (CENTER - DEAD_ZONE) - x_adc;
    }
    else return 0;

    if(current_deflection > MAX_DEFLECTION){
        current_deflection = MAX_DEFLECTION;
    }

    // Формула линейной интерполяции на целых числах:
    // Hz = MinHz + (CurrentDeflection * (MaxHz - MinHz)) / MaxDeflection
    // Сначала строго умножаем, затем делим, чтобы не потерять точность из-за округления!
    uint32_t calculated_hz = cfg.motor_x_freq_manu_min + 
        ((current_deflection * delta_hz) / MAX_DEFLECTION);

    return calculated_hz;
}

uint32_t joystick_read_hz_sp(const coefficients_t &cfg){
    uint32_t sp_adc = joystick_read_sp();
    const uint16_t DEAD_ZONE = 250;
    const uint16_t CENTER = 2048;
    const uint32_t MAX_DEFLECTION = CENTER - DEAD_ZONE;

    uint32_t delta_hz = cfg.motor_sp_freq_manu_max - cfg.motor_sp_freq_manu_min;
    uint32_t current_deflection = 0;

    if(sp_adc > (CENTER + DEAD_ZONE)){ // Джойстик отколен вправо
        current_deflection = sp_adc - (CENTER + DEAD_ZONE);
    }
    else if (sp_adc < (CENTER - DEAD_ZONE)){
        current_deflection = (CENTER - DEAD_ZONE) - sp_adc;
    }
    else return 0;

    if(current_deflection > MAX_DEFLECTION){
        current_deflection = MAX_DEFLECTION;
    }

    // Формула линейной интерполяции на целых числах:
    // Hz = MinHz + (CurrentDeflection * (MaxHz - MinHz)) / MaxDeflection
    // Сначала строго умножаем, затем делим, чтобы не потерять точность из-за округления!
    uint32_t calculated_hz = cfg.motor_sp_freq_manu_min + 
        ((current_deflection * delta_hz) / MAX_DEFLECTION);

    return calculated_hz;
}