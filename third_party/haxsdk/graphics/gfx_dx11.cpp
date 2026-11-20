#include "gfx_dx11.h"
#include "gfx_command.h"
#include "../core/texture.h"
#include "../assert.h"
#include "../templates/string.h"

#include "gfx_frame.h"

#include <Windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#pragma comment(lib, "d3dcompiler")

#include "shader.h"

struct TextureData
{
    ID3D11Texture2D* Texture;
    ID3D11ShaderResourceView* View;
    Ref<Texture::Internal::SharedData> Shared;
};

struct Dx11State
{
    ID3D11Device*             Device                 = nullptr;
    ID3D11DeviceContext*      DeviceContext          = nullptr;
    ID3D11VertexShader*       VertexShader           = nullptr;
    ID3D11InputLayout*        InputLayout            = nullptr;
    ID3D11Buffer*             MatrixContantBuffer    = nullptr;
    ID3D11PixelShader*        PixelShader            = nullptr;
    ID3D11BlendState*         BlendState             = nullptr;
    ID3D11RasterizerState*    RasterizerState        = nullptr;
    ID3D11DepthStencilState*  DepthStencilState      = nullptr;
    ID3D11SamplerState*       FontSampler            = nullptr;
    ID3D11SamplerState*       ImageSampler           = nullptr;
    ID3D11Buffer*             InstanceBuffer         = nullptr;
    Vector<TextureData>       Textures;
    size_t                    InstanceBufferSize     = 0;
};

Dx11State g_Dx11;

static DXGI_FORMAT ToDxgiFormat(Texture::Format format)
{
    switch (format)
    {
        case Texture::Format::R8_UNorm: return DXGI_FORMAT_R8_UNORM;
        case Texture::Format::R8G8B8A8_UNorm: return DXGI_FORMAT_R8G8B8A8_UNORM;
        case Texture::Format::R8G8B8A8_SRGB: return DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    }

    HAX_ASSERT(0);
    return DXGI_FORMAT_UNKNOWN;
}

static void CompileVertexShader()
{
    HRESULT res;
    ID3DBlob* vertexShaderBlob;

    res = D3DCompile(g_VertexShaderText, strlen(g_VertexShaderText), nullptr, nullptr, nullptr, "main", "vs_4_0", 0, 0, &vertexShaderBlob, nullptr);
    HAX_PANIC(res == S_OK, L"Unable to compile vertex shader: %08X", res);

    res = g_Dx11.Device->CreateVertexShader(vertexShaderBlob->GetBufferPointer(), vertexShaderBlob->GetBufferSize(), nullptr, &g_Dx11.VertexShader);
    HAX_PANIC(res == S_OK, L"Unable to create vertex shader: %08X", res);

    D3D11_INPUT_ELEMENT_DESC layout[] =
    {
        {"PARAMS",  0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, (u32)offsetof(GfxItem, Params14),  D3D11_INPUT_PER_INSTANCE_DATA, 1},
        {"PARAMS",  1, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, (u32)offsetof(GfxItem, Params58),  D3D11_INPUT_PER_INSTANCE_DATA, 1},
        {"PARAMS",  2, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, (u32)offsetof(GfxItem, Params912), D3D11_INPUT_PER_INSTANCE_DATA, 1},
        {"PARAM",   0, DXGI_FORMAT_R32_FLOAT,          0, (u32)offsetof(GfxItem, Param13),   D3D11_INPUT_PER_INSTANCE_DATA, 1},
        {"PARAM",   1, DXGI_FORMAT_R32_FLOAT,          0, (u32)offsetof(GfxItem, Param14),   D3D11_INPUT_PER_INSTANCE_DATA, 1},
        {"TYPE",    0, DXGI_FORMAT_R32_UINT,           0, (u32)offsetof(GfxItem, Type),      D3D11_INPUT_PER_INSTANCE_DATA, 1},
        {"COLOR",   0, DXGI_FORMAT_R8G8B8A8_UNORM,     0, (u32)offsetof(GfxItem, Color1),    D3D11_INPUT_PER_INSTANCE_DATA, 1},
        {"COLOR",   1, DXGI_FORMAT_R8G8B8A8_UNORM,     0, (u32)offsetof(GfxItem, Color2),    D3D11_INPUT_PER_INSTANCE_DATA, 1},
        {"SINCOS",  0, DXGI_FORMAT_R32G32_FLOAT,       0, (u32)offsetof(GfxItem, Sin),       D3D11_INPUT_PER_INSTANCE_DATA, 1},
    };

    res = g_Dx11.Device->CreateInputLayout(layout, _countof(layout), vertexShaderBlob->GetBufferPointer(), vertexShaderBlob->GetBufferSize(), &g_Dx11.InputLayout);
    HAX_PANIC(res == S_OK, L"Unable to create input layout: %08X", res);

    vertexShaderBlob->Release();
}

