#include "driver_display.hpp"

extern lv_group_t * widget_group; 

// Parameters for winding control
static int32_t turns_counter = 100;
static lv_obj_t * counter_label;
static lv_obj_t * status_label;
static lv_timer_t * winding_timer = nullptr;

// Timer callback simulating real-time motor shaft rotation pulses
static void winding_timer_cb(lv_timer_t * timer) {
    (void)timer;
    if(turns_counter > 0) {
        turns_counter--;
        lv_label_set_text_fmt(counter_label, "%ld", turns_counter);
        lv_label_set_text(status_label, "Status: WINDING...");
    } else {
        lv_label_set_text(status_label, "Status: DONE!");
        lv_obj_set_style_text_color(status_label, lv_color_hex(0x00FF00), 0);
        lv_timer_delete(winding_timer);
        winding_timer = nullptr;
    }
}

// X-axis configuration handler to increase/decrease turn values
static void counter_event_cb(lv_event_t * e) {
    lv_event_code_t code = lv_event_get_code(e);
    if(code == LV_EVENT_KEY) {
        uint32_t key = lv_event_get_key(e);
        if(winding_timer != nullptr) return; // Prevent adjustment mid-process

        if(key == LV_KEY_RIGHT) {
            turns_counter += 10;
            if(turns_counter > 9999) turns_counter = 9999;
        }
        else if(key == LV_KEY_LEFT) {
            turns_counter -= 10;
            if(turns_counter < 0) turns_counter = 0;
        }
        lv_label_set_text_fmt(counter_label, "%ld", turns_counter);
    }
}

// Action listener mapped to the ENTER joystick push event
static void test_btn_cb(lv_event_t * e) {
    lv_event_code_t code = lv_event_get_code(e);
    if(code == LV_EVENT_CLICKED) {
        if(winding_timer == nullptr) {
            if(turns_counter > 0) {
                winding_timer = lv_timer_create(winding_timer_cb, 100, NULL);
                lv_obj_set_style_text_color(status_label, lv_color_hex(0xFFFF00), 0); // Warning/Busy yellow
            } else {
                lv_label_set_text(status_label, "Status: Set turns!");
            }
        } else {
            lv_timer_delete(winding_timer);
            winding_timer = nullptr;
            lv_label_set_text(status_label, "Status: PAUSED");
        }
    }
}

void display_main_ui(){
   // Flexbox Container
    lv_obj_t * scr = lv_obj_create(lv_screen_active());
    lv_obj_set_size(scr, 284, 76);
    lv_obj_set_style_pad_all(scr, 4, 0); 
    lv_obj_set_style_pad_column(scr, 6, 0);
    lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(scr, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_group_add_obj(widget_group, scr);

    // Clickable Turns Counter Box
    lv_obj_t * counter_btn = lv_button_create(scr);
    lv_obj_set_size(counter_btn, 75, 35);
    
    lv_obj_add_event_cb(counter_btn, counter_event_cb, LV_EVENT_KEY, NULL);
    lv_group_add_obj(widget_group, counter_btn);

    counter_label = lv_label_create(counter_btn);
    lv_label_set_text_fmt(counter_label, "%ld", turns_counter);
    lv_obj_center(counter_label);

    // Execution Button (Start / Pause)
    lv_obj_t * btn = lv_button_create(scr);
    lv_obj_set_size(btn, 65, 35);
    lv_obj_add_event_cb(btn, test_btn_cb, LV_EVENT_CLICKED, NULL);
    lv_group_add_obj(widget_group, btn);
    
    lv_obj_t * btn_label = lv_label_create(btn);
    lv_label_set_text(btn_label, "Start");
    lv_obj_center(btn_label);

    // Monitoring Output Field
    status_label = lv_label_create(scr);
    lv_obj_set_width(status_label, 110);
    lv_label_set_text(status_label, "Status: Ready...");
    lv_obj_set_style_text_font(status_label, &lv_font_montserrat_14, 0); 
}
