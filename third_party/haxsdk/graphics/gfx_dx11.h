#pragma once

//#include "../hax_gui.h"
// #if __has_include("hax_gui.h")
// #include "hax_gui.h"
// #elif __has_include("../hax_gui.h")
// #include "../hax_gui.h"
// #else
// #error "hax_gui.h not found"
// #endif

struct ID3D11Device;

namespace Graphics::Dx11
{
    void Init(ID3D11Device* device);
    bool Inited();
    void Render();
    void Shutdown();
    // void GfxInitDx11(ID3D11Device* device);
    // bool GfxInitedDx11();
    // void GfxShutdownDx11();
    //void* TextureToView(void* tex);
}