static void CompilePixelShader()
{
    HRESULT res;
    ID3DBlob* pixelShaderBlob;

    res = D3DCompile(g_PixelShaderText, strlen(g_PixelShaderText), nullptr, nullptr, nullptr, "main", "ps_4_0", 0, 0, &pixelShaderBlob, nullptr);
    HAX_PANIC(res == S_OK, L"Unable to compile pixel shader: %08X", res);

    res = g_Dx11.Device->CreatePixelShader(pixelShaderBlob->GetBufferPointer(), pixelShaderBlob->GetBufferSize(), nullptr, &g_Dx11.PixelShader);
    HAX_PANIC(res == S_OK, L"Unable to create pixel shader: %08X", res);

    pixelShaderBlob->Release();
}

struct VERTEX_CONSTANT_BUFFER_DX11
{
    float MVP[4][4];
};

static void CreateConstantBuffers()
{
    D3D11_BUFFER_DESC desc =
    {
        .ByteWidth = sizeof(VERTEX_CONSTANT_BUFFER_DX11),
        .Usage = D3D11_USAGE_DYNAMIC,
        .BindFlags = D3D11_BIND_CONSTANT_BUFFER,
        .CPUAccessFlags = D3D11_CPU_ACCESS_WRITE,
        .MiscFlags = 0
    };

    HRESULT res = g_Dx11.Device->CreateBuffer(&desc, nullptr, &g_Dx11.MatrixContantBuffer);
    HAX_PANIC(res == S_OK, L"Unable to create const buffer: %08X", res);
}

static void CreateRenderStates()
{
    {
        D3D11_BLEND_DESC desc =
        {
            .AlphaToCoverageEnable = false,
            .RenderTarget =
            {
                {
                    .BlendEnable = true,
                    .SrcBlend = D3D11_BLEND_ONE,
                    .DestBlend = D3D11_BLEND_INV_SRC_ALPHA,
                    .BlendOp = D3D11_BLEND_OP_ADD,
                    .SrcBlendAlpha = D3D11_BLEND_ONE,
                    .DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA,
                    .BlendOpAlpha = D3D11_BLEND_OP_ADD,
                    .RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL,
                }
            }
        };

        HRESULT res = g_Dx11.Device->CreateBlendState(&desc, &g_Dx11.BlendState);
        HAX_PANIC(res == S_OK, L"Unable to create blend state: %08X", res);
    }

    {
        D3D11_RASTERIZER_DESC desc =
        {
            .FillMode = D3D11_FILL_SOLID,
            .CullMode = D3D11_CULL_NONE,
            .DepthClipEnable = true,
            .ScissorEnable = true
        };

        HRESULT res = g_Dx11.Device->CreateRasterizerState(&desc, &g_Dx11.RasterizerState);
        HAX_PANIC(res == S_OK, L"Unable to create rast state: %08X", res);
    }

    {
        D3D11_DEPTH_STENCIL_DESC desc =
        {
            .DepthEnable = false,
            .DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO,
            .StencilEnable = false,
        };

        HRESULT res = g_Dx11.Device->CreateDepthStencilState(&desc, &g_Dx11.DepthStencilState);
        HAX_PANIC(res == S_OK, L"Unable to create depth state: %08X", res);
    }

    {
        D3D11_SAMPLER_DESC desc =
        {
            .Filter = D3D11_FILTER_MIN_MAG_MIP_POINT,
            .AddressU = D3D11_TEXTURE_ADDRESS_CLAMP,
            .AddressV = D3D11_TEXTURE_ADDRESS_CLAMP,
            .AddressW = D3D11_TEXTURE_ADDRESS_CLAMP,
            .MipLODBias = 0.0f,
            .ComparisonFunc = D3D11_COMPARISON_ALWAYS,
            .MinLOD = 0.0f,
            .MaxLOD = D3D11_FLOAT32_MAX
        };

        HRESULT res = g_Dx11.Device->CreateSamplerState(&desc, &g_Dx11.FontSampler);
        HAX_PANIC(res == S_OK, L"Unable to create sampler state: %08X", res);

        desc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
        res = g_Dx11.Device->CreateSamplerState(&desc, &g_Dx11.ImageSampler);
        HAX_PANIC(res == S_OK, L"Unable to create sampler state: %08X", res);
    }
}

