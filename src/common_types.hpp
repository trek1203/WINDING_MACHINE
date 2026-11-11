#pragma once
#include "main.hpp"

typedef struct
{
    uint32_t motor_x_freq_home_min = 150; // Мин частота возврата в 0
    uint32_t motor_x_freq_home_max = 50000; // Макс --//--
    uint32_t motor_x_freq_limit_sw_exit = 1000; // Скорость съезда с концевика при поиске нуля
    uint32_t motor_x_limit_find_timeout_ms = 20000; // Таймаут поиска нуля
    uint32_t motor_sp_freq_manu_min = 150;    // Мин частота управления шпиндельным мотором в ручном режиме, Гц
    uint32_t motor_sp_freq_manu_max = 100000;    // Макс --//--
    uint32_t motor_x_freq_manu_min = 150;     // Мин частота управления линейным мотором в ручном режиме, Гц
    uint32_t motor_x_freq_manu_max = 50000;     // Макс --//--
    uint32_t motor_sp_freq_auto_min = 150;    // Мин частота управления шпиндельным мотором в авто режиме, Гц
    uint32_t motor_sp_freq_auto_max = 100000;    // Макс --//--
    uint32_t motor_x_freq_auto_min = 150;     // Мин частота управления линейным мотором в авто режиме, Гц
    uint32_t motor_x_freq_auto_max = 50000;     // Макс --//--
    uint32_t motor_x_backlash_steps = 50;    // Коэф устранения люфта в шагах для линейной оси, Шаги
    uint32_t motor_x_acceleration_rate = 100;  // Коэф разгона оси укладчика, на сколько Гц увеличивается частота за один тик, Гц 
    uint32_t motor_sp_acceleration_rate = 200; // Коэф разгона шпинделя --//--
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
