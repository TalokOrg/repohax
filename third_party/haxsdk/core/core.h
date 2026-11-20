#pragma once

#include "../types.h"

namespace Core
{
    void Init(void* hwnd);
    bool Inited();
    void Shutdown();
    void BeginFrame();
    void EndFrame();
    //void Render();
    bool HandleMessage(void* hwnd, u32 msg, usize wParam, u64 lParam);
}