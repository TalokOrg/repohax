#include "../pch.h"

#include <src/storage.h>

static HCURSOR    Hooked_SetCursor(HCURSOR cursor);
static BOOL       Hooked_GetCursorPos(LPPOINT lpPoint);
static int        Hooked_ShowCursor(BOOL bShow);
static BOOL       Hooked_ClipCursor(const RECT* lpRect);
static BOOL       Hooked_SetCursorPos(int x, int y);
static LRESULT    Hooked_Wndproc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
static BOOL       Hooked_TerminateProcess(HANDLE handle, UINT exitCode);

static decltype(&Hooked_SetCursor) g_SetCursorHook;
static decltype(&Hooked_GetCursorPos) g_GetCursorPosHook;
static decltype(&Hooked_ShowCursor) g_ShowCursorHook;
static decltype(&Hooked_ClipCursor) g_ClipCursorHook;
static decltype(&Hooked_SetCursorPos) g_SetCursorPosHook;
static decltype(&Hooked_Wndproc) g_WndProcHook;
static decltype(&Hooked_TerminateProcess) g_TerminateProcessHook;

static bool                 g_ForceCursorVisible;
static bool                 g_OrigCursorVisible;
static bool                 g_ForceCursorUnclip;
static bool                 g_OrigCursorUnclip;
static bool                 g_ForceCustomCursorTex;
static ::Optional<POINT> g_LockedCursorPos;
static ::Optional<RECT>  g_OrigClipArea;
static HCURSOR              g_OrigMouseTexture;
static bool                 g_MenuVisible;
static ::Vector<void*>   g_Hooks;

static void             OpenMenu();
static void             CloseMenu();

static void Hook(void* ptr, void* detour, void*& out, const char* name)
{
    MH_STATUS res = MH_CreateHook(ptr, detour, &out);
    HAX_PANIC(res == MH_OK, L"Failed to hook %hs. Error %d", name, (int)res);
    MH_QueueEnableHook(ptr);
    g_Hooks.PushBack(ptr);
}

static void HookModuleProc(HMODULE module, const char* procName, void* procHook, void*& out)
{
    void* procPtr = ::GetProcAddress(module, procName);
    HAX_PANIC(procPtr != nullptr, L"Proc %s not found", procName);
    Hook(procPtr, procHook, out, procName);
}

void HookWinProcs()
{
    g_Hooks.Reserve(16);

    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    HookModuleProc(user32, "SetCursor",         Hooked_SetCursor,        *(void**)&g_SetCursorHook);
    HookModuleProc(user32, "ClipCursor",        Hooked_ClipCursor,       *(void**)&g_ClipCursorHook);
    HookModuleProc(user32, "GetCursorPos",      Hooked_GetCursorPos,     *(void**)&g_GetCursorPosHook);
    HookModuleProc(user32, "ShowCursor",        Hooked_ShowCursor,       *(void**)&g_ShowCursorHook);
    HookModuleProc(user32, "SetCursorPos",      Hooked_SetCursorPos,     *(void**)&g_SetCursorPosHook);

    void* wndProc = (void*)GetWindowLongPtrW(S->Hwnd, GWLP_WNDPROC);
    Hook(wndProc, Hooked_Wndproc, *(void**)&g_WndProcHook, "Wndproc");

    HMODULE kernel32 = GetModuleHandleA("kernel32.dll");
    HookModuleProc(kernel32, "TerminateProcess", Hooked_TerminateProcess, *(void**)&g_TerminateProcessHook);

    MH_ApplyQueued();
}

void UnhookWinProcs()
{
    for (void* ptr : g_Hooks)
        MH_QueueDisableHook(ptr);

    MH_ApplyQueued();
}

static HCURSOR WINAPI Hooked_SetCursor(HCURSOR icon)
{
    if (g_ForceCustomCursorTex)
    {
        g_OrigMouseTexture = icon;
        if (auto opt = Cursor::OsHandle())
            icon = (HCURSOR)*opt;
    }

    return g_SetCursorHook(icon);
}

static BOOL WINAPI Hooked_GetCursorPos(LPPOINT lpPoint)
{
    ::Optional<POINT> lockedPos = g_LockedCursorPos;
    if (!S->IgnoreCursorLock && lockedPos.HasValue())
    {
        *lpPoint = lockedPos.Value();
        return TRUE;
    }

    return g_GetCursorPosHook(lpPoint);
}

