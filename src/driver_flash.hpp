#pragma once
#include "main.hpp"

extern system_settings_t sys_cfg;

void init_flash();

bool flash_write_next(const system_settings_t &cfg);
bool flash_read_latest(system_settings_t &cfg);
