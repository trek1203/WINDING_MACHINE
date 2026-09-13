#pragma once
#include "main.hpp"

extern SemaphoreHandle_t spi_dma_semaphore;

void SPI_send(uint8_t data);