static int WINAPI Hooked_ShowCursor(BOOL bShow)
{
    if (g_ForceCursorVisible)
    {
        g_OrigCursorVisible = bShow;
        return bShow ? 1 : -1;
    }

    return g_ShowCursorHook(bShow);
}

static BOOL WINAPI Hooked_ClipCursor(const RECT* lpRect)
{
    if (g_ForceCursorUnclip)
    {
        g_OrigClipArea.Reset();
        if (lpRect)
            g_OrigClipArea = *lpRect;

        lpRect = nullptr;
    }

    return g_ClipCursorHook(lpRect);
}

static BOOL WINAPI Hooked_SetCursorPos(int x, int y)
{
    if (g_LockedCursorPos.HasValue())
        return TRUE;

    return g_SetCursorPosHook(x, y);
}

static bool IsSystemKey(int vKey)
{
    return (vKey >= 0x10 && vKey <= 0x12) || 
        (vKey >= 0xA0 && vKey <= 0xA5) || 
        vKey == 0x5B || vKey == 0x5C;
}

//static SHORT WINAPI Hooked_GetAsyncKeyState(int vKey)
//{
//    if (S->BlockGameInput && !IsSystemKey(vKey))
//        return 0;
//
//    return g_GetAsyncKeyStateHook(vKey);
//}
//
//static SHORT WINAPI Hooked_GetKeyState(int vKey)
//{
//    if (S->BlockGameInput&& !IsSystemKey(vKey))
//        return 0;
//
//    return g_GetKeyStateHook(vKey);
//}
//
//static BOOL WINAPI Hooked_GetKeyboardState(PBYTE lpKeyState)
//{
//    BOOL result = g_GetKeyboardStateHook(lpKeyState);
//
//    if (S->BlockGameInput)
//        memset(lpKeyState, 0, 256);
//
//    return result;
//}

//static void HandleMessage(MSG* msg)
//{
//    if (msg->message == WM_USER)
//        g_MenuVisible ? CloseMenu() : OpenMenu();
//
//    if (msg->message == WM_KEYDOWN && msg->wParam == VK_END)
//        ::SetEvent(S->ExitEvent);
//
//    if (::Gui::HandleWndMsg(msg->hwnd, msg->message, msg->wParam, msg->lParam))
//        msg->message = WM_NULL;
//
//    if (S->BlockGameInput)
//    {
//        switch (msg->message)
//        {
//        case WM_XBUTTONDOWN:
//        case WM_XBUTTONUP:
//        case WM_XBUTTONDBLCLK:
//        case WM_LBUTTONDOWN:
//        case WM_RBUTTONDOWN:
//        case WM_MBUTTONDOWN:
//        case WM_LBUTTONUP:
//        case WM_RBUTTONUP:
//        case WM_MBUTTONUP:
//        case WM_LBUTTONDBLCLK:
//        case WM_RBUTTONDBLCLK:
//        case WM_MBUTTONDBLCLK:
//        //case WM_INPUT:
//        case WM_POINTERDOWN:
//        case WM_POINTERUP:
//            msg->message = WM_NULL;
//            break;
//        case WM_MOUSEMOVE:
//            msg->wParam &= ~(MK_LBUTTON | MK_RBUTTON | MK_MBUTTON | MK_XBUTTON1 | MK_XBUTTON2);
//            break;
//        case WM_POINTERUPDATE:
//            msg->wParam &= ~0x00100000; 
//            break;
//        }
//    }
//}

