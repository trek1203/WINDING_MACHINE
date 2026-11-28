#pragma once
#include "main.hpp"

#define SW_START (1U << 0)
#define SW_LIMIT (1U << 1)
#define SW_LIMIT_PRESSED (1U << 2)
#define SW_LIMIT_RELEASED (1U << 3)
#define SW_LIMIT_ABORT     (1UL << 4)

extern std::atomic<bool> start_button_pressed_flag; // Атомарный флаг нажатия START
extern std::atomic<bool> estop_active; // Флаг нажатия аварийного грибка

void init_estop(); // Инициализация аварийного грибка
void init_switch();
