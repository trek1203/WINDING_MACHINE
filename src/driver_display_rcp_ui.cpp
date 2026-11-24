#include "driver_display.hpp"

static const char *TAG = "UI_RCP";
static ActionMenuContext_t act_menu_ctx = { nullptr, 0 };

static void action_button_cb(lv_event_t *e)
{
    const lv_event_code_t code = lv_event_get_code(e);

    if (code == LV_EVENT_KEY) {
        const uint32_t key = lv_event_get_key(e);
        if (key == LV_KEY_ESC) {
            if (act_menu_ctx.overlay != nullptr) {
                lv_obj_delete(act_menu_ctx.overlay);
                act_menu_ctx.overlay = nullptr;
            }
            disp_switch_screen(SCR_RCP);
            return;
        }
    }
    else if (code == LV_EVENT_CLICKED) {
        const uintptr_t action = reinterpret_cast<uintptr_t>(lv_event_get_user_data(e));
        const uint32_t idx = act_menu_ctx.selected_cell_idx;

        if (idx >= 5U) {
            return;
        }

        if (action == 1U) { // ACTIVATE
            sys_cfg.active_coil_idx = idx;
            coef = sys_cfg.coef;
            coil_len_start = sys_cfg.coils[idx].pos_start_x_steps;
            coil_len_end   = sys_cfg.coils[idx].pos_end_x_steps;
            coil_turns     = static_cast<int32_t>(sys_cfg.coils[idx].target_turns);

            // Сохраняем выбор активной ячейки в энергонезависимую память NVS
            if (flash_write_next(sys_cfg)) {
                LOG_I(TAG, "Slot %lu activated and saved to NVS", static_cast<unsigned long>(idx + 1U));
            } else {
                LOG_E(TAG, "Slot %lu activated in RAM, NVS write failed", static_cast<unsigned long>(idx + 1U));
            }
        }
        else if (action == 2U) { // SAVE
            sys_cfg.active_coil_idx = idx; // Делаем сохраненную ячейку активной
            sys_cfg.coils[idx].pos_start_x_steps = coil_len_start;
            sys_cfg.coils[idx].pos_end_x_steps   = coil_len_end;
            sys_cfg.coils[idx].target_turns      = (coil_turns > 0) ? static_cast<uint32_t>(coil_turns) : 0U;

            if (flash_write_next(sys_cfg)) {
                LOG_I(TAG, "Current positions saved into Recipe slot %lu", static_cast<unsigned long>(idx + 1U));
            } else {
                LOG_E(TAG, "Failed to save Recipe slot %lu", static_cast<unsigned long>(idx + 1U));
            }
        }
        else if (action == 3U) { // WIPE
            sys_cfg.coils[idx].pos_start_x_steps = 0;
            sys_cfg.coils[idx].pos_end_x_steps   = 0;
            sys_cfg.coils[idx].target_turns      = 0U;

            // Если очистили текущую активную ячейку — сбрасываем и активные переменные в RAM
            if (sys_cfg.active_coil_idx == idx) {
                coil_len_start = 0;
                coil_len_end   = 0;
                coil_turns     = 0;
            }

            if (flash_write_next(sys_cfg)) {
                LOG_I(TAG, "Recipe slot %lu cleared inside NVS", static_cast<unsigned long>(idx + 1U));
            } else {
                LOG_E(TAG, "Failed to clear Recipe slot %lu", static_cast<unsigned long>(idx + 1U));
            }
        }

        if (act_menu_ctx.overlay != nullptr) {
            lv_obj_delete(act_menu_ctx.overlay);
            act_menu_ctx.overlay = nullptr;
        }
        disp_switch_screen(SCR_RCP);
    }
}


