#include "../../include/haxsdk/core/core.h"
#include "../../include/haxsdk/core/time.h"
#include "../../include/haxsdk/core/window.h"
#include "../../include/haxsdk/core/input.h"
#include "../../include/haxsdk/core/texture.h"
#include "../../include/haxsdk/core/font.h"
#include "../../include/haxsdk/core/cursor.h"
#include "../../include/haxsdk/gui/gui.h"
#include "../../include/haxsdk/templates/array.h"
#include "../graphics/gfx_command.h"

#include <windows.h>
#include <combaseapi.h>
#include <winuser.h>

#include <atomic>

struct WndMsg
{
    void*   Hwnd;
    u32      Msg;
    uptr     WParam;
    u64      LParam;
};

struct WndMsgBuffer
{
    static constexpr usize kCapacity = 64;
    static constexpr usize kMask = kCapacity - 1;

    void Write(const WndMsg& msg)
    {
        usize index = m_Write.load(std::memory_order_relaxed);
        m_Buffer[index] = msg;

        usize next = (index + 1) & kMask;
        m_Write.store(next, std::memory_order_release);
    }

    bool Read(WndMsg& out)
    {
        usize read = m_Read.load(std::memory_order_relaxed);
        usize write = m_Write.load(std::memory_order_acquire);

        if (read == write)
            return false;

        out = m_Buffer[read];
        m_Read.store((read + 1) & kMask, std::memory_order_release);
        return true;
    }

    Array<WndMsg, kCapacity>            m_Buffer;
    alignas(64) std::atomic<usize>     m_Read = 0;
    alignas(64) std::atomic<usize>     m_Write = 0;
};

static WndMsgBuffer g_MsgBuffer;
static bool g_Inited;

void Core::Init(void* hwnd)
{
    Time::Internal::Init();
    Window::Internal::Init(hwnd);
    Texture::Internal::Init();
    Input::Internal::Init();
    Gui::Internal::Init();
    Font::Internal::Init();
    Cursor::Internal::Init();

    g_Inited = true;
}

bool Core::Inited()
{
    return g_Inited;
}

void Core::Shutdown()
{
    Time::Internal::Shutdown();
    Window::Internal::Shutdown();
    Input::Internal::Shutdown();
    Cursor::Internal::Shutdown();
    Font::Internal::Shutdown();
    Texture::Internal::Shutdown();
    Gui::Internal::Shutdown();

    g_Inited = false;
}

static void ProcessWndMsgs()
{
    WndMsg message;
    while (g_MsgBuffer.Read(message))
    {
        u32 msg = message.Msg;
        u64 lParam = message.LParam;
        u64 vk = message.WParam;

        switch (msg)
        {
            /*case WM_MOVE:
                viewport.AbsPos.X = (float)(short)LOWORD(lParam);
                viewport.ScreenPos.Y = (float)(short)HIWORD(lParam);
                break;*/
            case WM_SIZE:
                Window::Internal::OnResized((int)LOWORD(lParam), (int)HIWORD(lParam), vk == SIZE_MINIMIZED);
                break;
            case WM_INPUTLANGCHANGE:
                Input::Internal::UpdateKeyNames((void*)lParam);
                break;
            /*case WM_MOUSEMOVE:
            {
                Vector2 newPos = Vector2((float)GET_X_LPARAM(message.LParam), (float)GET_Y_LPARAM(message.LParam));
                mouse.DeltaPos += (newPos - mouse.Pos);
                mouse.Pos = newPos;
                break;
            }*/
            case WM_LBUTTONDBLCLK:
            case WM_LBUTTONDOWN:
                Input::Internal::OnLmbDown();
                break;
            case WM_POINTERDOWN:
                if (IS_POINTER_FIRSTBUTTON_WPARAM(vk))
                    Input::Internal::OnLmbDown();
                break;
            case WM_LBUTTONUP:
            case WM_POINTERUP:
                Input::Internal::OnLmbUp();
                break;
            case WM_MOUSEWHEEL:
                Input::Internal::OnMouseScrollY((float)GET_WHEEL_DELTA_WPARAM(message.WParam) / (float)WHEEL_DELTA);
                break;
            case WM_MOUSEHWHEEL:
                Input::Internal::OnMouseScrollX(-(float)GET_WHEEL_DELTA_WPARAM(message.WParam) / (float)WHEEL_DELTA);
                break;
            case WM_POINTERWHEEL:
            {
                short wheelDelta = GET_WHEEL_DELTA_WPARAM(vk);
                Input::Internal::OnMouseScrollY((float)wheelDelta / (float)WHEEL_DELTA);
                break;
            }
            case WM_POINTERHWHEEL:
            {
                short wheelDelta = GET_WHEEL_DELTA_WPARAM(vk);
                Input::Internal::OnMouseScrollX(-(float)wheelDelta / (float)WHEEL_DELTA);
                break;
            }
            case WM_POINTERUPDATE:
            {
                // Теперь здесь осталась ТОЛЬКО обработка движения (мышь, перо, тач)
                // Никакого колесика тут нет, баг со скроллом полностью устранен!

                // Если вам понадобится обрабатывать координаты движения, они достаются так:
                // float x = (float)GET_X_LPARAM(lParam);
                // float y = (float)GET_Y_LPARAM(lParam);

                break;
            }
            case WM_KEYDOWN:
            case WM_KEYUP:
            case WM_SYSKEYDOWN:
            case WM_SYSKEYUP:
            {
                const bool isDown = (message.Msg == WM_KEYDOWN || message.Msg == WM_SYSKEYDOWN);
                if (vk < 256)
                    Input::Internal::OnKeyChanged(KeyCode(vk), isDown);
                break;
            }
            case WM_CHAR:
                if (vk >= 32)
                    Input::Internal::OnCharPressed((c16)vk);
                break;
        }
    }
}

