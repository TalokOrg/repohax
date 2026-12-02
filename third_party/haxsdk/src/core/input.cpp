#include "../../include/haxsdk/core/input.h"
#include "../../include/haxsdk/core/window.h"
#include "../../include/haxsdk/core/time.h"
#include "../../include/haxsdk/templates/string.h"
#include "../../include/haxsdk/templates/array.h"

#include <windows.h>

struct KeyData
{
    String Name;
    bool Down = false;
    float DownDuration = -1.f;
    float DownDurationPrev = -1.f;
};

struct InputData
{
    bool Inited = false;
    Vector2 MousePos{};
    Vector2 MouseAbsPos{};
    Vector2 MouseDeltaPos{};
    Vector2 MouseDeltaWheel{};

    float LmbDownDuration = -1.f;
    float LmbPrevDownDuration = -1.f;
    bool LmbDown = false;
    bool PrevLmbDown = false;

    KeyData KeysData[256]{};
    Vector<KeyCode> KeysPressedThisFrame{};
    Vector<c16> CharsPressedThisFrame{};
};

static InputData g_Data;

Vector2 Input::MousePos()
{
    HAX_ASSERT(g_Data.Inited);
    return g_Data.MousePos;
}

Vector2 Input::MouseAbsPos()
{
    HAX_ASSERT(g_Data.Inited);
    return g_Data.MouseAbsPos;
}

Vector2 Input::MouseDeltaPos()
{
    HAX_ASSERT(g_Data.Inited);
    return g_Data.MouseDeltaPos;
}

Vector2 Input::MouseDeltaWheel()
{
    HAX_ASSERT(g_Data.Inited);
    return g_Data.MouseDeltaWheel;
}

float Input::MouseDownDuration()
{
    HAX_ASSERT(g_Data.Inited);
    return g_Data.LmbDownDuration;
}

float Input::MousePrevDownDuration()
{
    HAX_ASSERT(g_Data.Inited);
    return g_Data.LmbPrevDownDuration;
}

bool Input::LmbPressed()
{
    HAX_ASSERT(g_Data.Inited);
    return g_Data.LmbDown;
}

bool Input::LmbJustPressed()
{
    HAX_ASSERT(g_Data.Inited);
    return g_Data.LmbDown && !g_Data.PrevLmbDown;
}

bool Input::LmbReleased()
{
    HAX_ASSERT(g_Data.Inited);
    return !g_Data.LmbDown;
}

bool Input::LmbJustReleased()
{
    HAX_ASSERT(g_Data.Inited);
    return !g_Data.LmbDown && g_Data.PrevLmbDown;
}

bool Input::KeyDown(KeyCode vk)
{
    HAX_ASSERT(g_Data.Inited);
    return g_Data.KeysData[(size_t)vk].Down;
}

bool Input::KeyJustDown(KeyCode vk)
{
    HAX_ASSERT(g_Data.Inited);
    return g_Data.KeysData[(size_t)vk].DownDuration == 0.f;
}

bool Input::KeyDownRepeat(KeyCode vk, float delay, float interval)
{
    HAX_ASSERT(g_Data.Inited);
    const KeyData& key = g_Data.KeysData[(size_t)vk];

    if (!key.Down)
        return false;

    if (key.DownDuration == 0.f)
        return true;

    if (key.DownDuration <= delay)
        return false;

    float currentRel = key.DownDuration - delay;
    float prevRel = key.DownDurationPrev - delay;

    int currentStep = (int)(currentRel / interval);
    int prevStep = (prevRel < 0.f) ? -1 : (int)(prevRel / interval);

    return currentStep > prevStep;
}

bool Input::KeyUp(KeyCode vk)
{
    HAX_ASSERT(g_Data.Inited);
    return !g_Data.KeysData[(size_t)vk].Down;
}

bool Input::KeyJustUp(KeyCode vk)
{
    HAX_ASSERT(g_Data.Inited);
    return g_Data.KeysData[(size_t)vk].DownDurationPrev >= 0.f && !g_Data.KeysData[(size_t)vk].Down;
}

WStringView Input::KeyName(KeyCode vk)
{
    HAX_ASSERT(g_Data.Inited);
    return g_Data.KeysData[(size_t)vk].Name.CStr();
}

const Vector<KeyCode>& Input::JustPressedKeys()
{
    HAX_ASSERT(g_Data.Inited);
    return g_Data.KeysPressedThisFrame;
}

const Vector<c16>& Input::JustEnteredChars()
{
    HAX_ASSERT(g_Data.Inited);
    return g_Data.CharsPressedThisFrame;
}

static void UpdateMousePos()
{
    POINT pos{};
    ::GetCursorPos(&pos);
    Vector2 newAbsPos = {(float)pos.x, (float)pos.y};

    g_Data.MouseDeltaPos = newAbsPos - g_Data.MouseAbsPos;
    g_Data.MouseAbsPos = newAbsPos;
    g_Data.MousePos = newAbsPos - Window::ClientPos();
}

void Input::Internal::Init()
{
    HAX_ASSERT(!g_Data.Inited);
    g_Data.Inited = true;

    UpdateMousePos();
    UpdateKeyNames(::GetKeyboardLayout(0));
}

void Input::Internal::UpdateMouse()
{
    UpdateMousePos();
    g_Data.PrevLmbDown = g_Data.LmbDown;
    g_Data.MouseDeltaWheel = {};
    g_Data.LmbPrevDownDuration = g_Data.LmbDownDuration;
    if (g_Data.LmbDownDuration >= 0.f)
        g_Data.LmbDownDuration += Time::Delta();
}