static void SetupRenderState(const Vector2& viewportSize)
{
    D3D11_VIEWPORT vp =
    {
        .TopLeftX = 0.0f,
        .TopLeftY = 0.0f,
        .Width = viewportSize.X,
        .Height = viewportSize.Y,
        .MinDepth = 0.0f,
        .MaxDepth = 1.0f
    };
    g_Dx11.DeviceContext->RSSetViewports(1, &vp);

    {
        D3D11_MAPPED_SUBRESOURCE mappedResource;
        HRESULT res = g_Dx11.DeviceContext->Map(g_Dx11.MatrixContantBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mappedResource);
        HAX_PANIC(res == S_OK, L"Unable to map const buffer: %08X", res);

        VERTEX_CONSTANT_BUFFER_DX11* constantBuffer = (VERTEX_CONSTANT_BUFFER_DX11*)mappedResource.pData;
        float L = 0;
        float R = viewportSize.X;
        float T = 0;
        float B = viewportSize.Y;
        float mvp[4][4] =
        {
            {2.0f / (R - L),    0.0f,               0.0f,   0.0f },
            {0.0f,              2.0f / (T - B),     0.0f,   0.0f },
            {0.0f,              0.0f,               0.5f,   0.0f },
            {(R + L) / (L - R), (T + B) / (B - T),  0.5f,   1.0f },
        };
        memcpy(&constantBuffer->MVP, mvp, sizeof(mvp));
        g_Dx11.DeviceContext->Unmap(g_Dx11.MatrixContantBuffer, 0);
    }

    u32 stride = sizeof(GfxItem);
    u32 offset = 0;
    g_Dx11.DeviceContext->IASetInputLayout(g_Dx11.InputLayout);
    g_Dx11.DeviceContext->IASetVertexBuffers(0, 1, &g_Dx11.InstanceBuffer, &stride, &offset);
    g_Dx11.DeviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    g_Dx11.DeviceContext->VSSetShader(g_Dx11.VertexShader, nullptr, 0);
    g_Dx11.DeviceContext->VSSetConstantBuffers(0, 1, &g_Dx11.MatrixContantBuffer);
    g_Dx11.DeviceContext->PSSetShader(g_Dx11.PixelShader, nullptr, 0);
    g_Dx11.DeviceContext->PSSetSamplers(0, 1, &g_Dx11.FontSampler);
    g_Dx11.DeviceContext->PSSetSamplers(1, 1, &g_Dx11.ImageSampler);
    g_Dx11.DeviceContext->GSSetShader(nullptr, nullptr, 0);
    g_Dx11.DeviceContext->HSSetShader(nullptr, nullptr, 0);
    g_Dx11.DeviceContext->DSSetShader(nullptr, nullptr, 0);
    g_Dx11.DeviceContext->CSSetShader(nullptr, nullptr, 0);

    const float blend_factor[4] = {0.f, 0.f, 0.f, 0.f};
    g_Dx11.DeviceContext->OMSetBlendState(g_Dx11.BlendState, blend_factor, 0xffffffff);
    g_Dx11.DeviceContext->OMSetDepthStencilState(g_Dx11.DepthStencilState, 0);
    g_Dx11.DeviceContext->RSSetState(g_Dx11.RasterizerState);

    g_Dx11.DeviceContext->PSSetShaderResources(2, 1, &g_Dx11.Textures[1].View);
}

