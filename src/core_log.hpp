#pragma once
#include "main.hpp"

#define LOG_LEVEL_NONE  0
#define LOG_LEVEL_ERROR 1
#define LOG_LEVEL_WARN  2
#define LOG_LEVEL_INFO  3
#define LOG_LEVEL_DEBUG 4

// Определяет уровенб логирования
#ifndef CURRENT_LOG_LEVEL
#define CURRENT_LOG_LEVEL LOG_LEVEL_DEBUG
#endif

// Цветовые ANSI-коды для терминала
#define LOG_COLOR_E   "\x1B[31m" // Красный
#define LOG_COLOR_W   "\x1B[33m" // Желтый
#define LOG_COLOR_I   "\x1B[32m" // Зеленый
#define LOG_COLOR_D   "\x1B[36m" // Циан
#define LOG_COLOR_RST "\x1B[0m"

void init_LOG();
void log_write(const char *color, const char *level, const char *tag, const char *format, ...);

#if (CURRENT_LOG_LEVEL >= LOG_LEVEL_ERROR)
#define LOG_E(tag, fmt, ...) log_write(LOG_COLOR_E, "E", tag, fmt, ##__VA_ARGS__)
#else 
#define LOG_E(tag, fmt, ...) do {} while(0)
#endif

#if (CURRENT_LOG_LEVEL >= LOG_LEVEL_WARN)
#define LOG_W(tag, fmt, ...) log_write(LOG_COLOR_W, "W", tag, fmt, ##__VA_ARGS__)
#else
#define LOG_W(tag, fmt, ...) do {} while(0)
#endif

#if (CURRENT_LOG_LEVEL >= LOG_LEVEL_INFO)
#define LOG_I(tag, fmt, ...) log_write(LOG_COLOR_I, "I", tag, fmt, ##__VA_ARGS__)
#else
#define LOG_I(tag, fmt, ...) do {} while(0)
#endif

#if (CURRENT_LOG_LEVEL >= LOG_LEVEL_DEBUG)
#define LOG_D(tag, fmt, ...) log_write(LOG_COLOR_D, "D", tag, fmt, ##__VA_ARGS__)
#else
#define LOG_D(tag, fmt, ...) do {} while(0)
#endif