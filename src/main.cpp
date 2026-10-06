#include "main.hpp"


// Реализация FreeRTOS хуков (заглушки)
#ifdef __cplusplus
extern "C" {
#endif

coefficients_t coef{};

void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName)
{
    (void)xTask;
    (void)pcTaskName;
    // Включаем все светодиоды при ошибке
    //LED_ON();
    while(1); // Зависаем
}

void vApplicationMallocFailedHook(void)
{
    // Включаем все светодиоды при ошибке памяти
    //LED_ON();
    while(1); // Зависаем
}

void vApplicationIdleHook(void)
{
    // Пустая заглушка
}

// Функция для получения памяти для idle задачи
void vApplicationGetIdleTaskMemory(StaticTask_t **ppxIdleTaskTCBBuffer, 
                                   StackType_t **ppxIdleTaskStackBuffer, 
                                   uint32_t *pulIdleTaskStackSize)
{
    // Статический буфер для TCB idle задачи
    static StaticTask_t xIdleTaskTCB;
    // Статический буфер для стека idle задачи
    static StackType_t uxIdleTaskStack[configMINIMAL_STACK_SIZE];
    
    *ppxIdleTaskTCBBuffer = &xIdleTaskTCB;
    *ppxIdleTaskStackBuffer = uxIdleTaskStack;
    *pulIdleTaskStackSize = configMINIMAL_STACK_SIZE;
}

// Функция для получения памяти для timer задачи (если таймеры не используются, можно не добавлять)
#if configUSE_TIMERS == 1
void vApplicationGetTimerTaskMemory(StaticTask_t **ppxTimerTaskTCBBuffer, 
                                    StackType_t **ppxTimerTaskStackBuffer, 
                                    uint32_t *pulTimerTaskStackSize)
{
    // Статический буфер для TCB timer задачи
    static StaticTask_t xTimerTaskTCB;
    // Статический буфер для стека timer задачи
    static StackType_t uxTimerTaskStack[configTIMER_TASK_STACK_DEPTH];
    
    *ppxTimerTaskTCBBuffer = &xTimerTaskTCB;
    *ppxTimerTaskStackBuffer = uxTimerTaskStack;
    *pulTimerTaskStackSize = configTIMER_TASK_STACK_DEPTH;
}
#endif

#ifdef __cplusplus
}
#endif


void delay_ms(uint32_t ms) {
    for (volatile uint32_t i = 0; i < ms; i++) {
        for (volatile uint32_t j = 0; j < 3600; j++) {
            __NOP();
        }
    }
}


extern "C" uint32_t my_tick_get_cb(void) {
    return xTaskGetTickCount() * portTICK_PERIOD_MS;
}


typedef enum {
    CMD_CHANGE_LED_SPEED = 1,
    // ваши другие команды...
} menu_cmd_t;



void vLedTask(void *pvParameters)
{
    (void)pvParameters;
    while(1)
    {
        LED_TOGGLE();
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}


// Главная функция
extern "C" int main(void)
{
    // Инициализация железа
    INIT();

    spi_dma_semaphore = xSemaphoreCreateBinary();
    
    xTaskCreate(vDisplayTask, "DisplayTask", 8192, nullptr, tskIDLE_PRIORITY + 2, NULL);
    xTaskCreate(vLedTask, "LED", 128, NULL, tskIDLE_PRIORITY + 1, NULL);
    xTaskCreate(vInputTask, "InputTask", 512, NULL, tskIDLE_PRIORITY + 2, &xInputTaskHandle);
    xTaskCreate(vCoordTestTask, "CoordTask", 512, NULL, tskIDLE_PRIORITY + 1, NULL);

    vTaskStartScheduler();

    while(1)
    {  
        LED_OFF();
        for(uint32_t i = 0; i < 999999; i++);
        LED_ON();
        for(uint32_t i = 0; i < 999999; i++);
    }
    
    return 0;
}
