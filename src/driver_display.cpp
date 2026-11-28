#include "driver_display.hpp"

extern lv_timer_t *coord_update_timer_handle;
extern bool parameter_editing;

static constexpr uint32_t LV_BUF_SIZE = 284 * 10;
static uint16_t lv_draw_buf[LV_BUF_SIZE];
[[maybe_unused]] static uint16_t dma_line_buf[284];

lv_group_t *widget_group = nullptr;

lv_obj_t *active_screen_container = nullptr;

ScreenState active_screen = SCR_UNKNOWN;

namespace {
    [[maybe_unused]] void my_flush_cb_dma(lv_display_t * display, const lv_area_t * area, uint8_t * px_map);
    [[maybe_unused]] void my_flush_cb_cpu(lv_display_t * display, const lv_area_t * area, uint8_t * px_map);
    static void joystick_read_cb(lv_indev_t * indev, lv_indev_data_t * data);
} 

void disp_init()
{
    lv_init();
    lcd_init();

    lv_display_t *display = lv_display_create(76, 284);
    if(display == nullptr) return;
    lv_display_set_rotation(display, LV_DISPLAY_ROTATION_90);
    
    lv_display_set_buffers(display, lv_draw_buf, nullptr, sizeof(lv_draw_buf), LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, my_flush_cb_dma);

    // Widget Group
    widget_group = lv_group_create();
    lv_group_set_default(widget_group);

    // Input devices
    lv_indev_t *joystick_indev = lv_indev_create();
    lv_indev_set_type(joystick_indev, LV_INDEV_TYPE_KEYPAD);
    lv_indev_set_read_cb(joystick_indev, joystick_read_cb);
    lv_indev_set_group(joystick_indev, widget_group);
}

void process_start_button_ui() noexcept
{
    // Атомарно забираем флаг: если он был false, сразу выходим
    if (!start_button_pressed_flag.exchange(false, std::memory_order_acq_rel)) {
        return;
    }

    if (active_screen == SCR_AUTO) {
        came_from_turns_screen = false;
        auto_bar_value.store(0U, std::memory_order_release);
        auto_winding_paused.store(false, std::memory_order_release);
        auto_winding_active.store(true, std::memory_order_release);
        disp_switch_screen(SCR_AUTO_WINDING);
    }
    else if (active_screen == SCR_AUTO_TURNS) {
        if (auto_turns_spinbox != nullptr) {
            const uint32_t val = static_cast<uint32_t>(lv_spinbox_get_value(auto_turns_spinbox));
            auto_turns = val;
            saved_turns = static_cast<uint32_t>(coil_turns); // <-- ДОБАВИТЬ: сохраняем рецептные 11000 витков
            coil_turns = static_cast<int32_t>(val);

            parameter_editing = false;
            auto_turns_spinbox = nullptr;
            came_from_turns_screen = true;

            auto_bar_value.store(0U, std::memory_order_release);
            auto_winding_paused.store(false, std::memory_order_release);
            auto_winding_active.store(true, std::memory_order_release);
            disp_switch_screen(SCR_AUTO_WINDING);
        } else {
            LOG_E("DISP", "auto_turns_spinbox == nullptr");
        }
    }
    else if (active_screen == SCR_AUTO_WINDING) {
        const uint8_t current_progress = auto_bar_value.load(std::memory_order_relaxed);
        if (current_progress >= 100U) {
            display_auto_ui_winding_exit();
            auto_bar_value.store(0U, std::memory_order_release);
            auto_winding_paused.store(false, std::memory_order_release);
            auto_winding_active.store(true, std::memory_order_release);
            disp_switch_screen(SCR_AUTO_WINDING);
        }
    }
}

