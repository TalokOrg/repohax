#pragma once

#include "../types.h"
#include "../templates/string.h"

enum class KeyCode : u8
{
    None = 0x0,
    // Мышь (Mouse Buttons)
    LeftMouse        = 0x01,
    RightMouse       = 0x02,
    Cancel           = 0x03,
    MiddleMouse      = 0x04,
    XButton1         = 0x05,
    XButton2         = 0x06,

    // Системные и управляющие (System & Control)
    BackSpace        = 0x08,
    Tab              = 0x09,
    Clear            = 0x0C,
    Enter            = 0x0D,
    Shift            = 0x10,
    Control          = 0x11,
    Alt              = 0x12,
    Pause            = 0x13,
    CapsLock         = 0x14,
    Escape           = 0x1B,
    Space            = 0x20,

    // Навигация и экран (Navigation & Screen)
    PageUp           = 0x21,
    PageDown         = 0x22,
    End              = 0x23,
    Home             = 0x24,
    LeftArrow        = 0x25,
    UpArrow          = 0x26,
    RightArrow       = 0x27,
    DownArrow        = 0x28,
    Select           = 0x29,
    Print            = 0x2A,
    Execute          = 0x2B,
    PrintScreen      = 0x2C,
    Insert           = 0x2D,
    Delete           = 0x2E,
    Help             = 0x2F,

    // Цифры сверху клавиатуры (Main Alpha-Numeric 0-9)
    Num0 = 0x30, Num1 = 0x31, Num2 = 0x32, Num3 = 0x33, Num4 = 0x34, 
    Num5 = 0x35, Num6 = 0x36, Num7 = 0x37, Num8 = 0x38, Num9 = 0x39,

    // Буквы (A-Z)
    A = 0x41, B = 0x42, C = 0x43, D = 0x44, E = 0x45, F = 0x46, G = 0x47, 
    H = 0x48, I = 0x49, J = 0x4A, K = 0x4B, L = 0x4C, M = 0x4D, N = 0x4E, 
    O = 0x4F, P = 0x50, Q = 0x51, R = 0x52, S = 0x53, T = 0x54, U = 0x55, 
    V = 0x56, W = 0x57, X = 0x58, Y = 0x59, Z = 0x5A,

    // Системные клавиши Windows
    LeftWin          = 0x5B,
    RightWin         = 0x5C,
    Apps             = 0x5D,
    Sleep            = 0x5F,

    // Цифровая панель (Numpad)
    Numpad0          = 0x60,
    Numpad1          = 0x61,
    Numpad2          = 0x62,
    Numpad3          = 0x63,
    Numpad4          = 0x64,
    Numpad5          = 0x65,
    Numpad6          = 0x66,
    Numpad7          = 0x67,
    Numpad8          = 0x68,
    Numpad9          = 0x69,
    Multiply         = 0x6A, // Numpad *
    Add              = 0x6B, // Numpad +
    Separator        = 0x6C,
    Subtract         = 0x6D, // Numpad -
    Decimal          = 0x6E, // Numpad .
    Divide           = 0x6F, // Numpad /

    // Функциональные клавиши (Function Keys)
    F1  = 0x70, F2  = 0x71, F3  = 0x72, F4  = 0x73, F5  = 0x74, F6  = 0x75, 
    F7  = 0x76, F8  = 0x77, F9  = 0x78, F10 = 0x79, F11 = 0x7A, F12 = 0x7B,
    F13 = 0x7C, F14 = 0x7D, F15 = 0x7E, F16 = 0x7F, F17 = 0x80, F18 = 0x81, 
    F19 = 0x82, F20 = 0x83, F21 = 0x84, F22 = 0x85, F23 = 0x86, F24 = 0x87,

    // Режимы блокировки (Locks)
    NumLock          = 0x90,
    ScrollLock       = 0x91,

    // Модификаторы (Раздельные Левые/Правые)
    LeftShift        = 0xA0,
    RightShift       = 0xA1,
    LeftControl      = 0xA2,
    RightControl     = 0xA3,
    LeftAlt          = 0xA4,
    RightAlt         = 0xA5,
    
    // OEM Знаки пунктуации (зависят от языковой раскладки, указаны стандартные для US/RU)
    Semicolon        = 0xBA, // ';:' (в RU — буква 'Ж')
    Plus             = 0xBB, // '=+'
    Comma            = 0xBC, // ',<' (в RU — буква 'Б')
    Minus            = 0xBD, // '-_'
    Period           = 0xBE, // '.>' (в RU — буква 'Ю')
    Slash            = 0xBF, // '/?' (в RU — '.' и ',')
    Tilde            = 0xC0, // '`~' (в RU — буква 'Ё')
    LeftBracket      = 0xDB, // '[{' (в RU — буква 'Х')
    Backslash        = 0xDC, // '\|'
    RightBracket     = 0xDD, // ']}' (в RU — буква 'Ъ')
    Quotes           = 0xDE  // '"'' (в RU — буква 'Э')
};

namespace Input
{
    Vector2 MousePos();
    Vector2 MouseAbsPos();
    Vector2 MouseDeltaPos();
    Vector2 MouseDeltaWheel();
    f32 MousePrevDownDuration();
    f32 MouseDownDuration();

    bool LmbPressed();
    bool LmbJustPressed();
    bool LmbReleased();
    bool LmbJustReleased();

    bool KeyDown(KeyCode vk);
    bool KeyJustDown(KeyCode vk);
    bool KeyDownRepeat(KeyCode vk, f32 delay = 0.5f, f32 interval = 0.033f);
    bool KeyUp(KeyCode vk);
    bool KeyJustUp(KeyCode vk);
    WStringView KeyName(KeyCode vk);
    const Vector<KeyCode>& JustPressedKeys();
    const Vector<c16>& JustEnteredChars();

    namespace Internal
    {
        void Init();
        void UpdateMouse();
        void ClearPressed();
        void UpdateKeyboard();
        void Shutdown();
        void UpdateKeyNames(void* hkl);
        void UpdateKeyboardInputs();

        void OnLmbDown();
        void OnLmbUp();
        void OnMouseScrollX(f32 delta);
        void OnMouseScrollY(f32 delta);
        void OnKeyChanged(KeyCode key, bool down);
        void OnCharPressed(c16 sym);
    }
}