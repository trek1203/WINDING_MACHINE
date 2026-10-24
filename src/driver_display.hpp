#pragma once
#include "main.hpp"

extern lv_obj_t *led_x;
extern lv_obj_t *led_y;
extern lv_group_t *widget_group;
extern lv_obj_t *active_screen_container;
extern ScreenState active_screen; // Экран который активен в данный момент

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
void display_manu_ui();
void display_rcp_ui();
void display_sets_ui();

/**
 * @brief Коллбэк кнопки выхода в главное меню
 */
void button_back_cb(lv_event_t * e);

/**
 * @brief Создание кнопки выхода в главное меню
 */
void button_back_create_without_flex();
void button_back_create_with_flex();