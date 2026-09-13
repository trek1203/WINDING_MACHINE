#pragma once
#include "main.hpp"

// Chip Select (CS)
#define CS_ACTIVE()   (GPIOA->BSRR = GPIO_BSRR_BR3) // 0
#define CS_IDLE()     (GPIOA->BSRR = GPIO_BSRR_BS3) // 1

// Data/Command (DC)
#define DC_COMMAND()  (GPIOA->BSRR = GPIO_BSRR_BR4) // 0 — cmd
#define DC_DATA()     (GPIOA->BSRR = GPIO_BSRR_BS4) // 1 — data

// Reset (RST)
#define LCD_RST()     (GPIOB->BSRR = GPIO_BSRR_BR0) // 0 — rst
#define LCD_NRST()    (GPIOB->BSRR = GPIO_BSRR_BS0) // 1 — work

void lcd_begin_transaction();
void lcd_end_transaction();
void lcd_set_address_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1);

void lcd_send_dma(uint8_t *data, uint16_t len);
void lcd_fill_screen(uint16_t color);
void lcd_init(void);



