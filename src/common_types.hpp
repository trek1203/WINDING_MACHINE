#pragma once
#include "main.hpp"

typedef struct
{
    uint32_t motor_x_freq_home_min = 150;          // 1. Мин частота возврата в 0
    uint32_t motor_x_freq_home_max = 50000;        // 2. Макс --//--
    uint32_t motor_x_freq_limit_sw_exit = 1000;    // 3. Скорость съезда с концевика при поиске нуля
    uint32_t motor_x_limit_find_timeout_ms = 20000;// 4. Таймаут поиска нуля
    uint32_t motor_sp_freq_manu_min = 150;         // 5. Мин частота шпинделя в ручном режиме, Гц
    uint32_t motor_sp_freq_manu_max = 40000;      // 6. Макс --//--
    uint32_t motor_x_freq_manu_min = 150;          // 7. Мин частота линейного мотора в ручном режиме, Гц
    uint32_t motor_x_freq_manu_max = 50000;        // 8. Макс --//--
    uint32_t motor_sp_freq_auto_min = 150;         // 9. Мин частота шпинделя в авто режиме, Гц
    uint32_t motor_sp_freq_auto_max = 60000;      // 10. Макс --//--
    uint32_t motor_x_freq_auto_min = 150;          // 11. Мин частота линейного мотора в авто режиме, Гц
    uint32_t motor_x_freq_auto_max = 50000;        // 12. Макс --//--
    uint32_t motor_x_backlash_steps = 50;          // 13. Устранение люфта в шагах для линейной оси
    uint32_t motor_x_acceleration_rate = 100;      // 14. Ускорение оси укладчика, Гц/мс
    uint32_t motor_sp_acceleration_rate = 200;     // 15. Ускорение шпинделя, Гц/мс
    uint32_t motor_sp_auto_accel_div = 30;         // 16. Делитель плавности разгона/стопа SP в авторежиме
    uint32_t motor_x_ramp_zone_steps = 500;        // 17. Зона торможения/разгона каретки у краев, шаги
    uint32_t motor_sp_finish_decel_ticks = 15;     // 18. Тики (1/10 об.) до конца для начала торможения SP
    uint32_t motor_x_center_speed_pct = 100;       // 19. Скорость каретки в центре катушки (50..100%)
} coefficients_t;

enum ScreenState {
    SCR_UNKNOWN = 0,
    SCR_MAIN_MENU,
    SCR_HOME,
    SCR_AUTO,
    SCR_AUTO_WINDING,
    SCR_AUTO_TURNS,
    SCR_MANU,
    SCR_RCP,
    SCR_SETS,
    SCR_BIND, 
    SCR_BIND_TURNS,
    SCR_BIND_SUCCESS,
    SCR_BIND_LENGHT, 
    SCR_BIND_LENGHT_START,
    SCR_BIND_LENGHT_END,
    SCR_ESTOP,
};

// Конфигурация конкретного типа датчика/катушки
struct coil_config_t {
    int32_t  pos_start_x_steps; // Координата начала намотки (относительно нуля)
    int32_t  pos_end_x_steps;   // Координата конца намотки
    uint32_t target_turns;      // Целевое количество витков
    uint32_t reserved;          // Паддинг для выравнивания (4 байта)
};

// Единый монолитный пакет всех энергонезависимых настроек станка
struct system_settings_t {
    coefficients_t coef;         // Системные коэффициенты (шаг, люфт, частоты)
    coil_config_t  coils[5];     // 5 слотов под разные катушки/датчики
    uint32_t       active_coil_idx; // Индекс текущей выбранной катушки (0..4)
};

// Контекст для управления всплывающим окном действий
struct ActionMenuContext_t {
    lv_obj_t *overlay;
    uint32_t selected_cell_idx;
};

// Структура параметров
struct SettingsMap_t {
    const char *name;   // Отображаемое имя параметра 
    uint32_t *p_val;    // Указатель на поле внутри sys_cfg.coef
    uint32_t min_val;   // Минимальный порог
    uint32_t max_val;   // Максимальный порог
};

// Контекст экрана
struct SetsVirtualUi_t {
    uint32_t current_item_idx; // Какой параметр сейчас редактируем
    lv_obj_t *label_name_top; // Верхняя строка
    lv_obj_t *label_name_bot; // Нижняя строка
    lv_obj_t *spinbox_active; // Активный спинбокс
    lv_obj_t *btn_reset;      // Кнопка сброса
};
