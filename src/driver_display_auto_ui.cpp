#include "driver_display.hpp"

static const char *TAG = "AUTO"; 

std::atomic<uint8_t> auto_bar_value{0};

lv_timer_t *auto_ui_timer_handle = nullptr;

static lv_obj_t *bar = nullptr;
static lv_obj_t *bar_label = nullptr;
static lv_obj_t *label_winding = nullptr;

namespace {
    enum class WindingUiState : uint8_t {
        UNKNOWN,
        RUNNING,
        PAUSED,
        FINISHED
    };

    WindingUiState last_ui_state = WindingUiState::UNKNOWN;
}

void display_auto_ui(){
    button_back_create_without_flex();
    lv_obj_t *label_start = lv_label_create(active_screen_container);
    lv_label_set_recolor(label_start, true);
    lv_label_set_text(label_start, "Press #0000FF START# to begin winding");
    lv_obj_align(label_start, LV_ALIGN_CENTER, 0, -5);
    lv_obj_t *label_enter = lv_label_create(active_screen_container);
    lv_label_set_recolor(label_enter, true);
    lv_label_set_text(label_enter, "Press #00FF00 ENTER# to introduce turns");
    lv_obj_align_to(label_enter, label_start, LV_ALIGN_OUT_BOTTOM_MID, 0, 5);
}

static void auto_ui_update_timer_cb(lv_timer_t *timer){
    (void)timer;

    uint8_t current_progress = auto_bar_value.load(std::memory_order_relaxed);
    bool is_paused = auto_winding_paused.load(std::memory_order_relaxed);

    if (bar != nullptr){
            lv_bar_set_value(bar, current_progress, LV_ANIM_OFF); // LV_ANIM_OFF экономит стек!
    }
    if (bar_label != nullptr){
        lv_label_set_text_fmt(bar_label, "%u%%", current_progress);
    }

    WindingUiState target_state = WindingUiState::RUNNING;

    if(current_progress >= 100){ // Если домотали
        target_state = WindingUiState::FINISHED;
    }
    else if(is_paused){ // Если поставили на паузу
        target_state = WindingUiState::PAUSED;
    }

    if(target_state != last_ui_state && label_winding != nullptr)
    {
        last_ui_state = target_state;

        switch (target_state)
        {
        case WindingUiState::FINISHED:
            lv_label_set_text(label_winding, "Press #0000FF START# to begin winding");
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
}

static void display_auto_winding_cb(lv_event_t *e) // Коллбэк выхода из авто режима
{
    uint32_t code = lv_event_get_code(e);
    if(code == LV_EVENT_KEY)
    {
        uint32_t key = lv_event_get_key(e);
        if(key == LV_KEY_ESC)
        {
            if((auto_winding_paused.load(std::memory_order_relaxed) && auto_winding_active.load(std::memory_order_relaxed)) 
            || (auto_bar_value.load(std::memory_order_relaxed) >= 100)) // Выходим только если стоим на паузе и намотка в процессе или намотка завершена
            {
                LOG_I(TAG, "BACK was pressed");
                auto_bar_value.store(0, std::memory_order_release);
                auto_winding_active.store(false, std::memory_order_release);
                auto_winding_paused.store(false, std::memory_order_release);
                display_auto_ui_winding_exit();
                disp_switch_screen(SCR_AUTO);
            }
        }
    }
}

void display_auto_ui_winding()
{
    label_winding = lv_label_create(active_screen_container);
    lv_label_set_recolor(label_winding, true);
    lv_label_set_text(label_winding, "Press #FF0000 STOP# to pause the winding");
    lv_obj_align(label_winding, LV_ALIGN_CENTER, 0, -14);
    lv_label_set_long_mode(label_winding, LV_LABEL_LONG_MODE_SCROLL_CIRCULAR);
    lv_obj_set_width(label_winding, 260);
    lv_obj_set_style_text_align(label_winding, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_obj_set_style_anim_duration(label_winding, lv_anim_speed(30), LV_PART_MAIN);

    // Прогресс бар
    bar = lv_bar_create(active_screen_container);
    lv_obj_set_size(bar, 200, 20);
    lv_bar_set_min_value(bar, 0);
    lv_bar_set_max_value(bar, 100);
    lv_obj_align(bar, LV_ALIGN_CENTER, 0, 14);
    bar_label = lv_label_create(bar);
    lv_obj_align(bar_label, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_text_color(bar_label, lv_color_hex(0xffffff), LV_PART_MAIN);

    // Запуск таймера обновления прогресс бара
    if(auto_ui_timer_handle == nullptr){
        auto_ui_timer_handle = lv_timer_create(auto_ui_update_timer_cb, 100, NULL);
        if (auto_ui_timer_handle != nullptr) {
            lv_timer_enable(auto_ui_timer_handle);
        }
    }

    lv_group_add_obj(widget_group, active_screen_container);
    lv_group_focus_obj(active_screen_container);
    lv_obj_add_event_cb(active_screen_container, display_auto_winding_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(active_screen_container, display_auto_winding_cb, LV_EVENT_KEY, NULL);

    
    xTaskCreate(vAutoWindingTask, "AUTO", 1024, NULL, 5, &xAutoWindingTaskHandle);
}

void display_auto_ui_turns()
{

}

