#include "driver_display.hpp"

static uint8_t bar_value = 0;
static lv_obj_t *bar = nullptr;
static lv_obj_t *bar_label = nullptr;

void display_auto_ui(){
    button_back_create_without_flex();
    lv_obj_t *label_start = lv_label_create(active_screen_container);
    lv_label_set_recolor(label_start, true);
    lv_label_set_text(label_start, "Press #0000FF START# to begin winding");
    lv_obj_align(label_start, LV_ALIGN_CENTER, 0, -5);

    // Прогресс бар
    bar = lv_bar_create(active_screen_container);
    lv_obj_set_size(bar, 200, 20);
    lv_bar_set_min_value(bar, 0);
    lv_bar_set_max_value(bar, 100);
    lv_bar_set_value(bar, bar_value, LV_ANIM_ON);
    lv_obj_align_to(bar, label_start, LV_ALIGN_OUT_BOTTOM_MID, 0, 5);
    bar_label = lv_label_create(bar);
    lv_label_set_text_fmt(bar_label, "%u%%", bar_value);
    lv_obj_align(bar_label, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_text_color(bar_label, lv_color_hex(0xffffff), LV_PART_MAIN);
    xTaskCreate(vAutoWindingTask, "Auto", 1024, NULL, 5, NULL);
}

