#include "../../include/haxsdk/core/window.h"

#include <windows.h>

struct WindowData
{
    bool Inited{};
    HWND Hwnd{};
    Rect Client{};
    Vector2 ClientAbsPos{};

    Window::ScalingModel Model = Window::ScalingModel::ScreenH;
    f32 ScaleFactor{};
    f32 ForcedScale{};
    u32 Dpi{};

    bool Minimized{};
    bool Focused{};
};

static WindowData g_Data;

float Window::Scaler()
{
    HAX_ASSERT(g_Data.Inited);
    return g_Data.ScaleFactor;
}

void Window::ForceScale(float val)
{
    HAX_ASSERT(g_Data.Inited);
    g_Data.ForcedScale = val;
}

Rect Window::ClientArea()
{
    HAX_ASSERT(g_Data.Inited);
    return g_Data.Client;
}

bool Window::Minimized()
{
    HAX_ASSERT(g_Data.Inited);
    return g_Data.Minimized;
}

u32 Window::Dpi()
{
    HAX_ASSERT(g_Data.Inited);
    return g_Data.Dpi;
}

Vector2 Window::ClientPos()
{
    HAX_ASSERT(g_Data.Inited);
    return g_Data.ClientAbsPos;
}

void* Window::Handle()
{
    HAX_ASSERT(g_Data.Inited);
    return g_Data.Hwnd;
}

void Window::SetScalingModel(ScalingModel model)
{
    HAX_ASSERT(g_Data.Inited);
    g_Data.Model = model;
}

void Window::Internal::Init(void* hwnd)
{
    HAX_ASSERT(!g_Data.Inited);
    g_Data.Inited = true;

    WindowData& wnd = g_Data;
    wnd.Hwnd = (HWND)hwnd;

    wnd.Dpi = GetDpiForWindow(wnd.Hwnd);
    if (wnd.Dpi == 0) 
        wnd.Dpi = 96;

    Update();
}

void Window::Internal::Update()
{
    HAX_ASSERT(g_Data.Inited);
    WindowData& wnd = g_Data;

    RECT rc;
    GetClientRect(wnd.Hwnd, &rc);
    wnd.Client = Rect::FromFloats(0.f, 0.f, (float)rc.right, (float)rc.bottom);

    POINT pt = { 0, 0 };
    ClientToScreen(wnd.Hwnd, &pt);
    wnd.ClientAbsPos = Vector2((float)pt.x, (float)pt.y);

    wnd.Minimized = (IsIconic(wnd.Hwnd) != 0);
    wnd.Focused = (GetForegroundWindow() == wnd.Hwnd);

    if (wnd.ForcedScale > 0.f)
        wnd.ScaleFactor = wnd.ForcedScale;
    else
    {
        switch (wnd.Model)
        {
            case Window::ScalingModel::None:
                wnd.ScaleFactor = 1.f;
                break;
            case Window::ScalingModel::ScreenH:
            {
                HMONITOR handle = ::MonitorFromWindow(wnd.Hwnd, MONITOR_DEFAULTTONEAREST);
                MONITORINFO mi;
                mi.cbSize = sizeof(mi);
                if (::GetMonitorInfo(handle, &mi))
                {
                    int screenHeight = mi.rcMonitor.bottom - mi.rcMonitor.top;
                    wnd.ScaleFactor = screenHeight / 1080.f;
                }
                break;
            }
            case Window::ScalingModel::Dpi:
                wnd.ScaleFactor = wnd.Dpi / 96.f;
                break;
        }
    }
}

void Window::Internal::Shutdown()
{
    HAX_ASSERT(g_Data.Inited);
    g_Data = {};
}

void Window::Internal::OnResized(int width, int height, bool minimized)
{
    HAX_ASSERT(g_Data.Inited);

    g_Data.Minimized = minimized;
    g_Data.Client = Rect::FromFloats(0.f, 0.f, (float)width, (float)height);
    //g_Data.m_ScaleFactor = (float)height / 1080.f;
}

void Window::Internal::OnMinimizedChanged(bool minimized)
{
    HAX_ASSERT(g_Data.Inited);
    g_Data.Minimized = minimized;
}

void Window::Internal::OnDpiChanged(u32 newDpi)
{
    HAX_ASSERT(g_Data.Inited);
    g_Data.Dpi = newDpi;
}

void Window::Internal::OnMoved()
{
    HAX_ASSERT(g_Data.Inited);

    POINT pt = {0, 0};
    ClientToScreen((HWND)g_Data.Hwnd, &pt);
    g_Data.ClientAbsPos = Vector2((float)pt.x, (float)pt.y);
}