#pragma once
#include "main.hpp"

extern lv_obj_t * led_x;
extern lv_obj_t * led_y;

void disp_init();
void vDisplayTask(void *pvParameters);

// --- UI --- //
void display_main_ui();