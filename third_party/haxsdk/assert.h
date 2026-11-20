#pragma once

#include <crtdbg.h>

[[noreturn]] void Panic(const char* file, int line, const wchar_t* fmt, ...);

#define HAX_ASSERT(expr) _ASSERTE(expr)
#define HAX_PANIC(expr, fmt, ...) \
    do { \
        if (!(expr)) \
            Panic(__FILE__, __LINE__, fmt, ##__VA_ARGS__); \
    } while (0)
