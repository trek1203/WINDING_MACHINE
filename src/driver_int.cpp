#include "driver_int.hpp"

extern "C" {
    void DMA2_Stream5_IRQHandler()
    {
        if(DMA2->HISR & DMA_HISR_TCIF5)
        {
            DMA2->HIFCR |= DMA_HIFCR_CTCIF5 | DMA_HIFCR_CTEIF5;
            BaseType_t xHigherPriorityTaskWoken = pdFALSE;
            xSemaphoreGiveFromISR(spi_dma_semaphore, &xHigherPriorityTaskWoken);
            portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
        }
    }
}