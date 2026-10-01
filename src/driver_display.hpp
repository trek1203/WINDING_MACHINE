#pragma once
#include "main.hpp"

extern lv_obj_t *led_x;
extern lv_obj_t *led_y;
extern lv_group_t *widget_group;
extern lv_obj_t *active_screen_container;

enum ScreenState {
    SCR_MAIN_MENU = 0,
    SCR_HOME,
    SCR_AUTO,
    SCR_MANU
};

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

/**
 * @brief Коллбэк кнопки выхода в главное меню
 */
void button_back_cb(lv_event_t * e);

/**
 * @brief Создание кнопки выхода в главное меню
 */
void button_back_create();