void vDisplayTask(void *pvParameters) {
    (void)pvParameters;

    disp_init();
    disp_switch_screen(DISPLAY_START_SCREEN);
  
    

    TickType_t xLastWakeTime = xTaskGetTickCount();
    const TickType_t xPeriodTicks = pdMS_TO_TICKS(16);   
    
    while(1) {
        process_start_button_ui(); // Обработка кнопки START
        if (estop_active.load(std::memory_order_acquire)) {
            if (active_screen != SCR_ESTOP) { // Проверка грибка
                disp_switch_screen(SCR_ESTOP);
            }
        }

        lv_tick_inc(16);
        lv_timer_handler();
        vTaskDelayUntil(&xLastWakeTime, xPeriodTicks);
    }
}

 namespace {

    [[maybe_unused]] void my_flush_cb_dma(lv_display_t * display, const lv_area_t * area, uint8_t * px_map)
    {
        uint16_t * buf16 = reinterpret_cast<uint16_t *>(px_map); 
        int32_t x, y;

        int32_t width = area->x2 - area->x1 + 1;

        lcd_begin_transaction();

        for(y = area->y1; y <= area->y2; y++) {

            // 1. Собираем строку в dma_line_buf
            uint16_t * line_ptr = buf16 + (y - area->y1) * width + (width - 1);
            for(x = 0; x < width; x++) {
                // Переворачиваем байты (Big-Endian) прямо во время сборки строки,
                // чтобы картинка не была синей/инвертированной по цвету
                uint16_t color = *line_ptr;
                dma_line_buf[x] = static_cast<uint16_t>((color << 8) | (color >> 8));
                line_ptr--;
            }

            // Пересчитываем координаты под физическую портретную разметку матрицы ST7789P3
            uint16_t phys_x = static_cast<uint16_t>(y);
            uint16_t phys_y_start = static_cast<uint16_t>(283 - area->x2);
            uint16_t phys_y_end   = static_cast<uint16_t>(283 - area->x1);

            lcd_set_address_window(phys_x, phys_y_start, phys_x, phys_y_end);

            // Ждем окончания выдачи команд координат в SPI перед стартом DMA конвейера
            while(!(SPI1->SR & SPI_SR_TXE));
            while (SPI1->SR & SPI_SR_BSY);
            DC_DATA();

            // Считаем размер посылки в байтах (1 пиксель = 2 байта)
            uint16_t bytes_to_send = static_cast<uint16_t>(width * 2);

            // Запускаем твой аппаратный DMA со сбросом семафора FreeRTOS
            DC_DATA();
            lcd_send_dma(reinterpret_cast<uint8_t*>(dma_line_buf), bytes_to_send);

        }
        CS_IDLE();
        // Уведомляем движок LVGL, что текущий кадр полностью сброшен на экран
        lv_display_flush_ready(display);
    }

    // Простой коллбэк без дма. Долгий но надежный, немного переработанный из примеров lvgl
    [[maybe_unused]] void my_flush_cb_cpu(lv_display_t * display, const lv_area_t * area, uint8_t * px_map)
    {
        uint16_t * buf16 = reinterpret_cast<uint16_t *>(px_map); 
        int32_t x = 0; 
        int32_t y = 0;

        lcd_begin_transaction();

        for(y = area->y1; y <= area->y2; y++) {

                // Базовый разворот осей под физическую матрицу
                uint16_t phys_x = static_cast<uint16_t>(y);

                // ЗЕРКАЛИРОВАНИЕ ПО X:
                // Чтобы буквы перестали быть отраженными, мы разворачиваем координату X
                // относительно текущих границ обновляемой области LVGL.
                uint16_t phys_y = static_cast<uint16_t>(area->x2 + area->x1 - x);

                // Шлем строго в окно размером в 1 пиксель по исправленным координатам
                lcd_set_address_window(phys_x, phys_y, phys_x, phys_y);

                DC_DATA();

                uint16_t color = *buf16;

                SPI_send(static_cast<uint8_t>(color >> 8));
                SPI_send(static_cast<uint8_t>(color & 0xFF));

                buf16++;
        }
        lcd_end_transaction();
        lv_display_flush_ready(display);
    }

    static void joystick_read_cb(lv_indev_t * indev, lv_indev_data_t * data){
        (void)indev;

        if(joystick_button_enter_active){
            //joystick_button_enter_active = false;
            data->state = LV_INDEV_STATE_PRESSED;
            data->key = LV_KEY_ENTER;
            return;
        } else if (joystick_button_back_active) {
            //totjoystick_button_back_active = false;
            data->state = LV_INDEV_STATE_PRESSED;
            data->key = LV_KEY_ESC;
            return;
        }

        // Фильтр навигации кнопки BACK
        if(active_screen == SCR_MANU || active_screen == SCR_HOME || active_screen == SCR_AUTO) {
        data->state = LV_INDEV_STATE_RELEASED;
        return; 
    }

        JoystikDir x_dir = read_joystick_x_dir();
        JoystikDir y_dir = read_joystick_sp_dir();

        if(x_dir == JOY_LEFT){
            data->state = LV_INDEV_STATE_PRESSED;
            if(parameter_editing){ // Для режима редактирования в экране SCR_SETS
                data->key = LV_KEY_RIGHT;
            } else {
                data->key = LV_KEY_NEXT;
            }
        }
        else if(x_dir == JOY_RIGHT){ // Для режима редактирования в экране SCR_SETS
            data->state = LV_INDEV_STATE_PRESSED;
            if(parameter_editing){
                data->key = LV_KEY_LEFT;
            } else {
                data->key = LV_KEY_PREV;
            }
        }
        else if(y_dir == JOY_UP){
            data->state = LV_INDEV_STATE_PRESSED;
            if(parameter_editing){
                data->key = LV_KEY_UP;
            } else {
                data->key = LV_KEY_LEFT;
            }
        }
        else if(y_dir == JOY_DOWN){
            data->state = LV_INDEV_STATE_PRESSED;
            if(parameter_editing){
                data->key = LV_KEY_DOWN;
            } else { 
                data->key = LV_KEY_RIGHT;
            }
        }
        else {
            data->state = LV_INDEV_STATE_RELEASED;
        }
    }

}

