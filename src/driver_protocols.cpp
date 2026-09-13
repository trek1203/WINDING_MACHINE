#include "dirver_protocols.hpp"

SemaphoreHandle_t spi_dma_semaphore = nullptr;


void SPI_send(uint8_t data)
{
    *(volatile uint8_t*)&SPI1->DR = data; 
    while(!(SPI1->SR & SPI_SR_TXE));
}