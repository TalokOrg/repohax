#include "../../include/haxsdk/io/console.h"
#include "../../include/haxsdk/types.h"

#include <windows.h>
#include <cstdio>
#include <cstdarg>

struct ConsoleState
{
    HANDLE OsHandle   = INVALID_HANDLE_VALUE;
    WORD   DefaultAttr = static_cast<WORD>(ConsoleColor::Default);
    bool   OwnsConsole = false;
    bool   Inited = false;
};

static ConsoleState g_State;

static void PrintV(const c16* fmt, va_list args)
{
    if (!g_State.Inited || g_State.OsHandle == INVALID_HANDLE_VALUE || !fmt)
        return;

    c16 buf[256];
    int len = _vsnwprintf_s(buf, ARRAYSIZE(buf), _TRUNCATE, (const c16*)fmt, args);
    if (len <= 0)
        return;

    DWORD written = 0;
    WriteConsoleW(g_State.OsHandle, buf, static_cast<DWORD>(len), &written, nullptr);
}

namespace Console
{
    void Init()
    {
        if (g_State.Inited)
            return;

        if (GetConsoleWindow() == nullptr)
        {
            if (AllocConsole())
            {
                g_State.OwnsConsole = true;
            }
            else if (GetLastError() == ERROR_ACCESS_DENIED)
            {
                g_State.OwnsConsole = false;
            }
            else
            {
                return;
            }
        }
        else
        {
            g_State.OwnsConsole = false;
        }

        g_State.OsHandle = ::CreateFileW(
            L"CONOUT$",
            GENERIC_READ | GENERIC_WRITE,
            FILE_SHARE_READ | FILE_SHARE_WRITE,
            nullptr,
            OPEN_EXISTING,
            0,
            nullptr
        );

        if (g_State.OsHandle == INVALID_HANDLE_VALUE || g_State.OsHandle == nullptr)
        {
            if (g_State.OwnsConsole)
            {
                FreeConsole();
                g_State.OwnsConsole = false;
            }
            return;
        }

        CONSOLE_SCREEN_BUFFER_INFO csbi;
        if (GetConsoleScreenBufferInfo(g_State.OsHandle, &csbi))
        {
            g_State.DefaultAttr = csbi.wAttributes;
        }

        if (g_State.OwnsConsole)
        {
            HWND hwnd = GetConsoleWindow();
            if (hwnd)
            {
                HMENU hmenu = GetSystemMenu(hwnd, FALSE);
                if (hmenu)
                {
                    EnableMenuItem(hmenu, SC_CLOSE, MF_BYCOMMAND | MF_DISABLED | MF_GRAYED);
                }
            }
        }

        g_State.Inited = true;
    }

    void Shutdown()
    {
        if (!g_State.Inited)
            return;

        if (g_State.OsHandle != INVALID_HANDLE_VALUE && g_State.OsHandle != nullptr)
        {
            SetConsoleTextAttribute(g_State.OsHandle, g_State.DefaultAttr);
        }

        if (g_State.OwnsConsole)
        {
            FreeConsole();
            g_State.OwnsConsole = false;
        }

        g_State.OsHandle   = INVALID_HANDLE_VALUE;
        g_State.Inited = false;
    }

    void SetTitle(const c16* text)
    {
        if (!g_State.Inited || !text)
            return;

        SetConsoleTitleW(reinterpret_cast<const c16*>(text));
    }

    void Clear()
    {
        if (!g_State.Inited || g_State.OsHandle == INVALID_HANDLE_VALUE)
            return;

        CONSOLE_SCREEN_BUFFER_INFO csbi;
        if (!GetConsoleScreenBufferInfo(g_State.OsHandle, &csbi))
            return;

        DWORD cells   = static_cast<DWORD>(csbi.dwSize.X) * static_cast<DWORD>(csbi.dwSize.Y);
        COORD topLeft = { 0, 0 };
        DWORD written = 0;

        FillConsoleOutputCharacterW(g_State.OsHandle, L' ', cells, topLeft, &written);
        FillConsoleOutputAttribute(g_State.OsHandle, g_State.DefaultAttr, cells, topLeft, &written);
        SetConsoleCursorPosition(g_State.OsHandle, topLeft);
    }

    void SetColor(ConsoleColor col)
    {
        if (!g_State.Inited || g_State.OsHandle == INVALID_HANDLE_VALUE)
            return;

        WORD bg = g_State.DefaultAttr & 0xF0;
        WORD fg = static_cast<WORD>(col) & 0x0F;
        SetConsoleTextAttribute(g_State.OsHandle, bg | fg);
    }

    void ResetColor()
    {
        if (!g_State.Inited || g_State.OsHandle == INVALID_HANDLE_VALUE)
            return;

        SetConsoleTextAttribute(g_State.OsHandle, g_State.DefaultAttr);
    }

    void Print(const c16* fmt, ...)
    {
        va_list args;
        va_start(args, fmt);
        PrintV(fmt, args);
        va_end(args);
    }

    void PrintColored(ConsoleColor fg, const c16* fmt, ...)
    {
        SetColor(fg);

        va_list args;
        va_start(args, fmt);
        PrintV(fmt, args);
        va_end(args);

        ResetColor();
    }
}