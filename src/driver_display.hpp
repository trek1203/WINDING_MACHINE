#pragma once
#include "main.hpp"

extern lv_obj_t *led_x;
extern lv_obj_t *led_y;
extern lv_group_t *widget_group;

void disp_init();
void vDisplayTask(void *pvParameters);

// --- UI --- //
void display_main_ui();