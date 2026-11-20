#pragma once

#include "../math.h"

namespace Window
{
    enum class ScalingModel
    {
        None,
        ScreenH,
        Dpi
    };

    f32 Scaler();
    void ForceScale(f32 val);
    Rect ClientArea();
    bool Minimized();
    u32 Dpi();
    Vector2 ClientPos();
    void* Handle();
    void SetScalingModel(ScalingModel model);

    namespace Internal
    {
        void Init(void* hwnd);
        void Update();
        void Shutdown();

        void OnResized(int width, int height, bool minimized);
        void OnMinimizedChanged(bool minimized);
        void OnDpiChanged(u32 newDpi);
        void OnMoved();
    }
};

__forceinline f32 operator "" _px(long double val) { return (f32)val * Window::Scaler(); }
__forceinline f32 operator "" _px(u64 val) { return (f32)val *  Window::Scaler(); }