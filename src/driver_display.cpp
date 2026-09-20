#include "driver_display.hpp"

static constexpr uint32_t LV_BUF_SIZE = 284 * 10;
static uint16_t lv_draw_buf[LV_BUF_SIZE];
[[maybe_unused]] static uint16_t dma_line_buf[284];

lv_group_t *widget_group = nullptr;

namespace {
[[maybe_unused]] void my_flush_cb_dma(lv_display_t * display, const lv_area_t * area, uint8_t * px_map);
[[maybe_unused]] void my_flush_cb_cpu(lv_display_t * display, const lv_area_t * area, uint8_t * px_map);
static void joystick_read_cb(lv_indev_t * indev, lv_indev_data_t * data);
} 

void disp_init()
{
    lv_init();
    lcd_init();

    lv_display_t *display = lv_display_create(76, 284);
    if(display == nullptr) return;
    lv_display_set_rotation(display, LV_DISPLAY_ROTATION_90);
    
    //lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565_SWAPPED);
    lv_display_set_buffers(display, lv_draw_buf, nullptr, sizeof(lv_draw_buf), LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, my_flush_cb_dma);

    // Widget Group
    widget_group = lv_group_create();
    lv_group_set_default(widget_group);

    // Input devices
    lv_indev_t *joystick_indev = lv_indev_create();
    lv_indev_set_type(joystick_indev, LV_INDEV_TYPE_KEYPAD);
    lv_indev_set_read_cb(joystick_indev, joystick_read_cb);
    lv_indev_set_group(joystick_indev, widget_group);
}

void vDisplayTask(void *pvParameters) {
    (void)pvParameters;

    disp_init();
    display_main_ui();
  
    

    TickType_t xLastWakeTime = xTaskGetTickCount();
    static constexpr uint32_t LVGL_TICK_MS = 5;     
    
    while(1) {
        lv_tick_inc(LVGL_TICK_MS);
        lv_timer_handler();
        vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(LVGL_TICK_MS));
    }
}

 namespace {

    [[maybe_unused]] void my_flush_cb_dma(lv_display_t * display, const lv_area_t * area, uint8_t * px_map)
    {
        uint16_t * buf16 = reinterpret_cast<uint16_t *>(px_map); 
        int32_t x, y;

        int32_t width = area->x2 - area->x1 + 1;

        lcd_begin_transaction();

        for(y = area->y1; y <= area->y2; y++) {

            // 1. Собираем строку в dma_line_buf
            uint16_t * line_ptr = buf16 + (y - area->y1) * width + (width - 1);
            for(x = 0; x < width; x++) {
                // Переворачиваем байты (Big-Endian) прямо во время сборки строки,
                // чтобы картинка не была синей/инвертированной по цвету
                uint16_t color = *line_ptr;
                dma_line_buf[x] = static_cast<uint16_t>((color << 8) | (color >> 8));
                line_ptr--;
            }

            // Пересчитываем координаты под физическую портретную разметку матрицы ST7789P3
            uint16_t phys_x = static_cast<uint16_t>(y);
            uint16_t phys_y_start = static_cast<uint16_t>(283 - area->x2);
            uint16_t phys_y_end   = static_cast<uint16_t>(283 - area->x1);

            lcd_set_address_window(phys_x, phys_y_start, phys_x, phys_y_end);

            // Ждем окончания выдачи команд координат в SPI перед стартом DMA конвейера
            while(!(SPI1->SR & SPI_SR_TXE));
            while (SPI1->SR & SPI_SR_BSY);
            DC_DATA();

            // Считаем размер посылки в байтах (1 пиксель = 2 байта)
            uint16_t bytes_to_send = static_cast<uint16_t>(width * 2);

            // Запускаем твой аппаратный DMA со сбросом семафора FreeRTOS
            DC_DATA();
            lcd_send_dma(reinterpret_cast<uint8_t*>(dma_line_buf), bytes_to_send);

        }
        CS_IDLE();
        // Уведомляем движок LVGL, что текущий кадр полностью сброшен на экран
        lv_display_flush_ready(display);
    }

    // Простой коллбэк без дма. Долгий но надежный, немного переработанный из примеров lvgl
    [[maybe_unused]] void my_flush_cb_cpu(lv_display_t * display, const lv_area_t * area, uint8_t * px_map)
    {
        uint16_t * buf16 = reinterpret_cast<uint16_t *>(px_map); 
        int32_t x = 0; 
        int32_t y = 0;

        lcd_begin_transaction();

        for(y = area->y1; y <= area->y2; y++) {

                // Базовый разворот осей под физическую матрицу
                uint16_t phys_x = static_cast<uint16_t>(y);

                // ЗЕРКАЛИРОВАНИЕ ПО X:
                // Чтобы буквы перестали быть отраженными, мы разворачиваем координату X
                // относительно текущих границ обновляемой области LVGL.
                uint16_t phys_y = static_cast<uint16_t>(area->x2 + area->x1 - x);

                // Шлем строго в окно размером в 1 пиксель по исправленным координатам
                lcd_set_address_window(phys_x, phys_y, phys_x, phys_y);

                DC_DATA();

                uint16_t color = *buf16;

                SPI_send(static_cast<uint8_t>(color >> 8));
                SPI_send(static_cast<uint8_t>(color & 0xFF));

                buf16++;
        }
        lcd_end_transaction();
        lv_display_flush_ready(display);
    }

    static void joystick_read_cb(lv_indev_t * indev, lv_indev_data_t * data){
        (void)indev;

        if(joystick_button_enter_active){
            data->state = LV_INDEV_STATE_PRESSED;
            data->key = LV_KEY_ENTER;
            return;
        } else if (joystick_button_back_active) {
            data->state = LV_INDEV_STATE_PRESSED;
            data->key = LV_KEY_ESC;
            return;
        }

        JoystikDir x_dir = read_joystick_x_dir();
        JoystikDir y_dir = read_joystick_y_dir();

        if(x_dir == JOY_LEFT){
            data->state = LV_INDEV_STATE_PRESSED;
            data->key = LV_KEY_LEFT;
        }
        else if(x_dir == JOY_RIGHT){
            data->state = LV_INDEV_STATE_PRESSED;
            data->key = LV_KEY_RIGHT;
        }
        else if(y_dir == JOY_UP){
            data->state = LV_INDEV_STATE_PRESSED;
            data->key = LV_KEY_PREV;
        }
        else if(y_dir == JOY_DOWN){
            data->state = LV_INDEV_STATE_PRESSED;
            data->key = LV_KEY_NEXT;
        }
        else {
            data->state = LV_INDEV_STATE_RELEASED;
        }
    }

}

