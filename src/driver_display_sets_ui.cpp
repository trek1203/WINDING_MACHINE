#include "driver_display.hpp"

#define NUM_PARAM   19 // Общее число параметров. При добавлении новых изменяем это значение и заносим параметр в SettingsMap_t и factory_reset_action_cb()

[[maybe_unused]] static const char* TAG = "UI_SETS";
static SetsVirtualUi_t v_sets;
bool parameter_editing = false;
static uint32_t spinbox_temp_val;

// Карта сопоставления параметров 
static const SettingsMap_t fields_map[] = {
    { "1. X Home F Min",  &sys_cfg.coef.motor_x_freq_home_min,          10,     5000 },
    { "2. X Home F Max",  &sys_cfg.coef.motor_x_freq_home_max,          1000,   60000 },
    { "3. X Sw Exit F",   &sys_cfg.coef.motor_x_freq_limit_sw_exit,     50,     5000 },
    { "4. X Home Tout",   &sys_cfg.coef.motor_x_limit_find_timeout_ms,  1000,   60000 },
    { "5. SP Manu Min",   &sys_cfg.coef.motor_sp_freq_manu_min,         50,     2000 },
    { "6. SP Manu Max",   &sys_cfg.coef.motor_sp_freq_manu_max,         5000,   120000 },
    { "7. X Manu Min",    &sys_cfg.coef.motor_x_freq_manu_min,          50,     2000 },
    { "8. X Manu Max",    &sys_cfg.coef.motor_x_freq_manu_max,          1000,   50000 },
    { "9. SP Auto Min",   &sys_cfg.coef.motor_sp_freq_auto_min,         0,      5000 },
    { "10. SP Auto Max",  &sys_cfg.coef.motor_sp_freq_auto_max,         0,      120000 },
    { "11. X Auto Min",   &sys_cfg.coef.motor_x_freq_auto_min,          0,      5000 },
    { "12. X Auto Max",   &sys_cfg.coef.motor_x_freq_auto_max,          0,      50000 },
    { "13. X Backlash",   &sys_cfg.coef.motor_x_backlash_steps,         0,      2000 },
    { "14. X Accel Rate", &sys_cfg.coef.motor_x_acceleration_rate,      1,      2000 },
    { "15. SP Accel Rate", &sys_cfg.coef.motor_sp_acceleration_rate,    0,      1000 },
    { "16. SP Accel Div",  &sys_cfg.coef.motor_sp_auto_accel_div,        1,      50 },
    { "17. X Ramp Steps",  &sys_cfg.coef.motor_x_ramp_zone_steps,        50,     5000 },
    { "18. SP Fin Ticks",  &sys_cfg.coef.motor_sp_finish_decel_ticks,    1,      100 },
    { "19. X Center Pct",  &sys_cfg.coef.motor_x_center_speed_pct,       50,     100 },
};