void Input::Internal::ClearPressed()
{
    g_Data.CharsPressedThisFrame.Clear();
    g_Data.KeysPressedThisFrame.Clear();
}

void Input::Internal::UpdateKeyboard()
{
    for (u32 vk = 0; vk < 256; ++vk)
    {
        float& downDuration = g_Data.KeysData[vk].DownDuration;
        g_Data.KeysData[vk].DownDurationPrev = downDuration;
        downDuration = g_Data.KeysData[vk].Down ? (downDuration < 0.f ? 0.f : (downDuration + Time::Delta())) : -1.f;
    }
}

void Input::Internal::UpdateKeyNames(void* hkl)
{
    HAX_ASSERT(g_Data.Inited);

    HKL layout = (HKL)hkl;
    g_Data.KeysData[0].Name = L"None";

    for (u32 vk = 1; vk < 256; ++vk)
    {
        wchar_t buffer[64] = { 0 };
        bool nameFound = false;

        if ((vk >= '0' && vk <= '9') || (vk >= 'A' && vk <= 'Z') || 
            (vk >= VK_OEM_1 && vk <= VK_OEM_8) || vk == VK_OEM_102)
        {
            u32 scanCode = ::MapVirtualKeyExW(vk, MAPVK_VK_TO_VSC, layout);
            BYTE keyboardState[256] = { 0 };
            wchar_t uniBuffer[8] = { 0 };

            ::ToUnicodeEx(VK_SPACE, ::MapVirtualKeyExW(VK_SPACE, MAPVK_VK_TO_VSC, layout), keyboardState, uniBuffer, 8, 0, layout);

            int res = ::ToUnicodeEx(vk, scanCode, keyboardState, uniBuffer, 8, 0, layout);

            if (res > 0) 
            {
                uniBuffer[res] = L'\0';
                ::CharUpperW(uniBuffer);

                wsprintf(buffer, L"%s", uniBuffer);
                nameFound = true;
            }
        }

        if (!nameFound)
        {
            u32 scanCode = ::MapVirtualKeyExW(vk, MAPVK_VK_TO_VSC, layout);
            long lParam = (scanCode << 16);

            if (vk >= VK_PRIOR && vk <= VK_HELP)                        lParam |= (1 << 24);
            if (vk >= VK_LWIN  && vk <= VK_APPS)                        lParam |= (1 << 24);
            if (vk == VK_DIVIDE || vk == VK_RCONTROL || vk == VK_RMENU) lParam |= (1 << 24);

            if (::GetKeyNameTextW(lParam, buffer, 64) < 1)
            {
                wsprintf(buffer, L"Key%d", vk);
            }
        }

        g_Data.KeysData[vk].Name.Clear();
        g_Data.KeysData[vk].Name.Append(buffer);
    }
}

void Input::Internal::UpdateKeyboardInputs()
{
    HAX_ASSERT(g_Data.Inited);

    for (u32 vk = 0; vk < 256; ++vk)
    {
        float& downDuration = g_Data.KeysData[vk].DownDuration;
        g_Data.KeysData[vk].DownDurationPrev = downDuration;
        downDuration = g_Data.KeysData[vk].Down ? (downDuration < 0.f ? 0.f : (downDuration + Time::Delta())) : -1.f;
    }
}

void Input::Internal::Shutdown()
{
    HAX_ASSERT(g_Data.Inited);
    g_Data = {};
}

void Input::Internal::OnLmbDown()
{
    g_Data.LmbDown = true;
    g_Data.LmbDownDuration = 0.f;
}

void Input::Internal::OnLmbUp()
{
    g_Data.LmbDown = false;
    g_Data.LmbDownDuration = -1.f;
}

void Input::Internal::OnMouseScrollX(float delta)
{
    g_Data.MouseDeltaWheel.X = delta;
}

void Input::Internal::OnMouseScrollY(float delta)
{
    g_Data.MouseDeltaWheel.Y = delta;
}

void Input::Internal::OnKeyChanged(KeyCode vk, bool down)
{
    if (down)
        g_Data.KeysPressedThisFrame.PushBack(vk);

    g_Data.KeysData[(u64)vk].Down = down;

    if (vk == KeyCode::Shift)
    {
        g_Data.KeysData[VK_LSHIFT].Down = (GetKeyState(VK_LSHIFT) & 0x8000) != 0;
        g_Data.KeysData[VK_RSHIFT].Down = (GetKeyState(VK_RSHIFT) & 0x8000) != 0;
    }
    else if (vk == KeyCode::Control)
    {
        g_Data.KeysData[VK_LCONTROL].Down = (GetKeyState(VK_LCONTROL) & 0x8000) != 0;
        g_Data.KeysData[VK_RCONTROL].Down = (GetKeyState(VK_RCONTROL) & 0x8000) != 0;
    }
    else if (vk == KeyCode::Alt)
    {
        g_Data.KeysData[VK_LMENU].Down = (GetKeyState(VK_LMENU) & 0x8000) != 0;
        g_Data.KeysData[VK_RMENU].Down = (GetKeyState(VK_RMENU) & 0x8000) != 0;
    }
}

void Input::Internal::OnCharPressed(c16 sym)
{
    g_Data.CharsPressedThisFrame.PushBack(sym);
}