//static BOOL WINAPI Hooked_PeekMessageA(LPMSG lpMsg, HWND  hWnd, UINT  wMsgFilterMin, UINT  wMsgFilterMax, UINT  wRemoveMsg)
//{
//    if (!g_PeekMessageAHook(lpMsg, hWnd, wMsgFilterMin, wMsgFilterMax, wRemoveMsg))
//        return FALSE;
//
//    if (lpMsg != nullptr)
//        HandleMessage(lpMsg);
//
//    return TRUE;
//}
//
//static BOOL WINAPI Hooked_PeekMessageW(LPMSG lpMsg, HWND hWnd, UINT wMsgFilterMin, UINT wMsgFilterMax, UINT wRemoveMsg)
//{
//    BOOL ret = g_PeekMessageWHook(lpMsg, hWnd, wMsgFilterMin, wMsgFilterMax, wRemoveMsg);
//
//    if (!ret)
//        return FALSE;
//
//    if (lpMsg != nullptr)
//        HandleMessage(lpMsg);
//
//    return ret;
//}
//
//static BOOL WINAPI Hooked_GetMessageW(LPMSG lpMsg, HWND  hWnd, UINT wMsgFilterMin, UINT  wMsgFilterMax)
//{
//    BOOL ret = g_GetMessageWHook(lpMsg, hWnd, wMsgFilterMin, wMsgFilterMax);
//    if (ret <= 0)
//        return ret;
//
//    if (lpMsg != nullptr)
//        HandleMessage(lpMsg);
//
//    return ret;
//}
//
static LRESULT Hooked_Wndproc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    if (uMsg == WM_USER)
        g_MenuVisible ? CloseMenu() : OpenMenu();

    if (uMsg == WM_KEYDOWN && wParam == VK_END)
    {
        if (g_MenuVisible)
            CloseMenu();
        S->Shutdown = true;
        ::SetEvent(S->ExitEvent);
    }

    if (Core::HandleMessage(hWnd, uMsg, wParam, lParam))
        return 0;

    if (S->BlockGameInput)
    {
        switch (uMsg)
        {
        case WM_XBUTTONDOWN:
        case WM_XBUTTONUP:
        case WM_XBUTTONDBLCLK:
        case WM_LBUTTONDOWN:
        case WM_RBUTTONDOWN:
        case WM_MBUTTONDOWN:
        case WM_LBUTTONUP:
        case WM_RBUTTONUP:
        case WM_MBUTTONUP:
        case WM_LBUTTONDBLCLK:
        case WM_RBUTTONDBLCLK:
        case WM_MBUTTONDBLCLK:
        case WM_INPUT:
        case WM_POINTERDOWN:
        case WM_POINTERUP:
            return 0;
        case WM_MOUSEMOVE:
            wParam &= ~(MK_LBUTTON | MK_RBUTTON | MK_MBUTTON | MK_XBUTTON1 | MK_XBUTTON2);
            break;
        case WM_POINTERUPDATE:
            wParam &= ~0x00100000;
            break;
        }
    }

    return g_WndProcHook(hWnd, uMsg, wParam, lParam);
}

static BOOL Hooked_TerminateProcess(HANDLE handle, UINT exitCode)
{
    Core::Log(L"Saving ini...");
    Ini::Save();
    Core::FlushLog();

    return g_TerminateProcessHook(handle, exitCode);
}

static void OpenMenu()
{
    S->MenuVisible = true;
    POINT pos;
    ::GetCursorPos(&pos);

    if (!g_ForceCursorVisible)
    {
        int count = ::ShowCursor(TRUE);
        g_OrigCursorVisible = count > 0;

        while (count != 0)
            count = ::ShowCursor(count > 0 ? FALSE : TRUE);

        g_ForceCursorVisible = true;
    }

    if (!g_ForceCustomCursorTex)
    {
        g_OrigMouseTexture = ::GetCursor();
        if (auto opt = Cursor::OsHandle())
            ::SetCursor((HCURSOR)*opt);
        g_ForceCustomCursorTex = true;
    }

    if (!g_ForceCursorUnclip)
    {
        RECT clipArea;
        if (::GetClipCursor(&clipArea))
            g_OrigClipArea = clipArea;

        ::ClipCursor(nullptr);

        g_ForceCursorUnclip = true;
    }

    if (S->LastCursorPos.HasValue())
    {
        POINT pt = S->LastCursorPos.Value();
        ::ClientToScreen((HWND)S->Hwnd, &pt);
        SetCursorPos(pt.x, pt.y);
    }

    g_LockedCursorPos = pos;

    S->BlockGameInput = true;
    g_MenuVisible = true;
}

static void CloseMenu()
{
    S->MenuVisible = false;

    g_LockedCursorPos.Reset();

    POINT pt;
    ::GetCursorPos(&pt);
    ::ScreenToClient((HWND)S->Hwnd, &pt);
    S->LastCursorPos = pt;

    if (g_ForceCursorVisible)
    {
        g_ForceCursorVisible = false;

        int count = ::ShowCursor(TRUE);
        while (count != 0) 
            count = ::ShowCursor(count > 0 ? FALSE : TRUE);

        if (!g_OrigCursorVisible)
            ::ShowCursor(FALSE);
    }

    if (g_ForceCustomCursorTex)
    {
        g_ForceCustomCursorTex = false;
        ::SetCursor(g_OrigMouseTexture);
    }

    g_ForceCursorUnclip = false;
    ::ClipCursor(g_OrigClipArea.HasValue() ? &g_OrigClipArea.Value() : nullptr);

    S->BlockGameInput = false;
    g_MenuVisible = false;


}