#include "driver_display.hpp"

static const char *TAG = "UI_RCP";
static ActionMenuContext_t act_menu_ctx = { nullptr, 0 };

static void action_button_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);

    if(code == LV_EVENT_KEY){
        uint32_t key = lv_event_get_key(e);
        if(key == LV_KEY_ESC){ // При нажатии Back выходим назад в меню памяти
            if(act_menu_ctx.overlay != nullptr){
                lv_obj_delete(act_menu_ctx.overlay);
                act_menu_ctx.overlay = nullptr;
            }
            disp_switch_screen(SCR_RCP);
            return;
        }
    }

    // Обработка выбора опции
    else if(code == LV_EVENT_CLICKED)
    {
        uintptr_t action = reinterpret_cast<uintptr_t>(lv_event_get_user_data(e));
        uint32_t idx = act_menu_ctx.selected_cell_idx; // Получаем номер выбранной ячейки

        if(action == 1){ // Активировать
            flash_read_latest(sys_cfg);
            sys_cfg.active_coil_idx = idx;
            coef = sys_cfg.coef;
            coil_len_end = sys_cfg.coils[sys_cfg.active_coil_idx].pos_end_x_steps; 
            coil_len_start = sys_cfg.coils[sys_cfg.active_coil_idx].pos_start_x_steps;
            coil_turns = sys_cfg.coils[sys_cfg.active_coil_idx].target_turns;
            LOG_I(TAG, "Slot %ld activated", idx + 1);
        } else if (action == 2) { // Сохранить
            sys_cfg.coils[idx].pos_end_x_steps = coil_len_end; // Координата конца намотки
            sys_cfg.coils[idx].pos_start_x_steps = coil_len_start; // Координата начала намотки 
            sys_cfg.coils[idx].target_turns = coil_turns; // Количество витков
            flash_write_next(sys_cfg);
            LOG_I(TAG, "Current positions saved into Recipe slot %ld", idx + 1);
        } else if (action == 3) { // Очистить
            sys_cfg.coils[idx].pos_start_x_steps = 0;
            sys_cfg.coils[idx].pos_end_x_steps = 0;
            sys_cfg.coils[idx].target_turns = 0;
            flash_write_next(sys_cfg);
            LOG_I(TAG, "Recipe slot %ld cleared inside NVS", idx + 1);
        }

        if(act_menu_ctx.overlay != nullptr){
            lv_obj_delete(act_menu_ctx.overlay);
            act_menu_ctx.overlay = nullptr;
        }
        disp_switch_screen(SCR_RCP);
    }
}

