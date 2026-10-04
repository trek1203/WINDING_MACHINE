#include "core_log.hpp"

#if (CURRENT_LOG_LEVEL > LOG_LEVEL_NONE)

constexpr uint32_t LOG_BUFFER_SIZE = 1024;
static char log_tx_buffer[LOG_BUFFER_SIZE];
static uint32_t head = 0;
static uint32_t tail = 0;
static bool dma_busy = false;

static SemaphoreHandle_t log_mutex = nullptr;
static StaticSemaphore_t log_mutex_buffer;

void init_LOG()
{
    log_mutex = xSemaphoreCreateMutexStatic(&log_mutex_buffer);

    // GPIO PA9 (TX)
    GPIOA->MODER   &= ~(GPIO_MODER_MODER9);
    GPIOA->MODER   |=  (GPIO_MODER_MODER9_1); // AF mode
    GPIOA->OSPEEDR |=  (0b11U << GPIO_OSPEEDR_OSPEED9_Pos); // High speed
    GPIOA->AFR[1]  &= ~(0x0F << (4 * (9 - 8)));
    GPIOA->AFR[1]  |=  (0x07 << (4 * (9 - 8))); // AF7 = USART1

    // USART
    USART1->BRR = 868; // 100Mhz / baud
    USART1->CR1 |= USART_CR1_UE | USART_CR1_TE;
    USART1->CR3 |= USART_CR3_DMAT; // Разрешить передачу по DMA

    // DMA2 Stream7
    DMA2_Stream7->CR &= ~DMA_SxCR_EN;
    while(DMA2_Stream7->CR & DMA_SxCR_EN);

    DMA2_Stream7->PAR = reinterpret_cast<uint32_t>(&(USART1->DR));
    DMA2_Stream7->CR |= (0b100U << DMA_SxCR_CHSEL_Pos); // Channel 4
    DMA2_Stream7->CR |= DMA_SxCR_MINC; // Increment
    DMA2_Stream7->CR |= (0b01U << DMA_SxCR_DIR_Pos); // Memory->Preiph
    DMA2_Stream7->CR |= (DMA_SxCR_TCIE);

    NVIC_SetPriority(DMA2_Stream7_IRQn, configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY + 1);
    NVIC_EnableIRQ(DMA2_Stream7_IRQn);
}

static void log_start_dma_unsafe() // Запуск очередной фоновой DMA-сессии
{ 
    if(dma_busy || head == tail) return;
    dma_busy = true;
    uint32_t size = 0;

    if(head > tail){
        size = head - tail;
    } else {
        size = LOG_BUFFER_SIZE - tail; // Передаем до конца буффера 
    }

    DMA2_Stream7->M0AR = reinterpret_cast<uint32_t>(&log_tx_buffer[tail]);
    DMA2_Stream7->NDTR = size;

    tail = (tail + size) % LOG_BUFFER_SIZE;
    
    DMA2->HIFCR = DMA_HIFCR_CTCIF7 | DMA_HIFCR_CHTIF7 | DMA_HIFCR_CTEIF7 | DMA_HIFCR_CDMEIF7 | DMA_HIFCR_CFEIF7; // Очистка флагов
    DMA2_Stream7->CR |= DMA_SxCR_EN; 
}

void log_write(const char* color, const char* level, const char* tag, const char* format, ...) 
{
    if (log_mutex == nullptr || xSemaphoreTake(log_mutex, pdMS_TO_TICKS(5)) != pdTRUE) {
        return; // Защита от зависания: если буфер заблокирован, пропускаем лог во имя стабильности ШИМ
    }

    uint32_t timestamp = xTaskGetTickCount();

    char header_buf[64];
    int header_len = snprintf(header_buf, sizeof(header_buf), "%s[%lu] %s (%s): ", color, timestamp, level, tag);

    auto copy_to_ring = [](const char* src, int len) {
        for (int i = 0; i < len; ++i) {
            uint32_t next_head = (head + 1) % LOG_BUFFER_SIZE;
            if (next_head == tail) break; // Буфер полон — отбрасываем остаток лога
            log_tx_buffer[head] = src[i];
            head = next_head;
        }
    };

    if (header_len > 0) copy_to_ring(header_buf, header_len);

    // Форматируем основное сообщение
    char payload_buf[128];
    va_list args;
    va_start(args, format);
    int payload_len = vsnprintf(payload_buf, sizeof(payload_buf), format, args);
    va_end(args);

    if (payload_len > 0) copy_to_ring(payload_buf, payload_len);

    // Добавляем перевод строки и сброс цвета
    int footer_len = snprintf(header_buf, sizeof(header_buf), "%s\r\n", LOG_COLOR_RST);
    if (footer_len > 0) copy_to_ring(header_buf, footer_len);

    // Толкаем DMA на отправку накопившихся данных
    log_start_dma_unsafe();

    xSemaphoreGive(log_mutex);
}

extern "C" void DMA2_Stream7_IRQHandler() {
    if (DMA2->HISR & DMA_HISR_TCIF7) {
        DMA2->HIFCR = DMA_HIFCR_CTCIF7; // Сброс флага прерывания
        
        DMA2_Stream7->CR &= ~DMA_SxCR_EN;
        dma_busy = false;

        // Если в буфере за время отправки появились новые данные — запускаем следующий кусок
        log_start_dma_unsafe();
    }
}

#else
void init_LOG() {}
#endif