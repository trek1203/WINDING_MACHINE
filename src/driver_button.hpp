#pragma once
#include "main.hpp"

#define BUTTON_STATE() ((GPIOA->IDR & (1U << 0)) == 0) 