static void create_action_popup(uint32_t cell_idx) // Подменю работы с ячейкой
{
    act_menu_ctx.selected_cell_idx = cell_idx;
    lv_group_remove_all_objs(widget_group);

    act_menu_ctx.overlay = lv_obj_create(active_screen_container);
    lv_obj_set_size(act_menu_ctx.overlay, 284, 76);
    lv_obj_align(act_menu_ctx.overlay, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_color(act_menu_ctx.overlay, lv_palette_main(LV_PALETTE_BLUE_GREY), LV_PART_MAIN);
    lv_obj_set_style_pad_all(act_menu_ctx.overlay, 2, LV_PART_MAIN);
    lv_obj_set_scrollbar_mode(act_menu_ctx.overlay, LV_SCROLLBAR_MODE_OFF);
    lv_obj_remove_flag(act_menu_ctx.overlay, LV_OBJ_FLAG_SCROLLABLE);

    // Горизонтальный Flex-контейнер для 4 компактных кнопок
    lv_obj_set_flex_flow(act_menu_ctx.overlay, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(act_menu_ctx.overlay, 4, 0);
    lv_obj_set_flex_align(act_menu_ctx.overlay, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    struct ActionButton_t {
        const char* label;
        uintptr_t action_id;
        lv_color_t color;
    };

    const ActionButton_t actions[] = { // Кнопки подменю
        { "ACTIVATE", 1, lv_palette_main(LV_PALETTE_ORANGE) },
        { "SAVE",     2, lv_palette_main(LV_PALETTE_GREEN)  },
        { "WIPE",     3, lv_palette_main(LV_PALETTE_RED)    }
    };

    for(uint32_t i = 0; i < 3; ++i)
    {
        lv_obj_t *btn = lv_button_create(act_menu_ctx.overlay);
        lv_obj_set_size(btn, 80, 60);
        lv_obj_set_style_bg_color(btn, actions[i].color, LV_PART_MAIN);
        lv_obj_remove_flag(btn, LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_t *lbl = lv_label_create(btn);
        lv_label_set_text(lbl, actions[i].label);
        lv_obj_center(lbl);

        lv_obj_set_style_text_font(lbl, &lv_font_montserrat_14, 0);

        lv_obj_add_event_cb(btn, action_button_cb, LV_EVENT_CLICKED, reinterpret_cast<void*>(actions[i].action_id));
        lv_obj_add_event_cb(btn, action_button_cb, LV_EVENT_KEY, reinterpret_cast<void*>(actions[i].action_id));

        lv_group_add_obj(widget_group, btn);
    }
}

static void on_cell_clicked(lv_event_t * e) {
    lv_event_code_t code = lv_event_get_code(e);
    if(code == LV_EVENT_KEY)
    {
        uint32_t key = lv_event_get_key(e);
        if(key == LV_KEY_ESC) {
        // Переход в главное меню
        disp_switch_screen(SCR_MAIN_MENU);
        }
    }
    else if(code == LV_EVENT_CLICKED) // Нажали на ячейку
    {
        uintptr_t cell_idx = reinterpret_cast<uintptr_t>(lv_event_get_user_data(e));
        create_action_popup(static_cast<uint32_t>(cell_idx)); // Создаем подменю работы с ячейкой
    }
}

void display_rcp_ui(){

    button_back_create_with_flex();

    lv_obj_t * scr_flex_flow = lv_obj_create(active_screen_container);
    lv_obj_set_size(scr_flex_flow, 284, 50);
    lv_obj_align(scr_flex_flow, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_border_opa(scr_flex_flow, LV_OPA_TRANSP, LV_PART_MAIN);

    lv_obj_set_scroll_dir(scr_flex_flow, LV_DIR_HOR);
    lv_obj_set_scrollbar_mode(scr_flex_flow, LV_SCROLLBAR_MODE_OFF);
    

    lv_obj_set_style_pad_all(scr_flex_flow, 4, 0); 
    lv_obj_set_style_pad_column(scr_flex_flow, 6, 0);
    lv_obj_set_flex_flow(scr_flex_flow, LV_FLEX_FLOW_ROW);

    lv_obj_set_flex_align(scr_flex_flow, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    // Создание ячеек
    for(int i = 0; i < 5; i++) {
        lv_obj_t * button = lv_button_create(scr_flex_flow);
        
        lv_obj_set_size(button, 100, 42); 
        lv_obj_clear_flag(button, LV_OBJ_FLAG_FLEX_IN_NEW_TRACK); 
        
        if(sys_cfg.active_coil_idx == static_cast<uint32_t>(i)){ // Выделяем цветом активную ячейку
            lv_obj_set_style_bg_color(button, lv_palette_main(LV_PALETTE_BLUE), LV_PART_MAIN);
        } else {
            lv_obj_set_style_bg_color(button, lv_palette_main(LV_PALETTE_GREY), LV_PART_MAIN);
        }

        lv_obj_t *label = lv_label_create(button);

        if(sys_cfg.coils[i].target_turns == 0){ // Определяем пустая ли ячейка
            lv_label_set_text_fmt(label, LV_SYMBOL_SAVE " %d: EMPTY", i + 1);
        } else {
            lv_label_set_text_fmt(label, LV_SYMBOL_SAVE " %d: SET", i + 1);
        }

        lv_obj_center(label);
        lv_obj_set_style_text_font(label, &lv_font_montserrat_14, 0); 

        uintptr_t user_idx = static_cast<uintptr_t>(i); // Передача номера ячейки в callback

        lv_obj_add_event_cb(button, on_cell_clicked, LV_EVENT_CLICKED, reinterpret_cast<void*>(user_idx));
        lv_obj_add_event_cb(button, on_cell_clicked, LV_EVENT_KEY, reinterpret_cast<void*>(user_idx));

        lv_group_add_obj(widget_group, button);
    }
}