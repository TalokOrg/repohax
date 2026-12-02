#pragma once

#include "../types.h"

namespace Time
{
    double Total();
    float Delta();
    i64 FrameCount();
    float Framerate();

    namespace Internal
    {
        void Init();
        void Update();
        void Shutdown();
    }
}