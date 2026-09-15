#include "driver_display.hpp"

lv_obj_t * adc_value_label_x;
lv_obj_t * adc_value_label_y;

lv_obj_t * led_x = nullptr;
lv_obj_t * led_y = nullptr;

static void adc_monitor_timer_cb_x(lv_timer_t * timer)
{
    (void)timer;
    // Защита от дурака: если виджет еще не создан — ничего не делаем
    if(adc_value_label_x == NULL) return;

    // Читаем текущее значение X из буфера АЦП
    uint16_t current_x = joystick_adc_buf[0]; 

    // Обновляем текст на экране. LVGL сам выделит память под строку
    // и перерисует только эту область дисплея
    lv_label_set_text_fmt(adc_value_label_x, "X: %d", current_x);
}
static void adc_monitor_timer_cb_y(lv_timer_t * timer)
{
    (void)timer;
    // Защита от дурака: если виджет еще не создан — ничего не делаем
    if(adc_value_label_y == NULL) return;

    // Читаем текущее значение X из буфера АЦП
    uint16_t current_y = joystick_adc_buf[1]; 

    // Обновляем текст на экране. LVGL сам выделит память под строку
    // и перерисует только эту область дисплея
    lv_label_set_text_fmt(adc_value_label_y, "Y: %d", current_y);
}

void display_main_ui(){
    // 1. Создаем экран или берем активный
    lv_obj_t * scr = lv_scr_act();

    // 2. Создаем виджет текста (Label)
    adc_value_label_x = lv_label_create(scr);
    lv_obj_align(adc_value_label_x, LV_ALIGN_TOP_MID, 0, 0); // Центрируем
    lv_obj_set_style_text_font(adc_value_label_x, &lv_font_montserrat_32, 0);
    lv_obj_set_style_text_color(adc_value_label_x, lv_color_make(0, 0, 255), 0);
    lv_label_set_text(adc_value_label_x, "X: ---"); // Начальное состояние

    // 3. Создаем таймер LVGL для слежения за переменной
    // 50 мс — оптимально для глаза (20 обновлений в секунду). Чаще делать нет смысла.
    lv_timer_create(adc_monitor_timer_cb_x, 50, NULL);

    // 2. Создаем виджет текста (Label)
    adc_value_label_y = lv_label_create(scr);
    lv_obj_align(adc_value_label_y, LV_ALIGN_BOTTOM_MID, 0, 0); // Центрируем
    lv_obj_set_style_text_font(adc_value_label_y, &lv_font_montserrat_32, 0);
    lv_obj_set_style_text_color(adc_value_label_y, lv_color_make(0, 0, 255), 0);
    lv_label_set_text(adc_value_label_y, "Y: ---"); // Начальное состояние

    // 3. Создаем таймер LVGL для слежения за переменной
    // 50 мс — оптимально для глаза (20 обновлений в секунду). Чаще делать нет смысла.
    lv_timer_create(adc_monitor_timer_cb_y, 50, NULL);



    // Синий шарик для оси X
    led_x = lv_led_create(scr);
    lv_obj_align(led_x, LV_ALIGN_RIGHT_MID, -20, 0); // Смещение влево
    lv_led_set_color(led_x, lv_palette_main(LV_PALETTE_RED));
    lv_led_off(led_x); // Изначально потушен
    // Зеленый шарик для оси Y
    led_y = lv_led_create(scr);
    lv_obj_align(led_y, LV_ALIGN_LEFT_MID, 20, 0);  // Смещение вправо
    lv_led_set_color(led_y, lv_palette_main(LV_PALETTE_GREEN));
    lv_led_off(led_y); // Изначально потушен
}