static void update_virtual_list_view()
{
    uint32_t idx = v_sets.current_item_idx;

    if(idx < NUM_PARAM) // Показываем параметры (кнопка сброса скрыта)
    {
        lv_obj_remove_flag(v_sets.spinbox_active, LV_OBJ_FLAG_HIDDEN);
        if(v_sets.btn_reset) lv_obj_add_flag(v_sets.btn_reset, LV_OBJ_FLAG_HIDDEN);

        // Обновляем верхнюю активную строку
        lv_label_set_text(v_sets.label_name_top, fields_map[idx].name);
        lv_obj_set_style_text_color(v_sets.label_name_top, lv_color_black(), LV_PART_MAIN);
        lv_spinbox_set_range(v_sets.spinbox_active, fields_map[idx].min_val, fields_map[idx].max_val);
        lv_spinbox_set_value(v_sets.spinbox_active, static_cast<int32_t>(*(fields_map[idx].p_val)));

        // В нижнюю строку выводим превью след параметра
        if(idx < (NUM_PARAM - 1)){
            lv_label_set_text(v_sets.label_name_bot, fields_map[idx + 1].name);
        } else {
            lv_label_set_text(v_sets.label_name_bot, "=> FACTORY RESET <=");
        }
        lv_obj_set_style_text_color(v_sets.label_name_bot, lv_palette_main(LV_PALETTE_GREY), 0); // Тусклый цвет для превью
    } else {
        // Если дошли до самого низа активируем кнопку сброс к заводским
        lv_obj_add_flag(v_sets.spinbox_active, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(v_sets.label_name_top, "System Wiping:");
        lv_obj_set_style_text_color(v_sets.label_name_top, lv_palette_main(LV_PALETTE_RED), LV_PART_MAIN);
        lv_label_set_text(v_sets.label_name_bot, "Press #ff0505 ENTER# to reset to factory");
        lv_obj_set_style_text_color(v_sets.label_name_bot, lv_color_black(), LV_PART_MAIN);
    }
}

static void factory_reset_action() { // Сброс к заводским настройкам
    
    // Перезаписываем структуру классическими дефолтными значениями из ТТХ
    sys_cfg.coef.motor_x_freq_home_min          = 150;
    sys_cfg.coef.motor_x_freq_home_max          = 50000;
    sys_cfg.coef.motor_x_freq_limit_sw_exit     = 1000;
    sys_cfg.coef.motor_x_limit_find_timeout_ms  = 20000;
    sys_cfg.coef.motor_sp_freq_manu_min         = 150;
    sys_cfg.coef.motor_sp_freq_manu_max         = 40000;
    sys_cfg.coef.motor_x_freq_manu_min          = 150;
    sys_cfg.coef.motor_x_freq_manu_max          = 50000;
    sys_cfg.coef.motor_sp_freq_auto_min         = 150; 
    sys_cfg.coef.motor_sp_freq_auto_max         = 60000;
    sys_cfg.coef.motor_x_freq_auto_min          = 150;
    sys_cfg.coef.motor_x_freq_auto_max          = 50000;
    sys_cfg.coef.motor_x_backlash_steps         = 48;  
    sys_cfg.coef.motor_x_acceleration_rate     = 100;
    sys_cfg.coef.motor_sp_acceleration_rate    = 200;
    sys_cfg.coef.motor_sp_auto_accel_div      = 30;
    sys_cfg.coef.motor_x_ramp_zone_steps      = 500;
    sys_cfg.coef.motor_sp_finish_decel_ticks  = 15;
    sys_cfg.coef.motor_x_center_speed_pct     = 100;


    //flash_write_next(sys_cfg);
    //coef = sys_cfg.coef;
    LOG_W(TAG, "Factory Reset Triggered! Configuration wiped to defaults.");
    //disp_switch_screen(SCR_SETS);
}

// Управление меню
static void virtual_list_key_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if(code == LV_EVENT_KEY)
    {
        uint32_t key = lv_event_get_key(e);
        uint32_t idx = v_sets.current_item_idx;

        // Сохраняем измененное значение текущего спинбокса перед шагом
        if(idx < NUM_PARAM && v_sets.spinbox_active != nullptr){
            int32_t val = lv_spinbox_get_value(v_sets.spinbox_active);
            if(val < 0) val = 0;
            *(fields_map[idx].p_val) = static_cast<uint32_t>(val);
        }

        if(key == LV_KEY_RIGHT){ // Вниз
            if(!parameter_editing){
                if(v_sets.current_item_idx < NUM_PARAM){
                v_sets.current_item_idx++;
                update_virtual_list_view();
                }
            }
        }
        else if (key == LV_KEY_LEFT){ // Вверх
            if(!parameter_editing){ 
                if(v_sets.current_item_idx > 0){    
                v_sets.current_item_idx--;
                update_virtual_list_view();
                }
            }
        }
        else if (key == LV_KEY_ESC){ // Выход
            if(parameter_editing == true){ // Если мы в редакторе параметра выходим из редактора
                parameter_editing = false;
                lv_obj_remove_style(v_sets.spinbox_active, NULL, LV_PART_CURSOR); // Убираем редактируемость
                lv_obj_remove_flag(v_sets.spinbox_active, LV_OBJ_FLAG_CLICKABLE);
                lv_obj_remove_flag(v_sets.spinbox_active, LV_OBJ_FLAG_CLICK_FOCUSABLE);
                lv_spinbox_set_value(v_sets.spinbox_active, spinbox_temp_val); // Если Back то не меняем значение параметра
            } else { // В противном случае выходим на экран главного меню и сохраняем параметры
                coef = sys_cfg.coef;
                flash_write_next(sys_cfg);
                LOG_I(TAG, "Configuration stable and flushed to Sector 7");
                disp_switch_screen(SCR_MAIN_MENU);
            }
        }
        else if (key == LV_KEY_ENTER){ // Включение редактирования параметра
            if(v_sets.current_item_idx == NUM_PARAM){ // Если мы на строке сброса
                factory_reset_action();
                lv_label_set_text(v_sets.label_name_bot, "#00ad00 Settings have been RESET" LV_SYMBOL_OK "#");
            } else {
                if(parameter_editing == false) {
                parameter_editing = true;
                lv_obj_set_style_bg_color(v_sets.spinbox_active, lv_palette_main(LV_PALETTE_BLUE), LV_PART_CURSOR); // Добавляем курсор
                lv_obj_set_style_bg_opa(v_sets.spinbox_active, LV_OPA_COVER, LV_PART_CURSOR);
                lv_obj_set_style_text_color(v_sets.spinbox_active, lv_color_white(), LV_PART_CURSOR);
                spinbox_temp_val = lv_spinbox_get_value(v_sets.spinbox_active);
            } else { // Если мы уже в режиме редактирования
                parameter_editing = false;
                lv_obj_remove_style(v_sets.spinbox_active, NULL, LV_PART_CURSOR); // Убираем редактируемость
                lv_obj_remove_flag(v_sets.spinbox_active, LV_OBJ_FLAG_CLICKABLE);
                lv_obj_remove_flag(v_sets.spinbox_active, LV_OBJ_FLAG_CLICK_FOCUSABLE);
                }
            }
        }
    }
}