static void CopyRenderItems(Vector<GfxItem>& items)
{
    size_t totalItems = items.Size();

    if (g_Dx11.InstanceBuffer == nullptr || g_Dx11.InstanceBufferSize < totalItems)
    {
        if (g_Dx11.InstanceBuffer)
        {
            g_Dx11.InstanceBuffer->Release();
            g_Dx11.InstanceBuffer = nullptr;
        }

        g_Dx11.InstanceBufferSize = totalItems + 100;

        D3D11_BUFFER_DESC desc =
        {
            .ByteWidth = (u32)g_Dx11.InstanceBufferSize * (u32)sizeof(GfxItem),
            .Usage = D3D11_USAGE_DYNAMIC,
            .BindFlags = D3D11_BIND_VERTEX_BUFFER,
            .CPUAccessFlags = D3D11_CPU_ACCESS_WRITE
        };

        HRESULT res = g_Dx11.Device->CreateBuffer(&desc, nullptr, &g_Dx11.InstanceBuffer);
        HAX_PANIC(res == S_OK, L"Unable to create instance buffer: %08X", res);

        #ifdef _DEBUG
        StringBuilder<64> sb{};
        sb.AppendF("Instance buffer resized to %zu\n", g_Dx11.InstanceBufferSize);
        ::OutputDebugStringA(sb.CStr());
        #endif
    }

    D3D11_MAPPED_SUBRESOURCE resource;
    HRESULT res = g_Dx11.DeviceContext->Map(g_Dx11.InstanceBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &resource);
    HAX_PANIC(res == S_OK, L"Unable to map instance buffer: %08X", res);

    memcpy((u8*)resource.pData, items.Data(), totalItems * sizeof(GfxItem));

    g_Dx11.DeviceContext->Unmap(g_Dx11.InstanceBuffer, 0);
}

static void RenderLayers(Vector<GfxItem>& items, Vector<GfxBatch>& batches)
{
    size_t instanceOffset = 0;
    for (GfxBatch& batch : batches)
    {
        if (batch.ActionMask & GfxBatch::Action_SetClipRect)
        {
            Rect clipRect = batch.ClipRect.Value();
            RECT rect
            {
                .left =   (LONG)clipRect.Min.X,
                .top =    (LONG)clipRect.Min.Y,
                .right =  (LONG)clipRect.Max.X,
                .bottom = (LONG)clipRect.Max.Y
            };
            g_Dx11.DeviceContext->RSSetScissorRects(1, &rect);
        }

        if (batch.ActionMask & GfxBatch::Action_SetTexture)
        {
            g_Dx11.DeviceContext->PSSetShaderResources(0, 1, &g_Dx11.Textures[(usize)batch.Texture].View);
        }

        g_Dx11.DeviceContext->DrawInstanced(6, (u32)batch.InstancesNum, 0, (u32)instanceOffset);
        instanceOffset += batch.InstancesNum;
    }
}

static void CreateTexture(const u8* pixels, Ref<Texture::Internal::SharedData>& shared)
{
    HAX_ASSERT(g_Dx11.Device != nullptr && "API not initialized");

    DXGI_FORMAT dxgiFormat = ToDxgiFormat(shared->Format);
    D3D11_TEXTURE2D_DESC desc =
    {
        .Width = shared->W,
        .Height = shared->H,
        .MipLevels = 1,
        .ArraySize = 1,
        .Format = dxgiFormat,
        .SampleDesc = {.Count = 1},
        .Usage = D3D11_USAGE_DEFAULT,
        .BindFlags = D3D11_BIND_SHADER_RESOURCE,
        .CPUAccessFlags = 0,
    };

    ID3D11Texture2D* texture = nullptr;
    D3D11_SUBRESOURCE_DATA subResource =
    {
        .pSysMem = pixels,
        .SysMemPitch = Texture::GetBytesPerChannel(shared->Format) * Texture::GetChannelCount(shared->Format) * (u32)shared->W,
        .SysMemSlicePitch = 0
    };
    HRESULT res = g_Dx11.Device->CreateTexture2D(&desc, pixels == nullptr ? nullptr : &subResource, &texture);
    HAX_ASSERT(texture != nullptr);

    D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc = {.Format = desc.Format};
    srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    srvDesc.Texture2D = {.MipLevels = desc.MipLevels};

    ID3D11ShaderResourceView* srv = nullptr;
    g_Dx11.Device->CreateShaderResourceView(texture, &srvDesc, &srv);
    texture->Release();

    TextureData data =
    {
        .Texture = texture,
        .View = srv,
        .Shared = shared
    };
    g_Dx11.Textures.PushBack(data);
}