void disp_switch_screen(ScreenState new_state) {
    // 0. Корректно завершаем таймеры/задачи текущего экрана ДО удаления active_screen_container
    if (active_screen == SCR_HOME) {
        display_home_ui_exit();
        zero_search_active.store(false, std::memory_order_release);
        if (xZeroSearchTaskHandle != nullptr) {
            xTaskNotify(xZeroSearchTaskHandle, SW_LIMIT_ABORT, eSetBits);
        }
    } else if (active_screen == SCR_MANU) {
        motor_x_pwm_stop();
        motor_sp_pwm_stop();
        motors_disable();
        if (xMotorsManuTaskHandle != nullptr) {
            vTaskDelete(xMotorsManuTaskHandle);
            xMotorsManuTaskHandle = nullptr;
        }
        if (coord_update_timer_handle != nullptr) {
            lv_timer_delete(coord_update_timer_handle);
            coord_update_timer_handle = nullptr;
        }
        label_x_val = nullptr;
        label_sp_val = nullptr;
    } else if (active_screen == SCR_AUTO_WINDING){
        display_auto_ui_winding_exit();
    }
    // 1. Удаляем старый контейнер
    if (active_screen_container != nullptr) {
        lv_obj_del(active_screen_container);
    }
    
    // 2. Очищаем группу навигации джойстика
    lv_group_remove_all_objs(widget_group);

    // 3. Создаем новый контейнер
    active_screen_container = lv_obj_create(lv_screen_active());
    lv_obj_set_size(active_screen_container, 284, 76);
    lv_obj_set_style_pad_all(active_screen_container, 0, 0);
    lv_obj_set_style_border_width(active_screen_container, 0, 0);

    // 4. Наполняем его виджетами в зависимости от состояния
    if (new_state == SCR_MAIN_MENU) {
        display_main_ui();
    }

    else if (new_state == SCR_ESTOP) display_estop_ui();
    else if (new_state == SCR_HOME) display_home_ui();
    else if (new_state == SCR_AUTO) display_auto_ui();
    else if (new_state == SCR_AUTO_WINDING) display_auto_ui_winding();
    else if (new_state == SCR_AUTO_TURNS) display_auto_ui_turns();
    else if (new_state == SCR_MANU) display_manu_ui();
    else if (new_state == SCR_RCP)  display_rcp_ui();
    else if (new_state == SCR_SETS) display_sets_ui();
    else if (new_state == SCR_BIND) display_bind_ui();
    else if (new_state == SCR_BIND_TURNS) display_bind_turns_ui();
    else if (new_state == SCR_BIND_SUCCESS) {
       if(active_screen == SCR_BIND_LENGHT_END || active_screen == SCR_BIND_LENGHT_START) display_bind_success_ui(SCR_BIND_LENGHT);
       else display_bind_success_ui(SCR_BIND);
    }
   else if (new_state == SCR_BIND_LENGHT) display_bind_lenght_ui();
   else if (new_state == SCR_BIND_LENGHT_START) display_bind_lenght_start_end_ui(BIND_POS_START);
   else if (new_state == SCR_BIND_LENGHT_END) display_bind_lenght_start_end_ui(BIND_POS_END);

    // ... и так далее ...
    else { 
        active_screen = SCR_UNKNOWN;
        goto M_ANIM;
    }
    active_screen = new_state;

    // Если экран аварии — показываем его мгновенно без анимации прозрачности
    if (new_state == SCR_ESTOP) {
        lv_obj_set_style_opa(active_screen_container, LV_OPA_COVER, 0);
        return;
    }
    
    M_ANIM:
    // 5. Анимация
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, active_screen_container);
    // Анимируем непрозрачность всего контейнера от 0 (невидим) до 255 (полностью видим)
    lv_anim_set_exec_cb(&a, [](void * var, int32_t v) {
        lv_obj_set_style_opa((lv_obj_t *)var, (lv_opa_t)v, 0);
    });
    lv_anim_set_values(&a, 0, 255);
    lv_anim_set_duration(&a, 100); // Скорость появления - 0.25 секунды
    lv_anim_start(&a);
}