static void create_action_popup(uint32_t cell_idx) // Подменю работы с ячейкой
{
    if (cell_idx >= 5U) {
        return;
    }

    act_menu_ctx.selected_cell_idx = cell_idx;
    lv_group_remove_all_objs(widget_group);

    act_menu_ctx.overlay = lv_obj_create(active_screen_container);
    lv_obj_set_size(act_menu_ctx.overlay, 284, 76);
    lv_obj_align(act_menu_ctx.overlay, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_color(act_menu_ctx.overlay, lv_palette_main(LV_PALETTE_BLUE_GREY), LV_PART_MAIN);
    lv_obj_set_style_pad_all(act_menu_ctx.overlay, 2, LV_PART_MAIN);
    lv_obj_set_style_pad_row(act_menu_ctx.overlay, 2, LV_PART_MAIN);
    lv_obj_set_scrollbar_mode(act_menu_ctx.overlay, LV_SCROLLBAR_MODE_OFF);
    lv_obj_remove_flag(act_menu_ctx.overlay, LV_OBJ_FLAG_SCROLLABLE);

    // Вертикальный Flex-контейнер: сверху строка параметров, снизу ряд с кнопками
    lv_obj_set_flex_flow(act_menu_ctx.overlay, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(act_menu_ctx.overlay, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    // 1. Верхняя информационная строка с содержимым выбранной ячейки
    lv_obj_t *info_lbl = lv_label_create(act_menu_ctx.overlay);
    lv_obj_set_width(info_lbl, 274);
    lv_obj_set_style_text_font(info_lbl, &lv_font_montserrat_12, LV_PART_MAIN);
    lv_obj_set_style_text_color(info_lbl, lv_color_white(), LV_PART_MAIN);
    lv_obj_set_style_text_align(info_lbl, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_label_set_long_mode(info_lbl, LV_LABEL_LONG_CLIP);

    const coil_config_t &slot = sys_cfg.coils[cell_idx];
    if (slot.target_turns == 0U && slot.pos_start_x_steps == 0 && slot.pos_end_x_steps == 0) {
        lv_label_set_text_fmt(info_lbl, "Slot %lu: [ EMPTY ]", static_cast<unsigned long>(cell_idx + 1U));
    } else {
        lv_label_set_text_fmt(info_lbl,
                              "#%lu | Start:%ld End:%ld | Turns:%lu",
                              static_cast<unsigned long>(cell_idx + 1U),
                              static_cast<long>(slot.pos_start_x_steps),
                              static_cast<long>(slot.pos_end_x_steps),
                              static_cast<unsigned long>(slot.target_turns));
    }

    // 2. Нижний горизонтальный Flex-контейнер с запасом по краям для рамки фокуса
    lv_obj_t *btn_row = lv_obj_create(act_menu_ctx.overlay);
    lv_obj_set_size(btn_row, 276, 52);
    lv_obj_set_style_bg_opa(btn_row, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_border_width(btn_row, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(btn_row, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_column(btn_row, 8, LV_PART_MAIN); // Расстояние между кнопками
    lv_obj_remove_flag(btn_row, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(btn_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(btn_row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    struct ActionButton_t {
        const char *label;
        uintptr_t action_id;
        lv_color_t color;
    };

    const ActionButton_t actions[] = {
        { "ACTIVATE", 1U, lv_palette_main(LV_PALETTE_ORANGE) },
        { "SAVE",     2U, lv_palette_main(LV_PALETTE_GREEN)  },
        { "WIPE",     3U, lv_palette_main(LV_PALETTE_RED)    }
    };

    for (uint32_t i = 0U; i < 3U; ++i) {
        lv_obj_t *btn = lv_button_create(btn_row);
        lv_obj_set_size(btn, 80, 42); // Запас по 10 px слева/справа и по 5 px сверху/снизу под курсор
        lv_obj_set_style_bg_color(btn, actions[i].color, LV_PART_MAIN);
        lv_obj_remove_flag(btn, LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_t *lbl = lv_label_create(btn);
        lv_label_set_text(lbl, actions[i].label);
        lv_obj_center(lbl);
        lv_obj_set_style_text_font(lbl, &lv_font_montserrat_12, LV_PART_MAIN);

        lv_obj_add_event_cb(btn, action_button_cb, LV_EVENT_CLICKED, reinterpret_cast<void *>(actions[i].action_id));
        lv_obj_add_event_cb(btn, action_button_cb, LV_EVENT_KEY, reinterpret_cast<void *>(actions[i].action_id));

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