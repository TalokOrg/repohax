#include "../pch.h"

#include <src/storage.h>

static void CreateRenderTarget(IDXGISwapChain* swapChain);
static HRESULT Hooked_Present11(IDXGISwapChain* swapChain, UINT a1, UINT a2);
static HRESULT Hooked_ResizeBuffers(IDXGISwapChain* swapChain, UINT a1, UINT a2, UINT a3, DXGI_FORMAT a4, UINT a5);

static decltype(&Hooked_Present11) g_PresentOrig11;
static decltype(&Hooked_ResizeBuffers) g_ResizeBuffersOrig;
static void** g_SwapChainVTable11;

static ID3D11RenderTargetView* g_RenderTarget;
static ID3D11Device* g_Device;
static ID3D11DeviceContext* g_DeviceContext;

void HookGraphics()
{
    WNDCLASSEX dummyWindow =
    {
        .cbSize = sizeof(WNDCLASSEX),
        .style = CS_HREDRAW | CS_VREDRAW,
        .lpfnWndProc = ::DefWindowProcW,
        .cbClsExtra = 0,
        .cbWndExtra = 0,
        .hInstance = ::GetModuleHandleW(NULL),
        .hIcon = NULL,
        .hCursor = NULL,
        .hbrBackground = NULL,
        .lpszMenuName = nullptr,
        .lpszClassName = L"Dummy window",
        .hIconSm = NULL
    };
    ::RegisterClassEx(&dummyWindow);
    HWND hWnd = ::CreateWindow(dummyWindow.lpszClassName, L"Dummy window", WS_OVERLAPPEDWINDOW, 0, 0, 100, 100, nullptr, nullptr, dummyWindow.hInstance, nullptr);

    // DX11
    {
        DXGI_SWAP_CHAIN_DESC swapChainDesc =
        {
            .BufferDesc = {.Format = DXGI_FORMAT_R8G8B8A8_UNORM},
            .SampleDesc = {.Count = 1},
            .BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT,
            .BufferCount = 2,
            .OutputWindow = hWnd,
            .Windowed = TRUE
        };

        const D3D_FEATURE_LEVEL featureLevels[] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0 };

        ID3D11Device* device = nullptr;
        ID3D11DeviceContext* context = nullptr;
        IDXGISwapChain* swapChain = nullptr;

        HRESULT result = ::D3D11CreateDeviceAndSwapChain
        (
            NULL, D3D_DRIVER_TYPE_NULL, NULL, 0, featureLevels, 2,
            D3D11_SDK_VERSION, &swapChainDesc, &swapChain, &device, nullptr, &context
        );
        HAX_PANIC(result == S_OK, L"%d %d", __LINE__, result);

        g_SwapChainVTable11 = *(void***)(swapChain);
        {
            DWORD oldProtect;
            BOOL ok = ::VirtualProtect(&g_SwapChainVTable11[8], sizeof(void*), PAGE_EXECUTE_READWRITE, &oldProtect);
            HAX_PANIC(ok == TRUE, L"%d", __LINE__);
            g_PresentOrig11 = (decltype(g_PresentOrig11))g_SwapChainVTable11[8];
            g_SwapChainVTable11[8] = Hooked_Present11;
            VirtualProtect(&g_SwapChainVTable11[8], sizeof(void*), oldProtect, &oldProtect);
        }
        {
            DWORD oldProtect;
            BOOL ok = VirtualProtect(&g_SwapChainVTable11[13], sizeof(void*), PAGE_EXECUTE_READWRITE, &oldProtect);
            HAX_PANIC(ok == TRUE, L"%d", __LINE__);
            g_ResizeBuffersOrig = (decltype(g_ResizeBuffersOrig))g_SwapChainVTable11[13];
            g_SwapChainVTable11[13] = Hooked_ResizeBuffers;
            VirtualProtect(&g_SwapChainVTable11[13], sizeof(void*), oldProtect, &oldProtect);
        }

        swapChain->Release();
        context->Release();
        device->Release();
    }

    ::DestroyWindow(hWnd);
    ::UnregisterClass(dummyWindow.lpszClassName, dummyWindow.hInstance);
}

