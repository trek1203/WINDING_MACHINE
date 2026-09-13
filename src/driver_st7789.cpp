#include "driver_st7789.hpp"

void lcd_begin_transaction() {
    CS_ACTIVE();
}

void lcd_end_transaction() {
    while(!(SPI1->SR & SPI_SR_TXE));
    while (SPI1->SR & SPI_SR_BSY);
    CS_IDLE();
}

static void lcd_cmd_no_cs(uint8_t cmd) {
    DC_COMMAND();
    SPI_send(cmd);
}

static void lcd_data_no_cs(uint8_t data) {
    DC_DATA();
    SPI_send(data);
}

[[maybe_unused]] static void lcd_cmd(uint8_t cmd) {
    lcd_begin_transaction();
    lcd_cmd_no_cs(cmd);
    lcd_end_transaction();
}

[[maybe_unused]] static void lcd_data(uint8_t data) {
    lcd_begin_transaction();
    lcd_data_no_cs(data);
    lcd_end_transaction();
}

void lcd_send_dma(uint8_t *data, uint16_t len)
{
    DMA2_Stream5->CR &= ~DMA_SxCR_EN;
    while(DMA2_Stream5->CR & DMA_SxCR_EN);
    DMA2->HIFCR |= DMA_HIFCR_CTCIF5 | DMA_HIFCR_CTEIF5;
    xSemaphoreTake(spi_dma_semaphore, 0);

    DMA2_Stream5->M0AR = reinterpret_cast<uint32_t>(data);
    DMA2_Stream5->NDTR = len;

    DMA2_Stream5->CR |= DMA_SxCR_EN;

    if(xSemaphoreTake(spi_dma_semaphore, portMAX_DELAY) == pdTRUE)
    {
        while(SPI1->SR & SPI_SR_BSY);
    }
}

void lcd_set_address_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1)
{
    x0 += 82; x1 += 82;
    y0 += 18; y1 += 18;

    lcd_cmd_no_cs(0x2A); // Column Address Set (X)
    lcd_data_no_cs(static_cast<uint8_t>(x0 >> 8));
    lcd_data_no_cs(static_cast<uint8_t>(x0 & 0xFF));
    lcd_data_no_cs(static_cast<uint8_t>(x1 >> 8));
    lcd_data_no_cs(static_cast<uint8_t>(x1 & 0xFF));

    lcd_cmd_no_cs(0x2B); // Row Address Set (Y)
    lcd_data_no_cs(static_cast<uint8_t>(y0 >> 8));
    lcd_data_no_cs(static_cast<uint8_t>(y0 & 0xFF));
    lcd_data_no_cs(static_cast<uint8_t>(y1 >> 8));
    lcd_data_no_cs(static_cast<uint8_t>(y1 & 0xFF));

    lcd_cmd_no_cs(0x2C); // Memory Write
}

void lcd_fill_screen(uint16_t color)
{
    lcd_begin_transaction();
    lcd_set_address_window(0, 0, 75, 283);
    DC_DATA();
    
    uint8_t hi = static_cast<uint8_t>(color >> 8);
    uint8_t lo = static_cast<uint8_t>(color & 0xFF);

    for(uint32_t i = 0; i < (76 * 284); i++)
    {
        SPI_send(hi);
        SPI_send(lo);
    }
    lcd_end_transaction();
}

void lcd_init(void)
{
    if (spi_dma_semaphore == nullptr) {
        spi_dma_semaphore = xSemaphoreCreateBinary();
    }

    LCD_RST(); // PB0 = 0
    vTaskDelay(pdMS_TO_TICKS(50));
    LCD_NRST();   // PB0 = 1
    vTaskDelay(pdMS_TO_TICKS(120));

    lcd_begin_transaction();

    lcd_cmd_no_cs(0x11); // Sleep Out
    vTaskDelay(pdMS_TO_TICKS(120));

    lcd_cmd_no_cs(0x3A); // Interface Pixel Format
    lcd_data_no_cs(0x55); // 16-bit/pixel (RGB565)

    lcd_cmd_no_cs(0x36); // Memory Data Access Control
    lcd_data_no_cs(0x00); 
    
    lcd_cmd_no_cs(0x20); // Display Inversion Off

    lcd_cmd_no_cs(0x29); // Display On
    vTaskDelay(pdMS_TO_TICKS(20));

    lcd_end_transaction();

    lcd_fill_screen(0xF800); // Red
    vTaskDelay(pdMS_TO_TICKS(500));
    lcd_fill_screen(0x07E0); // Green
    vTaskDelay(pdMS_TO_TICKS(500));
    lcd_fill_screen(0x001F); // Blue
    vTaskDelay(pdMS_TO_TICKS(500));
}

