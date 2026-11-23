#include "driver_display.hpp"

static const char *TAG = "AUTO";
uint32_t auto_turns = 0; // Витки для ручного ввода
static uint32_t saved_turns = 0; // Сохраненные авто витки для ручного ввода витков  
bool came_from_turns_screen = false; // Флаг откуда пришли в автонамотку

lv_obj_t *auto_turns_spinbox = nullptr; // Спинбокс числа витков для авто режима

std::atomic<uint8_t> auto_bar_value{0};

lv_timer_t *auto_ui_timer_handle = nullptr;

static lv_obj_t *bar = nullptr;
static lv_obj_t *bar_label = nullptr;
static lv_obj_t *label_winding = nullptr;

namespace {
    enum class WindingUiState : uint8_t {
        UNKNOWN,
        RUNNING,
        STOPPING,
        PAUSED,
        FINISHED
    };

    WindingUiState last_ui_state = WindingUiState::UNKNOWN;
}

[[maybe_unused]] static void display_auto_cb(lv_event_t *e) // Коллбэк выхода из авто режима в главное меню или перехода на обработку витков
{
    uint32_t code = lv_event_get_code(e);
    if(code == LV_EVENT_KEY)
    {
        uint32_t key = lv_event_get_key(e);
        if(key == LV_KEY_ESC)
        {
            disp_switch_screen(SCR_MAIN_MENU);
        }
        else if(key == LV_KEY_ENTER)
        {
            disp_switch_screen(SCR_AUTO_TURNS);
        }
    }
}