static void CreateTexture(void* texture, Ref<Texture::Internal::SharedData>& shared)
{
    HAX_ASSERT(g_Dx11.Device != nullptr && "API not initialized");

    ID3D11Resource* res = (ID3D11Resource*)texture;

    ID3D11Texture2D* d3d11Texture = nullptr;
    HRESULT hr = res->QueryInterface(__uuidof(ID3D11Texture2D), (void**)&d3d11Texture);
    HAX_ASSERT(!FAILED(hr));

    D3D11_TEXTURE2D_DESC texDesc;
    d3d11Texture->GetDesc(&texDesc);

    D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc;
    ZeroMemory(&srvDesc, sizeof(srvDesc));

    if (texDesc.Format == DXGI_FORMAT_R8G8B8A8_TYPELESS || texDesc.Format == DXGI_FORMAT_R8G8B8A8_UNORM)
        srvDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    else if (texDesc.Format == DXGI_FORMAT_B8G8R8A8_TYPELESS || texDesc.Format == DXGI_FORMAT_B8G8R8A8_UNORM)
        srvDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM_SRGB;
    else
        srvDesc.Format = texDesc.Format;

    srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    srvDesc.Texture2D.MostDetailedMip = 0;
    srvDesc.Texture2D.MipLevels = texDesc.MipLevels;

    ID3D11ShaderResourceView* outSRV = nullptr;
    hr = g_Dx11.Device->CreateShaderResourceView(d3d11Texture, &srvDesc, &outSRV);
    HAX_ASSERT(!FAILED(hr));
    d3d11Texture->Release();

    shared->W = texDesc.Width;
    shared->H = texDesc.Height;

    TextureData data =
    {
        .Texture = d3d11Texture,
        .View = outSRV,
        .Shared = shared
    };
    g_Dx11.Textures.PushBack(data);
}

static void UpdateTextureRegion(HTexture tex, const URect& region, const u8* src)
{
    auto& data = g_Dx11.Textures[(usize)tex];
    if (data.View)
    {
        D3D11_BOX dstBox =
        {
            .left   = (UINT)region.MinX,
            .top    = (UINT)region.MinY,
            .front  = 0,
            .right  = (UINT)region.MaxX,
            .bottom = (UINT)region.MaxY,
            .back   = 1
        };

        src += data.Shared->W * region.MinY + region.MinX;
        g_Dx11.DeviceContext->UpdateSubresource((ID3D11Resource*)data.Texture, 0, &dstBox, src, data.Shared->W * GetChannelCount(data.Shared->Format), 0);
    }
}

static void DestroyTexture(HTexture handle)
{
    HAX_ASSERT(g_Dx11.Device != nullptr && "API not initialized");

    auto& data = g_Dx11.Textures[(usize)handle];
    if (data.View)
    {
        data.View->Release();
        data.View = nullptr;
        data.Texture = nullptr;
    }
}

static void ProcessCommands()
{
    auto& commands = SwapAndGetCommands();
    for (auto& cmd : commands)
    {
        if (auto c = std::get_if<GfxCreateTexture1>(&cmd))
        {
            CreateTexture(c->Pixels.Get(), c->SharedData);
        }
        else if (auto c = std::get_if<GfxDestroyTexture>(&cmd))
        {
            DestroyTexture(c->Id);
        }
        else if (auto c = std::get_if<GfxUpdateTexture>(&cmd))
        {
            UpdateTextureRegion(c->Id, c->Rect, c->Src.Get());
        }
        else if (auto c = std::get_if<GfxCreateTexture2>(&cmd))
        {
            CreateTexture(c->Texture, c->SharedData);
        }
    }
}

