#include "driver_display.hpp"

#define BTN_TURNS   0
#define BTN_LEN     1
#define BTN_LEN_START 0
#define BTN_LEN_END  1


static const char* TAG = "BIND";
static lv_obj_t *spinbox = nullptr;
static lv_timer_t *timer_success = nullptr;
static lv_obj_t *label_x_val = nullptr;
lv_timer_t *coord_update_timer_handle = nullptr;


static void action_button_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if(code == LV_EVENT_KEY){
        uint32_t key = lv_event_get_key(e);
        if(key == LV_KEY_ESC){
            disp_switch_screen(SCR_MAIN_MENU);
        } else if (key == LV_EVENT_CLICKED) {
            uintptr_t btn = reinterpret_cast<uintptr_t>(lv_event_get_user_data(e));
            if(btn == BTN_TURNS) // Нажата кнопка ввода оборотов
            {
                LOG_I(TAG, "Button turns was pressed");
                disp_switch_screen(SCR_BIND_TURNS);
            }
            else if (btn == BTN_LEN) // Нажата кнопка ввода длинны 
            {
                LOG_I(TAG, "Button lenght was pressed");
                disp_switch_screen(SCR_BIND_LENGHT);
            }
        }
    }
}

static void spinbox_cb(lv_event_t *e) // Коллбэк спинбокса ввода количества витков
{
    (void)e;
    uint32_t code = lv_event_get_code(e);
    if(code == LV_EVENT_KEY)
    {
        uint32_t key = lv_event_get_key(e);
        if(key == LV_KEY_ESC)
        {
            LOG_I(TAG, "Exit without save. Current turns: %u", coil_turns);
            parameter_editing = false;
            disp_switch_screen(SCR_BIND);
        }
        else if(key == LV_KEY_ENTER)
        {
            if(spinbox != nullptr){
                coil_turns = lv_spinbox_get_value(spinbox);
                LOG_I(TAG, "Exit with save. Current turns: %u", coil_turns);
                spinbox = nullptr;
            }
            parameter_editing = false;
            disp_switch_screen(SCR_BIND_SUCCESS);
        }
    }
}

