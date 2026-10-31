#include "driver_display.hpp"

extern lv_group_t * widget_group; 

static void on_auto_clicked(lv_event_t * e) {
    (void)e;
    // Логика перехода на рабочий экран автоматической намотки
    disp_switch_screen(SCR_AUTO);
}

static void on_manu_clicked(lv_event_t * e) {
    (void)e;
    // Логика перехода в ручной режим управления джойстиком
    disp_switch_screen(SCR_MANU);
}

static void on_bind_clicked(lv_event_t * e) {
    (void)e;
    // Логика калибровки длины катушки и количества оборотов
    disp_switch_screen(SCR_BIND);
}

static void on_sets_clicked(lv_event_t * e) {
    (void)e;
    // Логика меню настроек (люфты, скорость)
    disp_switch_screen(SCR_SETS);
}

static void on_home_clicked(lv_event_t * e) {
    (void)e;
    // Логика выхода в 0 укладчика
        disp_switch_screen(SCR_HOME);
}

static void on_rcp_clicked(lv_event_t * e) {
    (void)e;
    // Логика выбора сохраненных параметров катушек
    disp_switch_screen(SCR_RCP);
}


void display_main_ui(){
    lv_obj_t * scr_flex_flow = lv_obj_create(active_screen_container);
    lv_obj_set_size(scr_flex_flow, 284, 76);

    lv_obj_set_scroll_dir(scr_flex_flow, LV_DIR_HOR);
    lv_obj_set_scrollbar_mode(scr_flex_flow, LV_SCROLLBAR_MODE_OFF); // Скрывает полосу скроллбара

    lv_obj_set_style_pad_all(scr_flex_flow, 4, 0); 
    lv_obj_set_style_pad_column(scr_flex_flow, 6, 0);
    lv_obj_set_flex_flow(scr_flex_flow, LV_FLEX_FLOW_ROW);

    lv_obj_set_flex_align(scr_flex_flow, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    struct MenuButton {
        const char * label_text;
        lv_event_cb_t event_cb;
    };    

    const MenuButton my_menu[] = {
        { LV_SYMBOL_HOME      " HOME", on_home_clicked }, // 1. Выход в ноль
        { LV_SYMBOL_PLAY      " AUTO", on_auto_clicked }, // 2. Автоматический режим 
        { LV_SYMBOL_KEYBOARD  " MANU", on_manu_clicked }, // 3. Ручной режим
        { LV_SYMBOL_EDIT      " BIND", on_bind_clicked }, // 4. Привязка
        { LV_SYMBOL_DIRECTORY " RCP",  on_rcp_clicked  }, // 5. Сохраненные параметры (Recipes)
        { LV_SYMBOL_SETTINGS  " SETS", on_sets_clicked }  // 6. Настройки
    };

    // Создлание кнопок
    for(int i = 0; i < 6; i++) {
        lv_obj_t * button = lv_button_create(scr_flex_flow);
        
        lv_obj_set_size(button, 76, 42); 
        lv_obj_clear_flag(button, LV_OBJ_FLAG_FLEX_IN_NEW_TRACK); 
        
        lv_obj_t * label = lv_label_create(button);
        lv_label_set_text(label, my_menu[i].label_text);
        lv_obj_center(label);
        
        lv_obj_set_style_text_font(label, &lv_font_montserrat_14, 0); 

        if(my_menu[i].event_cb != nullptr) {
            lv_obj_add_event_cb(button, my_menu[i].event_cb, LV_EVENT_CLICKED, NULL);
        }
        lv_group_add_obj(widget_group, button);
    }
}