static void RenderFrame()
{
    auto& frameData = GfxFrame::GetFront();
    if (frameData.Batches.Empty())
        return;

    CopyRenderItems(frameData.Items);

    struct BackupState
    {
        UINT                        ScissorRectsCount, ViewportsCount;
        D3D11_RECT                  ScissorRects[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE];
        D3D11_VIEWPORT              Viewports[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE];
        ID3D11RasterizerState*      RS;
        ID3D11BlendState*           BlendState;
        FLOAT                       BlendFactor[4];
        UINT                        SampleMask;
        UINT                        StencilRef;
        ID3D11DepthStencilState*    DepthStencilState;
        ID3D11ShaderResourceView*   PSShaderResources[3];
        ID3D11SamplerState*         PSSamplers[2];
        ID3D11PixelShader*          PS;
        ID3D11VertexShader*         VS;
        ID3D11GeometryShader*       GS;
        ID3D11HullShader*           HS;
        ID3D11DomainShader*         DS;
        ID3D11ComputeShader*        CS;
        D3D11_PRIMITIVE_TOPOLOGY    PrimitiveTopology;
        ID3D11Buffer*               IndexBuffer, *VertexBuffer;
        ID3D11Buffer*               VSConstantBuffer;
        UINT                        IndexBufferOffset, VertexBufferStride, VertexBufferOffset;
        DXGI_FORMAT                 IndexBufferFormat;
        ID3D11InputLayout*          InputLayout;
    };

    BackupState old{};
    old.ScissorRectsCount = old.ViewportsCount = D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE;
    g_Dx11.DeviceContext->RSGetScissorRects(&old.ScissorRectsCount, old.ScissorRects);
    g_Dx11.DeviceContext->RSGetViewports(&old.ViewportsCount, old.Viewports);
    g_Dx11.DeviceContext->RSGetState(&old.RS);
    g_Dx11.DeviceContext->OMGetBlendState(&old.BlendState, old.BlendFactor, &old.SampleMask);
    g_Dx11.DeviceContext->OMGetDepthStencilState(&old.DepthStencilState, &old.StencilRef);
    g_Dx11.DeviceContext->PSGetShaderResources(0, 3, old.PSShaderResources);
    g_Dx11.DeviceContext->PSGetSamplers(0, 2, old.PSSamplers);

    UINT numInstances = 0;
    g_Dx11.DeviceContext->PSGetShader(&old.PS, nullptr, &numInstances); HAX_ASSERT(numInstances == 0);
    g_Dx11.DeviceContext->VSGetShader(&old.VS, nullptr, &numInstances); HAX_ASSERT(numInstances == 0);
    g_Dx11.DeviceContext->GSGetShader(&old.GS, nullptr, &numInstances); HAX_ASSERT(numInstances == 0);
    g_Dx11.DeviceContext->HSGetShader(&old.HS, nullptr, &numInstances); HAX_ASSERT(numInstances == 0);
    g_Dx11.DeviceContext->DSGetShader(&old.DS, nullptr, &numInstances); HAX_ASSERT(numInstances == 0);
    g_Dx11.DeviceContext->CSGetShader(&old.CS, nullptr, &numInstances); HAX_ASSERT(numInstances == 0);
    g_Dx11.DeviceContext->VSGetConstantBuffers(0, 1, &old.VSConstantBuffer);

    g_Dx11.DeviceContext->IAGetPrimitiveTopology(&old.PrimitiveTopology);
    g_Dx11.DeviceContext->IAGetIndexBuffer(&old.IndexBuffer, &old.IndexBufferFormat, &old.IndexBufferOffset);
    g_Dx11.DeviceContext->IAGetVertexBuffers(0, 1, &old.VertexBuffer, &old.VertexBufferStride, &old.VertexBufferOffset);
    g_Dx11.DeviceContext->IAGetInputLayout(&old.InputLayout);

    SetupRenderState(frameData.ClientSize);
    RenderLayers(frameData.Items, frameData.Batches);

    g_Dx11.DeviceContext->RSSetScissorRects(old.ScissorRectsCount, old.ScissorRects);
    g_Dx11.DeviceContext->RSSetViewports(old.ViewportsCount, old.Viewports);
    g_Dx11.DeviceContext->RSSetState(old.RS); if (old.RS) old.RS->Release();
    g_Dx11.DeviceContext->OMSetBlendState(old.BlendState, old.BlendFactor, old.SampleMask);  if (old.BlendState) old.BlendState->Release();
    g_Dx11.DeviceContext->OMSetDepthStencilState(old.DepthStencilState, old.StencilRef);     if (old.DepthStencilState) old.DepthStencilState->Release();
    g_Dx11.DeviceContext->PSSetShaderResources(0, 3, old.PSShaderResources);
                                                                                        if (old.PSShaderResources[0]) old.PSShaderResources[0]->Release();
                                                                                        if (old.PSShaderResources[1]) old.PSShaderResources[1]->Release();
                                                                                        if (old.PSShaderResources[2]) old.PSShaderResources[2]->Release();
    g_Dx11.DeviceContext->PSSetSamplers(0, 2, old.PSSamplers);                               if (old.PSSamplers[0]) old.PSSamplers[0]->Release();
                                                                                        if (old.PSSamplers[1]) old.PSSamplers[1]->Release();
    g_Dx11.DeviceContext->PSSetShader(old.PS, nullptr, 0);                                   if (old.PS) old.PS->Release();
    g_Dx11.DeviceContext->VSSetShader(old.VS, nullptr, 0);                                   if (old.VS) old.VS->Release();
    g_Dx11.DeviceContext->VSSetConstantBuffers(0, 1, &old.VSConstantBuffer);                 if (old.VSConstantBuffer) old.VSConstantBuffer->Release();
    g_Dx11.DeviceContext->GSSetShader(old.GS, nullptr, 0);                                   if (old.GS) old.GS->Release();
    g_Dx11.DeviceContext->HSSetShader(old.HS, nullptr, 0);                                   if (old.HS) old.HS->Release();
    g_Dx11.DeviceContext->DSSetShader(old.DS, nullptr, 0);                                   if (old.DS) old.DS->Release();
    g_Dx11.DeviceContext->CSSetShader(old.CS, nullptr, 0);                                   if (old.CS) old.CS->Release();

    g_Dx11.DeviceContext->IASetPrimitiveTopology(old.PrimitiveTopology);
    g_Dx11.DeviceContext->IASetIndexBuffer(old.IndexBuffer, old.IndexBufferFormat, old.IndexBufferOffset);               if (old.IndexBuffer) old.IndexBuffer->Release();
    g_Dx11.DeviceContext->IASetVertexBuffers(0, 1, &old.VertexBuffer, &old.VertexBufferStride, &old.VertexBufferOffset); if (old.VertexBuffer) old.VertexBuffer->Release();
    g_Dx11.DeviceContext->IASetInputLayout(old.InputLayout);                                                             if (old.InputLayout) old.InputLayout->Release();
}


