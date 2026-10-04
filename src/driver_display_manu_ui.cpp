#include "driver_display.hpp"

static float manual_x_pos = 1234.56f;
static float manual_sp_pos = 7890.12f;

void display_manu_ui(){
    lv_obj_set_scrollbar_mode(active_screen_container, LV_SCROLLBAR_MODE_OFF);
    button_back_create();
    
    lv_obj_t *flex_coordinates = lv_obj_create(active_screen_container);
    lv_obj_align(flex_coordinates, LV_ALIGN_CENTER, 0, 10);
    lv_obj_set_scrollbar_mode(flex_coordinates, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_flex_flow(flex_coordinates, LV_FLEX_FLOW_ROW);
    lv_obj_set_size(flex_coordinates, 260, 40);
    lv_obj_set_style_flex_main_place(flex_coordinates, LV_FLEX_ALIGN_SPACE_BETWEEN, 0);
    lv_obj_set_style_flex_cross_place(flex_coordinates, LV_FLEX_ALIGN_CENTER, 0);
    lv_obj_set_style_flex_track_place(flex_coordinates, LV_FLEX_ALIGN_CENTER, 0);
    lv_obj_set_style_pad_row(flex_coordinates, 10, 0);
    lv_obj_set_style_border_width(flex_coordinates, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_gap(flex_coordinates, 0, LV_PART_MAIN);

    // Блок оси Х
    lv_obj_t *box_x = lv_obj_create(flex_coordinates);
    lv_obj_set_size(box_x, 100, 35);
    lv_obj_set_style_border_width(box_x, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(box_x, lv_palette_main(LV_PALETTE_GREY), LV_PART_MAIN);
    lv_obj_set_style_pad_all(box_x, 2, LV_PART_MAIN);

    lv_obj_set_flex_flow(box_x, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(box_x, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t *label_x_title = lv_label_create(box_x);
    lv_label_set_text(label_x_title, "X: ");
    lv_obj_set_style_text_color(label_x_title, lv_palette_main(LV_PALETTE_BLUE), LV_PART_MAIN);

    lv_obj_t *label_x_val = lv_label_create(box_x);

    // Вывод дробного числа
    int32_t int_part = (int32_t)manual_x_pos; // Получим 9999
    int32_t frac_part = (int32_t)((manual_x_pos - (float)int_part) * 100.0f); 
    lv_label_set_text_fmt(label_x_val, "%ld.%02ld", (long int)int_part, (long int)frac_part);

    // Блок оси SP
    lv_obj_t *box_sp = lv_obj_create(flex_coordinates);
    lv_obj_set_size(box_sp, 100, 35);
    lv_obj_set_style_border_width(box_sp, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(box_sp, lv_palette_main(LV_PALETTE_GREY), LV_PART_MAIN);
    lv_obj_set_style_pad_all(box_sp, 2, LV_PART_MAIN);

    lv_obj_set_flex_flow(box_sp, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(box_sp, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t *label_sp_title = lv_label_create(box_sp);
    lv_label_set_text(label_sp_title, "SP: ");
    lv_obj_set_style_text_color(label_sp_title, lv_palette_main(LV_PALETTE_ORANGE), LV_PART_MAIN);

    lv_obj_t *label_sp_val = lv_label_create(box_sp);

    // Вывод дробного числа
    int_part = (int32_t)manual_sp_pos; // Получим 9999
    frac_part = (int32_t)((manual_sp_pos - (float)int_part) * 100.0f); 
    lv_label_set_text_fmt(label_sp_val, "%ld.%02ld", (long int)int_part, (long int)frac_part);

    if (vMotorsManuTaskHandle == nullptr) {
        xTaskCreate(vMotorsManuTask, "ManuTask", 256, NULL, tskIDLE_PRIORITY + 3, &vMotorsManuTaskHandle);
    }
}