void button_back_cb(lv_event_t * e){
    lv_event_code_t code = lv_event_get_code(e);
    if(code == LV_EVENT_KEY) {
        uint32_t key = lv_event_get_key(e);
        if(key == LV_KEY_ESC) {
            // Переключаемся на главное меню
            disp_switch_screen(SCR_MAIN_MENU);
        }
    }
}

static void button_back_visual(lv_obj_t *&button_back){
    // Визуал кнопки
    button_back = lv_button_create(active_screen_container);
    lv_obj_set_size(button_back, 50, 16);
    lv_obj_align(button_back, LV_ALIGN_TOP_LEFT, 5, 5);

    lv_obj_t *button_back_label = lv_label_create(button_back);
    lv_obj_set_style_text_font(button_back_label, &lv_font_montserrat_12, 0);
    lv_label_set_text(button_back_label, "Back");
    lv_obj_center(button_back_label);

    lv_obj_remove_flag(button_back, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(button_back, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(button_back, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
}

void button_back_create_without_flex()
{
    lv_obj_t *button_back = nullptr;
    // Создаем скрытый объект-заглушку для приема фокуса клавиатуры/джойстика
    lv_obj_t * dummy_receiver = lv_obj_create(active_screen_container);
    lv_obj_set_size(dummy_receiver, 0, 0); // Нулевой размер, его не видно
    
    lv_obj_set_style_border_width(dummy_receiver, 0, 0);
    lv_obj_set_style_bg_opa(dummy_receiver, LV_OPA_TRANSP, 0);
    lv_obj_set_style_pad_all(dummy_receiver, 0, 0);
    lv_obj_set_scrollbar_mode(dummy_receiver, LV_SCROLLBAR_MODE_OFF);

    lv_obj_add_event_cb(dummy_receiver, button_back_cb, LV_EVENT_KEY, NULL);

    lv_group_add_obj(widget_group, dummy_receiver);
    lv_group_focus_obj(dummy_receiver);

    button_back_visual(button_back);
}

void button_back_create_with_flex()
{
    lv_obj_t *button_back = nullptr;
    button_back_visual(button_back);
    lv_group_remove_obj(button_back);
}