static void ReleaseResources()
{
    for (auto& data : g_Dx11.Textures)
        if (data.View) { data.View->Release(); data.View = nullptr; }

    g_Dx11.Textures.Clear();

    if (g_Dx11.BlendState)          { g_Dx11.BlendState->Release();          g_Dx11.BlendState = nullptr; }
    if (g_Dx11.RasterizerState)     { g_Dx11.RasterizerState->Release();     g_Dx11.RasterizerState = nullptr; }
    if (g_Dx11.DepthStencilState)   { g_Dx11.DepthStencilState->Release();   g_Dx11.DepthStencilState = nullptr; }
    if (g_Dx11.FontSampler)         { g_Dx11.FontSampler->Release();         g_Dx11.FontSampler = nullptr; }
    if (g_Dx11.ImageSampler)        { g_Dx11.ImageSampler->Release();        g_Dx11.ImageSampler = nullptr; }
    if (g_Dx11.PixelShader)         { g_Dx11.PixelShader->Release();         g_Dx11.PixelShader = nullptr; }
    if (g_Dx11.VertexShader)        { g_Dx11.VertexShader->Release();        g_Dx11.VertexShader = nullptr; }
    if (g_Dx11.InputLayout)         { g_Dx11.InputLayout->Release();         g_Dx11.InputLayout = nullptr; }
    if (g_Dx11.MatrixContantBuffer) { g_Dx11.MatrixContantBuffer->Release(); g_Dx11.MatrixContantBuffer = nullptr; }
    if (g_Dx11.InstanceBuffer)      { g_Dx11.InstanceBuffer->Release();      g_Dx11.InstanceBuffer = nullptr; }
    if (g_Dx11.DeviceContext)       { g_Dx11.DeviceContext->Release();       g_Dx11.DeviceContext = nullptr; }

    g_Dx11.InstanceBufferSize = 0;
    g_Dx11.Device = nullptr;
}

void Graphics::Dx11::Init(ID3D11Device* device)
{
    HAX_ASSERT(device != nullptr);
    HAX_ASSERT(g_Dx11.Device == nullptr && "API already initialized");

    g_Dx11.Device = device;
    g_Dx11.Device->GetImmediateContext(&g_Dx11.DeviceContext);

    CompileVertexShader();
    CreateConstantBuffers();
    CompilePixelShader();
    CreateRenderStates();

    g_Dx11.Textures.PushBack({});
}

bool Graphics::Dx11::Inited()
{
    return g_Dx11.Device != nullptr;
}

void Graphics::Dx11::Render()
{
    HAX_ASSERT(g_Dx11.Device != nullptr && "API not initialized");

    ProcessCommands();
    RenderFrame();
}

void Graphics::Dx11::Shutdown()
{
    ReleaseResources();
}
