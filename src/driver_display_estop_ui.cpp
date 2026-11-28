#include "driver_display.hpp"

void display_estop_ui()
{
    // Красный фон на весь экран
    lv_obj_set_style_bg_color(active_screen_container, lv_palette_main(LV_PALETTE_RED), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(active_screen_container, LV_OPA_COVER, LV_PART_MAIN);

    lv_obj_t *title = lv_label_create(active_screen_container);
    lv_label_set_text(title, LV_SYMBOL_WARNING " EMERGENCY STOP " LV_SYMBOL_WARNING);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_14, LV_PART_MAIN);
    lv_obj_set_style_text_color(title, lv_color_white(), LV_PART_MAIN);
    lv_obj_align(title, LV_ALIGN_CENTER, 0, -12);

    lv_obj_t *sub = lv_label_create(active_screen_container);
    lv_label_set_text(sub, "Release E-STOP button to reboot");
    lv_obj_set_style_text_font(sub, &lv_font_montserrat_12, LV_PART_MAIN);
    lv_obj_set_style_text_color(sub, lv_color_white(), LV_PART_MAIN);
    lv_obj_align(sub, LV_ALIGN_CENTER, 0, 12);
}