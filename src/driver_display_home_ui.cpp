#include "driver_display.hpp"

lv_obj_t *spinner = nullptr;
uint32_t EVENT_HOME_SHOW_SPINNER;
uint32_t EVENT_HOME_HIDE_SPINNER;
uint32_t EVENT_HOME_STATE_HOME;

lv_obj_t *label_icon = nullptr;
lv_obj_t *label_home = nullptr;


void home_event_cb(lv_event_t *event){
    lv_event_code_t code = lv_event_get_code(event);
    if(code == EVENT_HOME_SHOW_SPINNER){
        lv_obj_remove_flag(spinner, LV_OBJ_FLAG_HIDDEN);
    }
    if(code == EVENT_HOME_HIDE_SPINNER){
        lv_obj_add_flag(spinner, LV_OBJ_FLAG_HIDDEN);
    }
    if(code == EVENT_HOME_STATE_HOME){
        if(home_is_found){
            lv_label_set_text(label_home, " FOUND");
            lv_obj_set_style_text_color(label_home, lv_palette_main(LV_PALETTE_GREEN), 0);
            lv_obj_set_style_text_color(label_icon, lv_palette_main(LV_PALETTE_GREEN), 0);
        } else {
            lv_label_set_text(label_home, " NOT FOUND");
            lv_obj_set_style_text_color(label_home, lv_palette_main(LV_PALETTE_RED), 0);
            lv_obj_set_style_text_color(label_icon, lv_palette_main(LV_PALETTE_RED), 0);
        }
    }

}



void display_home_ui(){
    // Состояние нуля
    lv_obj_t *row = lv_obj_create(active_screen_container);
    lv_obj_set_size(row, 284, 20);
    lv_obj_set_style_border_width(row, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(row, 0, LV_PART_MAIN);
    lv_obj_set_style_radius(row, 0, LV_PART_MAIN);
    lv_obj_align(row, LV_ALIGN_BOTTOM_MID, 0, -5);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_flex_main_place(row, LV_FLEX_ALIGN_CENTER, 0);
    lv_obj_set_style_flex_cross_place(row, LV_FLEX_ALIGN_CENTER, 0);
    lv_obj_set_style_flex_track_place(row, LV_FLEX_ALIGN_CENTER, 0);
    lv_obj_set_style_pad_column(row, 2, 0);

    lv_obj_t *label_state = lv_label_create(row);
    lv_label_set_text(label_state, "State: ");
    lv_obj_set_style_text_font(label_state, &lv_font_montserrat_14, 0);

    label_icon = lv_label_create(row);
    lv_label_set_text(label_icon, LV_SYMBOL_HOME);
    label_home = lv_label_create(row);
    lv_obj_set_style_text_font(label_home, &lv_font_montserrat_14, 0);
    if(home_is_found){
        lv_label_set_text(label_home, " FOUND");
        lv_obj_set_style_text_color(label_home, lv_palette_main(LV_PALETTE_GREEN), 0);
        lv_obj_set_style_text_color(label_icon, lv_palette_main(LV_PALETTE_GREEN), 0);
    } else {
        lv_label_set_text(label_home, " NOT FOUND");
        lv_obj_set_style_text_color(label_home, lv_palette_main(LV_PALETTE_RED), 0);
        lv_obj_set_style_text_color(label_icon, lv_palette_main(LV_PALETTE_RED), 0);
    }

    // Кнопка СТАРТ
    lv_obj_t *label_start = lv_label_create(active_screen_container);
    lv_group_add_obj(widget_group, active_screen_container);
    lv_label_set_recolor(label_start, true); 
    lv_label_set_text(label_start, "Press #0000FF START# to return to HOME");
    lv_obj_set_style_text_font(label_start, &lv_font_montserrat_14, 0);
    lv_obj_align_to(label_start, row, LV_ALIGN_OUT_TOP_MID, 0, -5);

    // Кнопка НАЗАД
    button_back_create_without_flex();

    // Спиннер
    spinner = lv_spinner_create(active_screen_container);
    lv_obj_set_size(spinner, 16, 16);
    lv_spinner_set_anim_duration(spinner, 1000);
    lv_spinner_set_arc_sweep(spinner, 180);
    lv_obj_align(spinner, LV_ALIGN_TOP_RIGHT, -5, 5);
    lv_obj_set_style_arc_width(spinner, 3, LV_PART_INDICATOR);
    lv_obj_set_style_arc_opa(spinner, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_add_flag(spinner, LV_OBJ_FLAG_HIDDEN);

    EVENT_HOME_SHOW_SPINNER = lv_event_register_id();
    EVENT_HOME_HIDE_SPINNER = lv_event_register_id();
    EVENT_HOME_STATE_HOME = lv_event_register_id();
    lv_obj_add_event_cb(active_screen_container, home_event_cb, (lv_event_code_t)EVENT_HOME_SHOW_SPINNER, NULL);
    lv_obj_add_event_cb(active_screen_container, home_event_cb, (lv_event_code_t)EVENT_HOME_HIDE_SPINNER, NULL);
    lv_obj_add_event_cb(active_screen_container, home_event_cb, (lv_event_code_t)EVENT_HOME_STATE_HOME, NULL);
}