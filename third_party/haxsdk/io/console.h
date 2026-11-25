#pragma once

#include "../types.h"

enum class ConsoleColor : u8
{
    Black       = 0,
    DarkBlue    = 1,
    DarkGreen   = 2,
    DarkCyan    = 3,
    DarkRed     = 4,
    DarkMagenta = 5,
    DarkYellow  = 6,
    Default     = 7,
    DarkGray    = 8,
    Blue        = 9,
    Green       = 10,
    Cyan        = 11,
    Red         = 12,
    Magenta     = 13,
    Yellow      = 14,
    White       = 15
};

namespace Console
{
    void Init();
    void Shutdown();

    void SetTitle(const c16* text);
    void Clear();

    void SetColor(ConsoleColor col);
    void ResetColor();

    void Print(const c16* fmt, ...);
    void PrintColored(ConsoleColor fg, const c16* fmt, ...);
}