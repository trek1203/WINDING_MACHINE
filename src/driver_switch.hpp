#pragma once
#include "main.hpp"

#define SW_START (1U << 0)
#define SW_LIMIT (1U << 1)
#define SW_LIMIT_PRESSED (1U << 2)
#define SW_LIMIT_RELEASED (1U << 3)




void init_switch();
