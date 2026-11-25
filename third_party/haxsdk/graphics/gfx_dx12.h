#pragma once

struct ID3D12Device;
struct ID3D12CommandQueue;
struct IDXGISwapChain3;

namespace Graphics::Dx12
{
    struct InitInfo
    {
        ID3D12Device*       Device;
        ID3D12CommandQueue* CommandQueue;
        IDXGISwapChain3*    SwapChain;
    };

    bool Init(const InitInfo& info);
    bool Inited();
    void Render();
    void Shutdown();
}