void display_bind_ui()
{
    button_back_create_with_flex();
    lv_obj_t *bind_flex = lv_obj_create(active_screen_container);
    lv_obj_set_flex_flow(bind_flex, LV_FLEX_FLOW_ROW);
    lv_obj_set_size(bind_flex, 270, 50);
    lv_obj_align(bind_flex, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_border_width(bind_flex, 0, LV_PART_MAIN);
    lv_obj_set_flex_align(bind_flex, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_scroll_dir(bind_flex, LV_DIR_HOR);
    lv_obj_set_scrollbar_mode(bind_flex, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_style_pad_all(bind_flex, 0, LV_PART_MAIN);


    lv_obj_t *but_turns = lv_button_create(bind_flex);
    lv_obj_set_size(but_turns, 100, 40);
    lv_obj_t *but_turns_lbl = lv_label_create(but_turns);
    lv_label_set_text(but_turns_lbl, "Turns");
    lv_obj_align(but_turns_lbl, LV_ALIGN_CENTER, 0, 0);
    lv_obj_add_event_cb(but_turns, action_button_cb, LV_EVENT_CLICKED, reinterpret_cast<void*>(BTN_TURNS));
    lv_obj_add_event_cb(but_turns, action_button_cb, LV_EVENT_KEY, reinterpret_cast<void*>(BTN_TURNS));
    lv_group_add_obj(widget_group, but_turns);

    lv_obj_t *but_len = lv_button_create(bind_flex);
    lv_obj_set_size(but_len, 100, 40);
    lv_obj_t *but_len_lbl = lv_label_create(but_len);
    lv_label_set_text(but_len_lbl, "Lenght");
    lv_obj_align(but_len_lbl, LV_ALIGN_CENTER, 0, 0);
    lv_obj_add_event_cb(but_len, action_button_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(but_len, action_button_cb, LV_EVENT_CLICKED, reinterpret_cast<void*>(BTN_LEN));
    lv_obj_add_event_cb(but_len, action_button_cb, LV_EVENT_KEY, reinterpret_cast<void*>(BTN_LEN));
    lv_group_add_obj(widget_group, but_len);
}

void display_bind_turns_ui()
{
    button_back_create_with_flex();

    // Спинбокс
    spinbox = lv_spinbox_create(active_screen_container);
    
    // Чтобы цифры в спинбоксе не прыгали, создаем размер следующим образом:
    lv_obj_set_width(spinbox, 100);
    // Высота шрифта Montserrat 14 — около 14px. Чтобы общая высота была 20px,
    // добавляем по 3 пикселей отступа сверху и снизу (14 + 3 + 3 = 20)
    lv_obj_set_style_pad_top(spinbox, 3, LV_PART_MAIN);
    lv_obj_set_style_pad_bottom(spinbox, 3, LV_PART_MAIN);
    
    lv_obj_align(spinbox, LV_ALIGN_BOTTOM_MID, 0, -3);
    lv_spinbox_set_digit_count(spinbox, 6);
    lv_spinbox_set_value(spinbox, coil_turns);
    lv_spinbox_set_min_value(spinbox, 0);
    lv_spinbox_set_max_value(spinbox, 999999);
    lv_obj_set_style_text_font(spinbox, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_align(spinbox, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_obj_set_style_text_letter_space(spinbox, 1, LV_PART_MAIN);
    lv_obj_set_style_outline_width(spinbox, 0, LV_STATE_FOCUS_KEY);
    lv_obj_set_style_bg_color(spinbox, lv_palette_main(LV_PALETTE_BLUE), LV_PART_CURSOR); // Добавляем курсор
    lv_obj_set_style_bg_opa(spinbox, LV_OPA_COVER, LV_PART_CURSOR);
    lv_obj_set_style_text_color(spinbox, lv_color_white(), LV_PART_CURSOR);

    lv_obj_add_event_cb(spinbox, spinbox_cb, LV_EVENT_KEY, NULL);

    parameter_editing = true; // Вкл редактируемость спинбокса

    lv_obj_t *label = lv_label_create(active_screen_container);
    lv_label_set_text(label, "Enter the number of turns");
    lv_obj_set_style_text_font(label, &lv_font_montserrat_14, LV_PART_MAIN);
    lv_obj_align_to(label, spinbox, LV_ALIGN_OUT_TOP_MID, 0, -5);
}

static void success_timer_cb(lv_timer_t *timer) // Таймер показа экрана SCR_BIND_SUCCESS
{
    ScreenState scr = static_cast<ScreenState>(reinterpret_cast<uintptr_t>(lv_timer_get_user_data(timer)));
    if(timer_success != nullptr){
        lv_timer_delete(timer_success);
        timer_success = nullptr;
    }
    if(scr == SCR_BIND) disp_switch_screen(SCR_BIND);
    else if(scr == SCR_BIND_LENGHT) disp_switch_screen(SCR_BIND_LENGHT);
}

void display_bind_success_ui(ScreenState scr){
    lv_obj_t *label = lv_label_create(active_screen_container);
    lv_label_set_text(label, "Success " LV_SYMBOL_OK);
    lv_obj_set_style_text_color(label, lv_palette_main(LV_PALETTE_GREEN), LV_PART_MAIN);
    lv_obj_align(label, LV_ALIGN_CENTER, 0, 0);
    timer_success = lv_timer_create(success_timer_cb, 1000, reinterpret_cast<void*>(scr)); // Время показа экрана SCR_BIND_SUCCESS 
    lv_timer_enable(timer_success);
}

static void action_button_len_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if(code == LV_EVENT_KEY){
        uint32_t key = lv_event_get_key(e);
        if(key == LV_KEY_ESC){
            disp_switch_screen(SCR_BIND);
        } else if (key == LV_EVENT_CLICKED) {
            uintptr_t btn = reinterpret_cast<uintptr_t>(lv_event_get_user_data(e));
            if(btn == BTN_LEN_START) // Нажата кнопка ввода старта намотчика
            {
                LOG_I(TAG, "Button start lenght was pressed");
                disp_switch_screen(SCR_BIND_LENGHT_START);
            }
            else if (btn == BTN_LEN_END) // Нажата кнопка ввода конца намотчика
            {
                LOG_I(TAG, "Button end lenght was pressed");
                disp_switch_screen(SCR_BIND_LENGHT_END);
            }
        }
    }
}

void display_bind_lenght_ui(){ // Экран выбора старта или конечного положения намотчика
    button_back_create_with_flex();
    lv_obj_t *len_flex = lv_obj_create(active_screen_container);
    lv_obj_set_style_pad_all(len_flex, 0, LV_PART_MAIN);
    lv_obj_set_flex_flow(len_flex, LV_FLEX_FLOW_ROW);
    lv_obj_set_size(len_flex, 270, 30);
    lv_obj_align(len_flex, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_border_width(len_flex, 0, LV_PART_MAIN);
    lv_obj_set_flex_align(len_flex, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_scroll_dir(len_flex, LV_DIR_HOR);
    lv_obj_set_scrollbar_mode(len_flex, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_style_pad_all(len_flex, 0, LV_PART_MAIN);

    lv_obj_t *but_start = lv_button_create(len_flex);
    lv_obj_set_size(but_start, 100, 20);
    lv_obj_t *but_start_lbl = lv_label_create(but_start);
    lv_label_set_text(but_start_lbl, "Start");
    lv_obj_set_style_text_font(but_start_lbl, &lv_font_montserrat_12, LV_PART_MAIN);
    lv_obj_align(but_start_lbl, LV_ALIGN_CENTER, 0, 0);
    lv_obj_add_event_cb(but_start, action_button_len_cb, LV_EVENT_CLICKED, reinterpret_cast<void*>(BTN_LEN_START));
    lv_obj_add_event_cb(but_start, action_button_len_cb, LV_EVENT_KEY, reinterpret_cast<void*>(BTN_LEN_START));
    lv_group_add_obj(widget_group, but_start);

    lv_obj_t *but_end = lv_button_create(len_flex);
    lv_obj_set_size(but_end, 100, 20);
    lv_obj_t *but_end_lbl = lv_label_create(but_end);
    lv_label_set_text(but_end_lbl, "End");
    lv_obj_set_style_text_font(but_end_lbl, &lv_font_montserrat_12, LV_PART_MAIN);
    lv_obj_align(but_end_lbl, LV_ALIGN_CENTER, 0, 0);
    lv_obj_add_event_cb(but_end, action_button_len_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(but_end, action_button_len_cb, LV_EVENT_CLICKED, reinterpret_cast<void*>(BTN_LEN_END));
    lv_obj_add_event_cb(but_end, action_button_len_cb, LV_EVENT_KEY, reinterpret_cast<void*>(BTN_LEN_END));
    lv_group_add_obj(widget_group, but_end);

    lv_obj_t *label = lv_label_create(active_screen_container);
    lv_label_set_text(label, "Select the extreme position of the winder");
    lv_obj_set_style_text_font(label, &lv_font_montserrat_12, LV_PART_MAIN);
    lv_obj_align_to(label, len_flex, LV_ALIGN_OUT_TOP_MID, 0, -3);
}

void coord_update_timer(lv_timer_t *timer){
    (void)timer;

    int32_t frac_part = coord_get_sp_tens();
    frac_part %= 10;
    if(frac_part < 0) frac_part = -frac_part;

    lv_label_set_text_fmt(label_x_val, "%ld", coord_get_x());
}

static void display_bind_len_cb(lv_event_t *e)
{
    (void)e;
    uint32_t code = lv_event_get_code(e);
    if(code == LV_EVENT_KEY)
    {
        uintptr_t selector = reinterpret_cast<uintptr_t>(lv_event_get_user_data(e));
        uint32_t key = lv_event_get_key(e);
        if(key == LV_KEY_ENTER)
        {
            LOG_I(TAG, "ENTER was pressed");
            if(xMotorsManuTaskHandle != nullptr){
                vTaskDelete(xMotorsManuTaskHandle); // Удаляем задачу ручного управления моторами
                xMotorsManuTaskHandle = nullptr;
            } 
            if(coord_update_timer_handle != nullptr){
                lv_timer_delete(coord_update_timer_handle);
                coord_update_timer_handle = nullptr;
            }
            if(selector == BTN_LEN_START){
                coil_len_start = coord_get_x();
                LOG_I(TAG, "Exit back with save. Start coord: %u", coil_len_start);
            } else if(selector == BTN_LEN_END){
                coil_len_end = coord_get_x();
                LOG_I(TAG, "Exit back with save. End coord: %u", coil_len_end);
            }
            disp_switch_screen(SCR_BIND_SUCCESS);
        }
        else if(key == LV_KEY_ESC)
        {
            motors_disable();
            if(xMotorsManuTaskHandle != nullptr){
                vTaskDelete(xMotorsManuTaskHandle); // Удаляем задачу ручного управления моторами
                xMotorsManuTaskHandle = nullptr;
            } 
            if(coord_update_timer_handle != nullptr){
                lv_timer_delete(coord_update_timer_handle);
                coord_update_timer_handle = nullptr;
            }
            if(selector == BTN_LEN_START){
                LOG_I(TAG, "Exit back without save. Start coord: %u", coil_len_start);
            } else if (selector == BTN_LEN_END){
                LOG_I(TAG, "Exit back without save. End coord: %u", coil_len_end);
            }
            disp_switch_screen(SCR_BIND_LENGHT);
        }
    }
}

void display_bind_lenght_start_end_ui(bool pos){
    button_back_create_with_flex();

    lv_obj_t *box_x = lv_obj_create(active_screen_container);
    lv_obj_set_size(box_x, 150, 35);
    lv_obj_set_style_border_width(box_x, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(box_x, lv_palette_main(LV_PALETTE_GREY), LV_PART_MAIN);
    lv_obj_set_style_pad_all(box_x, 2, LV_PART_MAIN);

    lv_obj_set_flex_flow(box_x, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(box_x, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_align(box_x, LV_ALIGN_BOTTOM_MID, 0, -3);

    lv_obj_t *label_x_title = lv_label_create(box_x);
    if(pos == BIND_POS_START) lv_label_set_text(label_x_title, "Start X: ");
    else if (pos == BIND_POS_END) lv_label_set_text(label_x_title, "End X: ");
    lv_obj_set_style_text_color(label_x_title, lv_palette_main(LV_PALETTE_BLUE), LV_PART_MAIN);

    label_x_val = lv_label_create(box_x);
    lv_obj_set_width(label_x_val, 60);
    lv_label_set_long_mode(label_x_val, LV_LABEL_LONG_CLIP);
    lv_obj_set_style_text_align(label_x_val, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN);
    lv_label_set_text_fmt(label_x_val, "%ld", coord_get_x());

    if(coord_update_timer_handle == nullptr){
        coord_update_timer_handle = lv_timer_create(coord_update_timer, 100, NULL);
        lv_timer_enable(coord_update_timer_handle);
    }

    lv_obj_t *label = lv_label_create(active_screen_container);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_12, LV_PART_MAIN);
    lv_label_set_recolor(label, 1);
    lv_label_set_text(label, "Press #00FF00 ENTER# to apply");
    lv_obj_align_to(label, box_x, LV_ALIGN_OUT_TOP_MID, 0, -3);


    // Включение задачи ручного управления моторами
    if (xMotorsManuTaskHandle == nullptr) {
        xTaskCreate(vMotorsManuTask, "ManuTask", 256, NULL, tskIDLE_PRIORITY + 3, &xMotorsManuTaskHandle);
    }

    lv_group_add_obj(widget_group, active_screen_container);
    lv_group_focus_obj(active_screen_container);

    if(pos == BIND_POS_START){
        lv_obj_add_event_cb(active_screen_container, display_bind_len_cb, LV_EVENT_CLICKED, reinterpret_cast<void*>(BTN_LEN_START));
        lv_obj_add_event_cb(active_screen_container, display_bind_len_cb, LV_EVENT_KEY, reinterpret_cast<void*>(BTN_LEN_START));
    } else if (pos == BIND_POS_END) {
        lv_obj_add_event_cb(active_screen_container, display_bind_len_cb, LV_EVENT_CLICKED, reinterpret_cast<void*>(BTN_LEN_END));
        lv_obj_add_event_cb(active_screen_container, display_bind_len_cb, LV_EVENT_KEY, reinterpret_cast<void*>(BTN_LEN_END));
    }
}