void display_sets_ui()
{
    button_back_create_with_flex();
    v_sets.current_item_idx = 0;

    // Главный контейнер
    lv_obj_t *main_box = lv_obj_create(active_screen_container);
    lv_obj_set_size(main_box, 220, 72);
    lv_obj_align(main_box, LV_ALIGN_TOP_RIGHT, -4, 2);
    lv_obj_set_style_border_width(main_box, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(main_box, lv_palette_main(LV_PALETTE_GREY), LV_PART_MAIN);
    lv_obj_set_style_pad_all(main_box, 2, LV_PART_MAIN);
    lv_obj_remove_flag(main_box, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_set_flex_flow(main_box, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(main_box, 2, LV_PART_MAIN);

    lv_font_t *font_12 = const_cast<lv_font_t*>(&lv_font_montserrat_12);

    // Строка 1: Активный редактируемый параметр
    lv_obj_t *row_top = lv_obj_create(main_box);
    lv_obj_set_size(row_top, 218, 26);
    lv_obj_set_style_border_width(row_top, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(row_top, 2, LV_PART_MAIN);
    lv_obj_remove_flag(row_top, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(row_top, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row_top, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    v_sets.label_name_top = lv_label_create(row_top);
    lv_obj_set_style_text_font(v_sets.label_name_top, font_12, 0);
    lv_label_set_long_mode(v_sets.label_name_top, LV_LABEL_LONG_CLIP);
    lv_obj_set_width(v_sets.label_name_top, 148); // Чтобы не прыгал спинбокс,
    lv_obj_set_flex_align(row_top, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_flex_grow(v_sets.label_name_top, 1);

    // Спинбокс
    v_sets.spinbox_active = lv_spinbox_create(row_top);
    lv_obj_set_width(v_sets.spinbox_active, 70);
    lv_spinbox_set_digit_count(v_sets.spinbox_active, 6);
    lv_obj_set_style_text_font(v_sets.spinbox_active, font_12, 0);
    lv_obj_set_style_border_opa(v_sets.spinbox_active, LV_OPA_TRANSP, LV_PART_MAIN);   
    lv_obj_set_style_outline_width(v_sets.spinbox_active, 0, LV_STATE_FOCUS_KEY); // Убирает полоску перел спинбоксом
    lv_obj_set_style_text_letter_space(v_sets.spinbox_active, 1, LV_PART_MAIN);

    lv_obj_remove_style(v_sets.spinbox_active, NULL, LV_PART_CURSOR); // Убираем редактируемость
    lv_obj_remove_flag(v_sets.spinbox_active, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(v_sets.spinbox_active, LV_OBJ_FLAG_CLICK_FOCUSABLE);

    lv_obj_add_event_cb(v_sets.spinbox_active, virtual_list_key_cb, LV_EVENT_KEY, NULL);

    // Строка 2: Превью следующего параметра
    lv_obj_t * row_bot = lv_obj_create(main_box);
    lv_obj_set_size(row_bot, 218, 24);
    lv_obj_set_style_border_width(row_bot, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(row_bot, 2, LV_PART_MAIN);
    lv_obj_remove_flag(row_bot, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(row_bot, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row_bot, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    v_sets.label_name_bot = lv_label_create(row_bot);
    lv_obj_set_style_text_font(v_sets.label_name_bot, font_12, 0);
    lv_label_set_recolor(v_sets.label_name_bot, true);

    update_virtual_list_view();

    lv_group_focus_obj(v_sets.spinbox_active);
}