void Core::BeginFrame()
{
    Time::Internal::Update();
    Window::Internal::Update();
    Input::Internal::UpdateMouse();
    Cursor::Internal::Update();
    Gui::Internal::BeginFrame();
    Input::Internal::ClearPressed();

    ProcessWndMsgs();

    Gui::Internal::UpdateInteraction();
    Input::Internal::UpdateKeyboardInputs();
}

void Core::EndFrame()
{
    Cursor::Internal::EndFrame();
    Font::Internal::SendFontAtlas();
    Gui::Internal::EndFrame();
}

// void Engine::Render()
// {
//     if (g_Backend != nullptr)
//     {
//         auto& commands = SwapAndGetCommands();
//         for (auto& cmd : commands)
//         {
//             if (auto c = std::get_if<GfxCreateTexture1>(&cmd))
//             {
//                 g_Backend->CreateTexture(c->Pixels.Get(), c->SharedData);
//             }
//             else if (auto c = std::get_if<GfxDestroyTexture>(&cmd))
//             {
//                 g_Backend->DestroyTexture(c->Id);
//             }
//             else if (auto c = std::get_if<GfxUpdateTexture>(&cmd))
//             {
//                 g_Backend->UpdateTextureRegion(c->Id, c->Rect, c->Src.Get());
//             }
//             else if (auto c = std::get_if<GfxCreateTexture2>(&cmd))
//             {
//                 g_Backend->CreateTexture(c->Texture, c->SharedData);
//             }
//         }

//         g_Backend->Render();
//     }
// }

bool Core::HandleMessage(void* hwnd, u32 msg, uptr wParam, u64 lParam)
{
    if (msg == WM_SETCURSOR)
    {
        if (LOWORD(lParam) == HTCLIENT)
            if (Optional<void*> opt = Cursor::OsHandle())
            {
                ::SetCursor((HCURSOR)*opt);
                return 1;
            }
        return 0;
    }

    WndMsg newMsg
    {
        .Hwnd = (HWND)hwnd,
        .Msg = msg,
        .WParam = wParam,
        .LParam = lParam
    };
    
    switch (msg)
    {
        case WM_LBUTTONDOWN:
        case WM_LBUTTONDBLCLK:
        case WM_LBUTTONUP:
        case WM_MOUSEWHEEL:
        case WM_MOUSEHWHEEL:
        case WM_KEYDOWN:
        case WM_KEYUP:
        case WM_SYSKEYDOWN:
        case WM_SYSKEYUP:
        case WM_CHAR:
        case WM_POINTERDOWN:
        case WM_POINTERUP:
        case WM_POINTERUPDATE:
        case WM_INPUTLANGCHANGE:
        //case WM_MOVE:
        //case WM_SIZE:
            g_MsgBuffer.Write(newMsg);
    }

    return 0;
}