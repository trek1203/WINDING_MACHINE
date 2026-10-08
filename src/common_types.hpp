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
    uint32_t motor_sp_freq_auto_min = 0;    // Мин частота управления шпиндельным мотором в авто режиме, Гц
    uint32_t motor_sp_freq_auto_max = 0;    // Макс --//--
    uint32_t motor_x_freq_auto_min = 0;     // Мин частота управления линейным мотором в авто режиме, Гц
    uint32_t motor_x_freq_auto_max = 0;     // Макс --//--
    uint32_t motor_x_backlash_steps = 0;    // Коэф устранения люфта в шагах для линейной оси, Шаги
    uint32_t motor_x_acceleration_rate = 100;  // Коэф разгона оси укладчика, на сколько Гц увеличивается частота за один тик, Гц 
    uint32_t motor_sp_acceleration_rate = 200; // Коэф разгона шпинделя --//--
} coefficients_t;

enum ScreenState {
    SCR_UNKNOWN = 0,
    SCR_MAIN_MENU,
    SCR_HOME,
    SCR_AUTO,
    SCR_MANU
};