void UnhookGraphics()
{
    {
        DWORD oldProtect;
        BOOL ok = ::VirtualProtect(&g_SwapChainVTable11[8], sizeof(void*), PAGE_EXECUTE_READWRITE, &oldProtect);
        HAX_PANIC(ok == TRUE, L"%d", __LINE__);
        g_SwapChainVTable11[8] = g_PresentOrig11;
        VirtualProtect(&g_SwapChainVTable11[8], sizeof(void*), oldProtect, &oldProtect);
    }
    {
        DWORD oldProtect;
        BOOL ok = VirtualProtect(&g_SwapChainVTable11[13], sizeof(void*), PAGE_EXECUTE_READWRITE, &oldProtect);
        HAX_PANIC(ok == TRUE, L"%d", __LINE__);
        g_SwapChainVTable11[13] = g_ResizeBuffersOrig;
        VirtualProtect(&g_SwapChainVTable11[13], sizeof(void*), oldProtect, &oldProtect);
    }
}

WNDPROC g_OldWndProc = nullptr;
LRESULT CALLBACK MyWndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    if (uMsg == WM_INPUT)
    {
        DefWindowProcW(hWnd, uMsg, wParam, lParam); 
        return 0;
    }

    if (uMsg >= WM_LBUTTONDOWN && uMsg <= WM_MOUSEWHEEL) {
        return 0;
    }

    return CallWindowProc(g_OldWndProc, hWnd, uMsg, wParam, lParam);
}

static HRESULT WINAPI Hooked_Present11(IDXGISwapChain* swapChain, UINT a1, UINT a2)
{
    if (S->Shutdown)
    {
        if (Graphics::Dx11::Inited())
            Graphics::Dx11::Shutdown();

        return g_PresentOrig11(swapChain, a1, a2);
    }

    if (!Graphics::Dx11::Inited())
    {
        swapChain->GetDevice(IID_PPV_ARGS(&g_Device));
        g_Device->GetImmediateContext(&g_DeviceContext);

        Graphics::Dx11::Init(g_Device);

        ::PostMessageW(S->Hwnd, WM_USER, 0, 0);
    }

    if (g_RenderTarget == nullptr)
        CreateRenderTarget(swapChain);

    ID3D11RenderTargetView* gameRTV = nullptr;
    ID3D11DepthStencilView* backupDSV = nullptr;
    g_DeviceContext->OMGetRenderTargets(1, &gameRTV, &backupDSV);
    g_DeviceContext->OMSetRenderTargets(1, &g_RenderTarget, nullptr);

    Graphics::Dx11::Render();
    //RenderMenu();

    g_DeviceContext->OMSetRenderTargets(1, &gameRTV, backupDSV);

    return g_PresentOrig11(swapChain, a1, a2);
}

static HRESULT WINAPI Hooked_ResizeBuffers(IDXGISwapChain* swapChain, UINT a1, UINT a2, UINT a3, DXGI_FORMAT a4, UINT a5)
{
    if (g_RenderTarget != nullptr)
    {
        g_RenderTarget->Release();
        g_RenderTarget = nullptr;
    }

    return g_ResizeBuffersOrig(swapChain, a1, a2, a3, a4, a5);
}

static void CreateRenderTarget(IDXGISwapChain* swapChain)
{
    ID3D11Texture2D* backBuffer = nullptr;
    swapChain->GetBuffer(0, IID_PPV_ARGS(&backBuffer));
    if (backBuffer != nullptr && g_Device != nullptr)
    {
        D3D11_RENDER_TARGET_VIEW_DESC desc = {.Format = DXGI_FORMAT_R8G8B8A8_UNORM, .ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D};
        g_Device->CreateRenderTargetView(backBuffer, &desc, &g_RenderTarget);
        backBuffer->Release();
    }
}