void display_auto_ui(){
    button_back_create_with_flex();

    lv_obj_t *label_start = lv_label_create(active_screen_container);
    lv_label_set_recolor(label_start, true);
    lv_label_set_text(label_start, "Press #0000FF START# to begin winding");
    lv_obj_align(label_start, LV_ALIGN_CENTER, 0, -5);
    lv_obj_t *label_enter = lv_label_create(active_screen_container);
    lv_label_set_recolor(label_enter, true);
    lv_label_set_text(label_enter, "Press #00FF00 ENTER# to introduce turns");
    lv_obj_align_to(label_enter, label_start, LV_ALIGN_OUT_BOTTOM_MID, 0, 5);

    lv_group_add_obj(widget_group, active_screen_container);
    lv_group_focus_obj(active_screen_container);
    lv_obj_add_event_cb(active_screen_container, display_auto_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(active_screen_container, display_auto_cb, LV_EVENT_KEY, NULL);
}

static void auto_ui_update_timer_cb(lv_timer_t *timer) {
    (void)timer;

    const uint8_t current_progress = auto_bar_value.load(std::memory_order_relaxed);
    const bool is_paused = auto_winding_paused.load(std::memory_order_acquire);
    const bool is_stopped = auto_winding_spindle_stopped.load(std::memory_order_acquire);

    if (bar != nullptr) {
        lv_bar_set_value(bar, current_progress, LV_ANIM_OFF);
    }
    if (bar_label != nullptr) {
        lv_label_set_text_fmt(bar_label, "%u%%", current_progress);
    }

    WindingUiState target_state = WindingUiState::RUNNING;

    if (current_progress >= 100U && is_stopped) {
        target_state = WindingUiState::FINISHED;
    } else if (is_paused) {
        // Пока шпиндель еще крутится по инерции — показываем STOPPING, после 0 Гц — PAUSED
        target_state = is_stopped ? WindingUiState::PAUSED : WindingUiState::STOPPING;
    }

    if (target_state != last_ui_state && label_winding != nullptr) {
        last_ui_state = target_state;

        switch (target_state) {
        case WindingUiState::FINISHED:
            lv_label_set_text(label_winding, "Press #0000FF START# to begin winding");
            break;

        case WindingUiState::STOPPING:
            lv_label_set_text(label_winding, "#FFA500 Stopping spindle... Please wait#");
            break;

        case WindingUiState::PAUSED:
            lv_label_set_text(label_winding, "Press #0000FF START# to continue winding, or #FF0000 BACK# to exit");
            break;

        case WindingUiState::RUNNING:
        default:
            lv_label_set_text(label_winding, "Press #FF0000 STOP# to pause the winding");
            break;
        }
    }
}

void display_auto_ui_winding_exit(){
    if(auto_ui_timer_handle != nullptr){
        lv_timer_delete(auto_ui_timer_handle);
        auto_ui_timer_handle = nullptr;
    }
    bar = nullptr;
    bar_label = nullptr;
    label_winding = nullptr;
    last_ui_state = WindingUiState::UNKNOWN;
    auto_turns_spinbox = nullptr;
}

static void display_auto_winding_cb(lv_event_t *e)
{
    const uint32_t code = lv_event_get_code(e);
    if (code == LV_EVENT_KEY) {
        const uint32_t key = lv_event_get_key(e);
        if (key == LV_KEY_ESC) {
            const uint8_t current_progress = auto_bar_value.load(std::memory_order_acquire);
            const bool is_paused = auto_winding_paused.load(std::memory_order_acquire);
            const bool is_active = auto_winding_active.load(std::memory_order_acquire);
            const bool is_stopped = auto_winding_spindle_stopped.load(std::memory_order_acquire);

            // Выход разрешен ТОЛЬКО когда шпиндель полностью остановился (is_stopped == true)
            if (is_stopped && ((is_paused && is_active) || (current_progress >= 100U))) {
                LOG_I(TAG, "BACK was pressed");
                auto_bar_value.store(0U, std::memory_order_release);
                auto_winding_active.store(false, std::memory_order_release);
                auto_winding_paused.store(false, std::memory_order_release);
                display_auto_ui_winding_exit();
                if (came_from_turns_screen) {
                    came_from_turns_screen = false;
                    disp_switch_screen(SCR_AUTO_TURNS);
                } else {
                    disp_switch_screen(SCR_AUTO);
                }
            }
        }
    }
}

void display_auto_ui_winding()
{
    //LOG_I(TAG, "1");
    
    label_winding = lv_label_create(active_screen_container);
    lv_label_set_recolor(label_winding, true);
    lv_label_set_text(label_winding, "Press #FF0000 STOP# to pause the winding");
    lv_obj_align(label_winding, LV_ALIGN_CENTER, 0, -14);
    lv_label_set_long_mode(label_winding, LV_LABEL_LONG_MODE_SCROLL_CIRCULAR);
    lv_obj_set_width(label_winding, 260);
    lv_obj_set_style_text_align(label_winding, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_obj_set_style_anim_duration(label_winding, lv_anim_speed(30), LV_PART_MAIN);

    //LOG_I(TAG, "2");

    // Прогресс бар
    bar = lv_bar_create(active_screen_container);
    lv_obj_set_size(bar, 200, 20);
    lv_bar_set_min_value(bar, 0);
    lv_bar_set_max_value(bar, 100);
    lv_obj_align(bar, LV_ALIGN_CENTER, 0, 14);
    bar_label = lv_label_create(bar);
    lv_obj_align(bar_label, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_text_color(bar_label, lv_color_hex(0xffffff), LV_PART_MAIN);

    //LOG_I(TAG, "3");

    // Запуск таймера обновления прогресс бара
    if(auto_ui_timer_handle == nullptr){
        auto_ui_timer_handle = lv_timer_create(auto_ui_update_timer_cb, 100, NULL);
        if (auto_ui_timer_handle != nullptr) {
            lv_timer_enable(auto_ui_timer_handle);
        }
    }

    //LOG_I(TAG, "4");

    lv_group_add_obj(widget_group, active_screen_container);
    lv_group_focus_obj(active_screen_container);
    lv_obj_add_event_cb(active_screen_container, display_auto_winding_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(active_screen_container, display_auto_winding_cb, LV_EVENT_KEY, NULL);

    //LOG_I(TAG, "5");
    
    if (xAutoWindingTaskHandle == nullptr) {
        xTaskCreate(vAutoWindingTask, "AUTO", 512, nullptr, 5, &xAutoWindingTaskHandle);
    } else {
        LOG_E(TAG, "Cannot start: previous AUTO task still alive");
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
            LOG_I(TAG, "Exit from auto turns");
            parameter_editing = false;
            if(auto_turns_spinbox != nullptr){
                auto_turns = lv_spinbox_get_value(auto_turns_spinbox);
                coil_turns = saved_turns;
                auto_turns_spinbox = nullptr;
            }
            else LOG_E(TAG, "auto_turns_spinbox == nullptr");
            disp_switch_screen(SCR_AUTO);
        }
    }
}

void display_auto_ui_turns()
{
    lv_obj_t *flex_container = lv_obj_create(active_screen_container);
    lv_obj_set_flex_flow(flex_container, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(flex_container,
                          LV_FLEX_ALIGN_SPACE_BETWEEN,     // main axis (гориз.)
                          LV_FLEX_ALIGN_CENTER,    // cross axis (верт.) — вот это ключ
                          LV_FLEX_ALIGN_CENTER);   // track cross place
    lv_obj_set_size(flex_container, 260, 26);
    lv_obj_align(flex_container, LV_ALIGN_TOP_MID, 0, 5);
    lv_obj_set_style_pad_all(flex_container, 0, LV_PART_MAIN);
    lv_obj_remove_flag(flex_container, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *label_turns = lv_label_create(flex_container);
    lv_label_set_text(label_turns, "Number of turns:");
    lv_obj_set_style_pad_all(label_turns, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_left(label_turns, 5, LV_PART_MAIN);

    saved_turns = coil_turns; // Сохраняем наши RAM витки для отката по ESC

    // --- Спинбокс --- //
    auto_turns_spinbox = nullptr; 
    auto_turns_spinbox = lv_spinbox_create(flex_container);
    lv_obj_set_width(auto_turns_spinbox, 80);
    lv_obj_set_style_border_width(auto_turns_spinbox, 0, LV_PART_MAIN);
    lv_spinbox_set_digit_count(auto_turns_spinbox, 6);
    lv_spinbox_set_value(auto_turns_spinbox, auto_turns);
    lv_spinbox_set_min_value(auto_turns_spinbox, 0);
    lv_spinbox_set_max_value(auto_turns_spinbox, 999999);
    lv_obj_set_style_text_font(auto_turns_spinbox,  &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_align(auto_turns_spinbox, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_obj_set_style_text_letter_space(auto_turns_spinbox, 1, LV_PART_MAIN);
    lv_obj_set_style_outline_width(auto_turns_spinbox, 0, LV_STATE_FOCUS_KEY);
    lv_obj_set_style_bg_color(auto_turns_spinbox, lv_palette_main(LV_PALETTE_BLUE), LV_PART_CURSOR); // Добавляем курсор
    lv_obj_set_style_bg_opa(auto_turns_spinbox, LV_OPA_COVER, LV_PART_CURSOR);
    lv_obj_set_style_text_color(auto_turns_spinbox, lv_color_white(), LV_PART_CURSOR);

    lv_obj_add_event_cb(auto_turns_spinbox, spinbox_cb, LV_EVENT_KEY, NULL);
    parameter_editing = true; // Включаем редактируемость спинбокса

    lv_obj_t *label_turns_start = lv_label_create(active_screen_container);
    lv_label_set_recolor(label_turns_start, true);
    lv_obj_align_to(label_turns_start, flex_container, LV_ALIGN_OUT_BOTTOM_LEFT, 7, 4);
    lv_label_set_text(label_turns_start, "Press #0000FF START# to begin winding");

    lv_obj_t *label_turns_back = lv_label_create(active_screen_container);
    lv_label_set_recolor(label_turns_back, true);
    lv_obj_align_to(label_turns_back, label_turns_start, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 4);
    lv_label_set_text(label_turns_back, "Press #FF0000 BACK# to exit");
}

