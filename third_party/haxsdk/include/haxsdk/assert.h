#pragma once

#include <crtdbg.h>

struct SourceFile 
{
    const char* Name;

    consteval SourceFile(const char* path) : Name(path) {
        for (const char* p = path; *p; ++p) {
            if (*p == '\\' || *p == '/') {
                Name = p + 1;
            }
        }
    }
};

[[noreturn]] void Panic(SourceFile file, int line, const wchar_t* fmt, ...);

#define HAX_ASSERT(expr) _ASSERTE(expr)
#define HAX_PANIC(expr, fmt, ...) \
    do { \
        if (!(expr)) \
            Panic(SourceFile(__FILE__), __LINE__, fmt, ##__VA_ARGS__); \
    } while (0)
