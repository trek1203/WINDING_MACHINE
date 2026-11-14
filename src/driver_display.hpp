#pragma once
#include "main.hpp"

#define BIND_POS_START 0
#define BIND_POS_END 1

#define DISPLAY_START_SCREEN SCR_AUTO_TURNS // Активный экран при загрузке

extern lv_obj_t *led_x;
extern lv_obj_t *led_y;
extern lv_group_t *widget_group;
extern lv_obj_t *active_screen_container;
extern ScreenState active_screen; // Экран который активен в данный момент
extern lv_obj_t *label_x_val;
extern lv_obj_t *label_sp_val;
extern std::atomic<uint8_t> auto_bar_value; // Значение прогресс бара авто режима намотки  
extern lv_obj_t *auto_turns_spinbox; // Спинбокс числа витков для авто режима
extern bool came_from_turns_screen; // Флаг откуда пришли в автонамотку
extern uint32_t auto_turns; // Витки для ручного ввода

extern bool parameter_editing; // Для редактирвоания спинбоксов

extern uint32_t EVENT_HOME_SHOW_SPINNER;
extern uint32_t EVENT_HOME_HIDE_SPINNER;
extern uint32_t EVENT_HOME_STATE_HOME;

void disp_init();
void vDisplayTask(void *pvParameters);

/**
 * @brief Переключение экрана
 * @param new_state На какой экран переключится (SCR_MAIN_MENU, SCR_HOME)
 */
void disp_switch_screen(ScreenState new_state);

// --- UI --- //
void display_main_ui();
void display_home_ui();
void display_auto_ui();
void display_auto_ui_winding();
void display_auto_ui_turns();
void display_manu_ui();
void display_rcp_ui();
void display_sets_ui();
void display_bind_ui();
void display_bind_turns_ui();
void display_bind_success_ui(ScreenState scr);
void display_bind_lenght_ui();
void display_bind_lenght_start_end_ui(bool pos);


/**
 * @brief Коллбэк кнопки выхода в главное меню
 */
void button_back_cb(lv_event_t * e);

/**
 * @brief Создание кнопки выхода в главное меню
 */
void button_back_create_without_flex();
void button_back_create_with_flex();

/**
 * @brief Обновление координат на экране таймером
 */
void coord_update_timer(lv_timer_t *timer); 

void display_auto_ui_winding_exit(); // Выход из автонамотки