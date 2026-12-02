#include "../../include/haxsdk/graphics/gfx_dx12.h"
#include "../../include/haxsdk/core/texture.h"
#include "../../include/haxsdk/assert.h"
#include "../graphics/gfx_command.h"
#include "../graphics/gfx_frame.h"

#include <windows.h>
#include <d3d12.h>
#include <dxgi.h>
#include <dxgi1_4.h>

#pragma comment(lib, "d3d12.lib")
#pragma comment(lib, "dxgi.lib")

#include "shaders/pixel.h"
#include "shaders/vertex.h"

static constexpr u32 kMaxTextures = 4096;
static constexpr u32 kDescriptorsPerTexture = 2;
static constexpr u32 kMaxFrames = 8;

struct TextureData
{
    ID3D12Resource*                    Resource = nullptr;
    DXGI_FORMAT                        Format = DXGI_FORMAT_UNKNOWN;
    bool                               Owned = false;
    Ref<Texture::Internal::SharedData> Shared;
};

struct DescriptorHeap
{
    ID3D12DescriptorHeap*       Heap = nullptr;
    D3D12_CPU_DESCRIPTOR_HANDLE CpuStart{};
    D3D12_GPU_DESCRIPTOR_HANDLE GpuStart{};
    u32                         DescriptorSize = 0;
    u32                         Capacity = 0;

    D3D12_CPU_DESCRIPTOR_HANDLE CpuHandle(u32 index) const
    {
        D3D12_CPU_DESCRIPTOR_HANDLE handle = CpuStart;
        handle.ptr += (SIZE_T)index * DescriptorSize;
        return handle;
    }

    D3D12_GPU_DESCRIPTOR_HANDLE GpuHandle(u32 index) const
    {
        D3D12_GPU_DESCRIPTOR_HANDLE handle = GpuStart;
        handle.ptr += (UINT64)index * DescriptorSize;
        return handle;
    }
};

struct Dx12State
{
    ID3D12Device*               Device           = nullptr;
    ID3D12CommandQueue*         CommandQueue     = nullptr;
    IDXGISwapChain3*            SwapChain        = nullptr;
    u32                         FramesNum        = 0;

    ID3D12RootSignature*        RootSignature    = nullptr;
    ID3D12PipelineState*        PipelineState    = nullptr;

    ID3D12CommandAllocator*     Allocators[kMaxFrames] = {};
    ID3D12GraphicsCommandList*  CommandLists[kMaxFrames] = {};

    ID3D12Fence*                Fence            = nullptr;
    HANDLE                      FenceEvent       = nullptr;
    u64                         FenceValue       = 0;
    u64                         FrameFence[kMaxFrames] = {};

    DescriptorHeap              SrvHeap;
    DescriptorHeap              RtvHeap;

    ID3D12Resource*             InstanceBuffers[kMaxFrames] = {};
    u64                         InstanceBufferCapacities[kMaxFrames] = {};

    Vector<ID3D12Resource*>     PendingUploads[kMaxFrames];

    Vector<TextureData>         Textures;
};

static Dx12State g_Dx12;

static u32 Align(u32 value, u32 alignment)
{
    return (value + alignment - 1) & ~(alignment - 1);
}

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

static void ResourceBarrier(ID3D12GraphicsCommandList* commandList, ID3D12Resource* resource, D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after)
{
    if (before == after)
        return;

    D3D12_RESOURCE_BARRIER barrier{};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
    barrier.Transition.pResource = resource;
    barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    barrier.Transition.StateBefore = before;
    barrier.Transition.StateAfter = after;
    commandList->ResourceBarrier(1, &barrier);
}

static bool CreateDescriptorHeap(D3D12_DESCRIPTOR_HEAP_TYPE type, u32 capacity, bool shaderVisible, DescriptorHeap& out)
{
    D3D12_DESCRIPTOR_HEAP_DESC desc{};
    desc.Type = type;
    desc.NumDescriptors = capacity;
    desc.Flags = shaderVisible ? D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE : D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
    desc.NodeMask = 0;

    HRESULT res = g_Dx12.Device->CreateDescriptorHeap(&desc, IID_PPV_ARGS(&out.Heap));
    if (res != S_OK)
        return false;

    out.DescriptorSize = g_Dx12.Device->GetDescriptorHandleIncrementSize(type);
    out.CpuStart = out.Heap->GetCPUDescriptorHandleForHeapStart();
    out.GpuStart = shaderVisible ? out.Heap->GetGPUDescriptorHandleForHeapStart() : D3D12_GPU_DESCRIPTOR_HANDLE{};
    out.Capacity = capacity;
    return true;
}

static ID3D12Resource* CreateUploadBuffer(u64 size)
{
    D3D12_RESOURCE_DESC desc{};
    desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    desc.Width = size;
    desc.Height = 1;
    desc.DepthOrArraySize = 1;
    desc.MipLevels = 1;
    desc.Format = DXGI_FORMAT_UNKNOWN;
    desc.SampleDesc = {1, 0};
    desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    desc.Flags = D3D12_RESOURCE_FLAG_NONE;

    D3D12_HEAP_PROPERTIES props{};
    props.Type = D3D12_HEAP_TYPE_UPLOAD;
    props.CreationNodeMask = 1;
    props.VisibleNodeMask = 1;

    ID3D12Resource* resource = nullptr;
    HRESULT res = g_Dx12.Device->CreateCommittedResource(&props, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&resource));
    HAX_PANIC(res == S_OK, L"Unable to create upload buffer: %08X", res);
    return resource;
}

static bool CreateRootSignature()
{
    D3D12_DESCRIPTOR_RANGE range{};
    range.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    range.NumDescriptors = kDescriptorsPerTexture;
    range.BaseShaderRegister = 0;
    range.RegisterSpace = 0;
    range.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

    D3D12_ROOT_PARAMETER params[2] = {};
    params[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    params[0].Constants.ShaderRegister = 0;
    params[0].Constants.RegisterSpace = 0;
    params[0].Constants.Num32BitValues = 16;
    params[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    params[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    params[1].DescriptorTable.NumDescriptorRanges = 1;
    params[1].DescriptorTable.pDescriptorRanges = &range;
    params[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    D3D12_STATIC_SAMPLER_DESC samplers[2] = {};
    samplers[0].Filter = D3D12_FILTER_MIN_MAG_MIP_POINT;
    samplers[0].AddressU = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    samplers[0].AddressV = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    samplers[0].AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    samplers[0].MipLODBias = 0.0f;
    samplers[0].MaxAnisotropy = 1;
    samplers[0].ComparisonFunc = D3D12_COMPARISON_FUNC_ALWAYS;
    samplers[0].BorderColor = D3D12_STATIC_BORDER_COLOR_TRANSPARENT_BLACK;
    samplers[0].MinLOD = 0.0f;
    samplers[0].MaxLOD = D3D12_FLOAT32_MAX;
    samplers[0].ShaderRegister = 0;
    samplers[0].RegisterSpace = 0;
    samplers[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    samplers[1] = samplers[0];
    samplers[1].Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
    samplers[1].ShaderRegister = 1;

    D3D12_ROOT_SIGNATURE_DESC desc{};
    desc.NumParameters = _countof(params);
    desc.pParameters = params;
    desc.NumStaticSamplers = _countof(samplers);
    desc.pStaticSamplers = samplers;
    desc.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;

    ID3DBlob* blob = nullptr;
    ID3DBlob* error = nullptr;
    HRESULT res = D3D12SerializeRootSignature(&desc, D3D_ROOT_SIGNATURE_VERSION_1, &blob, &error);
    if (error)
        error->Release();

    if (res != S_OK)
        return false;

    res = g_Dx12.Device->CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(), IID_PPV_ARGS(&g_Dx12.RootSignature));
    blob->Release();
    return res == S_OK;
}


static bool CreatePipelineState(DXGI_FORMAT rtvFormat)
{
    D3D12_INPUT_ELEMENT_DESC layout[] =
    {
        {"PARAMS",  0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, (UINT)offsetof(GfxItem, Params14),  D3D12_INPUT_CLASSIFICATION_PER_INSTANCE_DATA, 1},
        {"PARAMS",  1, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, (UINT)offsetof(GfxItem, Params58),  D3D12_INPUT_CLASSIFICATION_PER_INSTANCE_DATA, 1},
        {"PARAMS",  2, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, (UINT)offsetof(GfxItem, Params912), D3D12_INPUT_CLASSIFICATION_PER_INSTANCE_DATA, 1},
        {"PARAM",   0, DXGI_FORMAT_R32_FLOAT,          0, (UINT)offsetof(GfxItem, Param13),   D3D12_INPUT_CLASSIFICATION_PER_INSTANCE_DATA, 1},
        {"PARAM",   1, DXGI_FORMAT_R32_FLOAT,          0, (UINT)offsetof(GfxItem, Param14),   D3D12_INPUT_CLASSIFICATION_PER_INSTANCE_DATA, 1},
        {"TYPE",    0, DXGI_FORMAT_R32_UINT,           0, (UINT)offsetof(GfxItem, Type),      D3D12_INPUT_CLASSIFICATION_PER_INSTANCE_DATA, 1},
        {"COLOR",   0, DXGI_FORMAT_R8G8B8A8_UNORM,     0, (UINT)offsetof(GfxItem, Color1),    D3D12_INPUT_CLASSIFICATION_PER_INSTANCE_DATA, 1},
        {"COLOR",   1, DXGI_FORMAT_R8G8B8A8_UNORM,     0, (UINT)offsetof(GfxItem, Color2),    D3D12_INPUT_CLASSIFICATION_PER_INSTANCE_DATA, 1},
        {"SINCOS",  0, DXGI_FORMAT_R32G32_FLOAT,       0, (UINT)offsetof(GfxItem, Sin),       D3D12_INPUT_CLASSIFICATION_PER_INSTANCE_DATA, 1},
    };

    D3D12_BLEND_DESC blend{};
    blend.AlphaToCoverageEnable = FALSE;
    blend.IndependentBlendEnable = FALSE;
    blend.RenderTarget[0].BlendEnable = TRUE;
    blend.RenderTarget[0].SrcBlend = D3D12_BLEND_ONE;
    blend.RenderTarget[0].DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
    blend.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
    blend.RenderTarget[0].SrcBlendAlpha = D3D12_BLEND_ONE;
    blend.RenderTarget[0].DestBlendAlpha = D3D12_BLEND_INV_SRC_ALPHA;
    blend.RenderTarget[0].BlendOpAlpha = D3D12_BLEND_OP_ADD;
    blend.RenderTarget[0].LogicOpEnable = FALSE;
    blend.RenderTarget[0].LogicOp = D3D12_LOGIC_OP_NOOP;
    blend.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;

    D3D12_RASTERIZER_DESC rasterizer{};
    rasterizer.FillMode = D3D12_FILL_MODE_SOLID;
    rasterizer.CullMode = D3D12_CULL_MODE_NONE;
    rasterizer.FrontCounterClockwise = FALSE;
    rasterizer.DepthBias = 0;
    rasterizer.DepthBiasClamp = 0.0f;
    rasterizer.SlopeScaledDepthBias = 0.0f;
    rasterizer.DepthClipEnable = TRUE;
    rasterizer.MultisampleEnable = FALSE;
    rasterizer.AntialiasedLineEnable = FALSE;
    rasterizer.ForcedSampleCount = 0;
    rasterizer.ConservativeRaster = D3D12_CONSERVATIVE_RASTERIZATION_MODE_OFF;

    D3D12_DEPTH_STENCIL_DESC depth{};
    depth.DepthEnable = FALSE;
    depth.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;
    depth.DepthFunc = D3D12_COMPARISON_FUNC_LESS;
    depth.StencilEnable = FALSE;
    depth.StencilReadMask = D3D12_DEFAULT_STENCIL_READ_MASK;
    depth.StencilWriteMask = D3D12_DEFAULT_STENCIL_WRITE_MASK;

    D3D12_GRAPHICS_PIPELINE_STATE_DESC desc{};
    desc.pRootSignature = g_Dx12.RootSignature;
    desc.VS = {g_VertexShaderBytecode, sizeof(g_VertexShaderBytecode)};
    desc.PS = {g_PixelShaderBytecode, sizeof(g_PixelShaderBytecode)};
    desc.BlendState = blend;
    desc.SampleMask = UINT_MAX;
    desc.RasterizerState = rasterizer;
    desc.DepthStencilState = depth;
    desc.InputLayout = {layout, _countof(layout)};
    desc.IBStripCutValue = D3D12_INDEX_BUFFER_STRIP_CUT_VALUE_DISABLED;
    desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    desc.NumRenderTargets = 1;
    desc.RTVFormats[0] = rtvFormat;
    desc.DSVFormat = DXGI_FORMAT_UNKNOWN;
    desc.SampleDesc = {1, 0};
    desc.NodeMask = 0;
    desc.Flags = D3D12_PIPELINE_STATE_FLAG_NONE;

    HRESULT res = g_Dx12.Device->CreateGraphicsPipelineState(&desc, IID_PPV_ARGS(&g_Dx12.PipelineState));
    return res == S_OK;
}


static void CreateNullSrv(D3D12_CPU_DESCRIPTOR_HANDLE handle)
{
    D3D12_SHADER_RESOURCE_VIEW_DESC desc{};
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    desc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    desc.Texture2D.MipLevels = 1;

    g_Dx12.Device->CreateShaderResourceView(nullptr, &desc, handle);
}

static void CreateTextureSrv(ID3D12Resource* resource, DXGI_FORMAT format, D3D12_CPU_DESCRIPTOR_HANDLE handle)
{
    D3D12_SHADER_RESOURCE_VIEW_DESC desc{};
    desc.Format = format;
    desc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    desc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    desc.Texture2D.MostDetailedMip = 0;
    desc.Texture2D.MipLevels = 1;
    desc.Texture2D.PlaneSlice = 0;
    desc.Texture2D.ResourceMinLODClamp = 0.0f;

    g_Dx12.Device->CreateShaderResourceView(resource, &desc, handle);
}

static void FillAtlasDescriptor(u32 textureIndex)
{
    D3D12_CPU_DESCRIPTOR_HANDLE handle = g_Dx12.SrvHeap.CpuHandle(textureIndex * kDescriptorsPerTexture + 1);

    if (g_Dx12.Textures.Size() > 1 && g_Dx12.Textures[1].Resource)
        CreateTextureSrv(g_Dx12.Textures[1].Resource, g_Dx12.Textures[1].Format, handle);
    else
        CreateNullSrv(handle);
}

static void FillTextureTable(u32 textureIndex)
{
    u32 base = textureIndex * kDescriptorsPerTexture;
    TextureData& data = g_Dx12.Textures[textureIndex];

    if (data.Resource)
        CreateTextureSrv(data.Resource, data.Format, g_Dx12.SrvHeap.CpuHandle(base));
    else
        CreateNullSrv(g_Dx12.SrvHeap.CpuHandle(base));

    FillAtlasDescriptor(textureIndex);
}

static void RefreshAtlasTables()
{
    for (u32 i = 0; i < (u32)g_Dx12.Textures.Size(); ++i)
        FillAtlasDescriptor(i);
}


static void CreateTexture(const u8* pixels, Ref<Texture::Internal::SharedData>& shared, ID3D12GraphicsCommandList* commandList, u32 frameIndex)
{
    HAX_ASSERT(g_Dx12.Device != nullptr && "API not initialized");

    DXGI_FORMAT format = ToDxgiFormat(shared->Format);
    u32 channels = (u32)Texture::GetChannelCount(shared->Format);
    u32 rowPitch = (u32)Texture::GetBytesPerChannel(shared->Format) * channels * (u32)shared->W;
    u32 alignedPitch = Align(rowPitch, D3D12_TEXTURE_DATA_PITCH_ALIGNMENT);

    D3D12_RESOURCE_DESC desc{};
    desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    desc.Width = shared->W;
    desc.Height = shared->H;
    desc.DepthOrArraySize = 1;
    desc.MipLevels = 1;
    desc.Format = format;
    desc.SampleDesc = {1, 0};
    desc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
    desc.Flags = D3D12_RESOURCE_FLAG_NONE;

    D3D12_HEAP_PROPERTIES props{};
    props.Type = D3D12_HEAP_TYPE_DEFAULT;
    props.CreationNodeMask = 1;
    props.VisibleNodeMask = 1;

    D3D12_RESOURCE_STATES initialState = pixels ? D3D12_RESOURCE_STATE_COPY_DEST : D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;

    ID3D12Resource* resource = nullptr;
    HRESULT res = g_Dx12.Device->CreateCommittedResource(&props, D3D12_HEAP_FLAG_NONE, &desc, initialState, nullptr, IID_PPV_ARGS(&resource));
    HAX_PANIC(res == S_OK, L"Unable to create texture: %08X", res);

    if (pixels)
    {
        ID3D12Resource* upload = CreateUploadBuffer((u64)alignedPitch * shared->H);

        void* mapped = nullptr;
        res = upload->Map(0, nullptr, &mapped);
        HAX_PANIC(res == S_OK, L"Unable to map upload buffer: %08X", res);

        for (u32 y = 0; y < shared->H; ++y)
            memcpy((u8*)mapped + (u64)y * alignedPitch, pixels + (u64)y * rowPitch, rowPitch);
        upload->Unmap(0, nullptr);

        D3D12_TEXTURE_COPY_LOCATION dst{};
        dst.pResource = resource;
        dst.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        dst.SubresourceIndex = 0;

        D3D12_TEXTURE_COPY_LOCATION src{};
        src.pResource = upload;
        src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        src.PlacedFootprint.Offset = 0;
        src.PlacedFootprint.Footprint.Format = format;
        src.PlacedFootprint.Footprint.Width = shared->W;
        src.PlacedFootprint.Footprint.Height = shared->H;
        src.PlacedFootprint.Footprint.Depth = 1;
        src.PlacedFootprint.Footprint.RowPitch = alignedPitch;

        commandList->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
        ResourceBarrier(commandList, resource, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);

        g_Dx12.PendingUploads[frameIndex].PushBack(upload);
    }

    TextureData data{};
    data.Resource = resource;
    data.Format = format;
    data.Owned = true;
    data.Shared = shared;
    g_Dx12.Textures.PushBack(data);

    u32 index = (u32)g_Dx12.Textures.Size() - 1;
    HAX_ASSERT(index < kMaxTextures);
    FillTextureTable(index);

    if (index == 1)
        RefreshAtlasTables();
}


static void CreateTexture(void* texture, Ref<Texture::Internal::SharedData>& shared)
{
    HAX_ASSERT(g_Dx12.Device != nullptr && "API not initialized");

    ID3D12Resource* resource = (ID3D12Resource*)texture;
    D3D12_RESOURCE_DESC desc = resource->GetDesc();

    DXGI_FORMAT format;
    if (desc.Format == DXGI_FORMAT_R8G8B8A8_TYPELESS || desc.Format == DXGI_FORMAT_R8G8B8A8_UNORM)
        format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    else if (desc.Format == DXGI_FORMAT_B8G8R8A8_TYPELESS || desc.Format == DXGI_FORMAT_B8G8R8A8_UNORM)
        format = DXGI_FORMAT_B8G8R8A8_UNORM_SRGB;
    else
        format = desc.Format;

    shared->W = (u32)desc.Width;
    shared->H = desc.Height;

    TextureData data{};
    data.Resource = resource;
    data.Format = format;
    data.Owned = false;
    data.Shared = shared;
    g_Dx12.Textures.PushBack(data);

    u32 index = (u32)g_Dx12.Textures.Size() - 1;
    HAX_ASSERT(index < kMaxTextures);
    FillTextureTable(index);

    if (index == 1)
        RefreshAtlasTables();
}

static void UpdateTextureRegion(HTexture tex, const URect& region, const u8* src, ID3D12GraphicsCommandList* commandList, u32 frameIndex)
{
    TextureData& data = g_Dx12.Textures[(usize)tex];
    if (data.Resource == nullptr)
        return;

    u32 channels = (u32)Texture::GetChannelCount(data.Shared->Format);
    u32 rowPitch = (u32)data.Shared->W * channels;
    u32 alignedPitch = Align(rowPitch, D3D12_TEXTURE_DATA_PITCH_ALIGNMENT);
    u32 regionW = region.MaxX - region.MinX;
    u32 regionH = region.MaxY - region.MinY;

    src += data.Shared->W * region.MinY + region.MinX;

    ID3D12Resource* upload = CreateUploadBuffer((u64)alignedPitch * regionH);

    void* mapped = nullptr;
    HRESULT res = upload->Map(0, nullptr, &mapped);
    HAX_PANIC(res == S_OK, L"Unable to map upload buffer: %08X", res);

    for (u32 y = 0; y < regionH; ++y)
        memcpy((u8*)mapped + (u64)y * alignedPitch, src + (u64)y * rowPitch, (u64)regionW * channels);
    upload->Unmap(0, nullptr);

    ResourceBarrier(commandList, data.Resource, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COPY_DEST);

    D3D12_TEXTURE_COPY_LOCATION dst{};
    dst.pResource = data.Resource;
    dst.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    dst.SubresourceIndex = 0;

    D3D12_TEXTURE_COPY_LOCATION source{};
    source.pResource = upload;
    source.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    source.PlacedFootprint.Offset = 0;
    source.PlacedFootprint.Footprint.Format = data.Format;
    source.PlacedFootprint.Footprint.Width = regionW;
    source.PlacedFootprint.Footprint.Height = regionH;
    source.PlacedFootprint.Footprint.Depth = 1;
    source.PlacedFootprint.Footprint.RowPitch = alignedPitch;

    commandList->CopyTextureRegion(&dst, (UINT)region.MinX, (UINT)region.MinY, 0, &source, nullptr);
    ResourceBarrier(commandList, data.Resource, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);

    g_Dx12.PendingUploads[frameIndex].PushBack(upload);
}

static void DestroyTexture(HTexture handle)
{
    HAX_ASSERT(g_Dx12.Device != nullptr && "API not initialized");

    TextureData& data = g_Dx12.Textures[(usize)handle];

    if (data.Resource && data.Owned)
        data.Resource->Release();
    data.Resource = nullptr;
    data.Owned = false;

    u32 base = (u32)(usize)handle * kDescriptorsPerTexture;
    CreateNullSrv(g_Dx12.SrvHeap.CpuHandle(base));

    if ((u32)(usize)handle == 1)
        RefreshAtlasTables();
    else
        FillAtlasDescriptor((u32)(usize)handle);
}


static void ProcessCommands(ID3D12GraphicsCommandList* commandList, u32 frameIndex)
{
    auto& commands = SwapAndGetCommands();
    for (auto& cmd : commands)
    {
        if (auto c = std::get_if<GfxCreateTexture1>(&cmd))
        {
            CreateTexture(c->Pixels.Get(), c->SharedData, commandList, frameIndex);
        }
        else if (auto c = std::get_if<GfxDestroyTexture>(&cmd))
        {
            DestroyTexture(c->Id);
        }
        else if (auto c = std::get_if<GfxUpdateTexture>(&cmd))
        {
            UpdateTextureRegion(c->Id, c->Rect, c->Src.Get(), commandList, frameIndex);
        }
        else if (auto c = std::get_if<GfxCreateTexture2>(&cmd))
        {
            CreateTexture(c->Texture, c->SharedData);
        }
    }
}

static void WaitForFrame(u32 frameIndex)
{
    u64 value = g_Dx12.FrameFence[frameIndex];
    if (value != 0 && g_Dx12.Fence->GetCompletedValue() < value)
    {
        g_Dx12.Fence->SetEventOnCompletion(value, g_Dx12.FenceEvent);
        ::WaitForSingleObject(g_Dx12.FenceEvent, INFINITE);
    }
}

static void ReleasePendingUploads(u32 frameIndex)
{
    for (ID3D12Resource* upload : g_Dx12.PendingUploads[frameIndex])
        if (upload)
            upload->Release();

    g_Dx12.PendingUploads[frameIndex].Clear();
}

static void CopyRenderItems(u32 frameIndex, Vector<GfxItem>& items)
{
    usize totalItems = items.Size();
    u64 needed = (u64)(totalItems > 0 ? totalItems : 1) * sizeof(GfxItem);

    if (g_Dx12.InstanceBuffers[frameIndex] == nullptr || g_Dx12.InstanceBufferCapacities[frameIndex] < needed)
    {
        if (g_Dx12.InstanceBuffers[frameIndex])
        {
            g_Dx12.InstanceBuffers[frameIndex]->Release();
            g_Dx12.InstanceBuffers[frameIndex] = nullptr;
        }

        g_Dx12.InstanceBufferCapacities[frameIndex] = needed + sizeof(GfxItem) * 100;
        g_Dx12.InstanceBuffers[frameIndex] = CreateUploadBuffer(g_Dx12.InstanceBufferCapacities[frameIndex]);
    }

    if (totalItems > 0)
    {
        void* mapped = nullptr;
        HRESULT res = g_Dx12.InstanceBuffers[frameIndex]->Map(0, nullptr, &mapped);
        HAX_PANIC(res == S_OK, L"Unable to map instance buffer: %08X", res);

        memcpy(mapped, items.Data(), totalItems * sizeof(GfxItem));
        g_Dx12.InstanceBuffers[frameIndex]->Unmap(0, nullptr);
    }
}

static void SetupRootConstants(ID3D12GraphicsCommandList* commandList, const Vector2& viewportSize)
{
    float L = 0.0f;
    float R = viewportSize.X;
    float T = 0.0f;
    float B = viewportSize.Y;
    float mvp[16] =
    {
        2.0f / (R - L),    0.0f,               0.0f,   0.0f,
        0.0f,              2.0f / (T - B),     0.0f,   0.0f,
        0.0f,              0.0f,               0.5f,   0.0f,
        (R + L) / (L - R), (T + B) / (B - T),  0.5f,   1.0f,
    };
    commandList->SetGraphicsRoot32BitConstants(0, 16, mvp, 0);
}

static void RenderLayers(ID3D12GraphicsCommandList* commandList, Vector<GfxBatch>& batches)
{
    u32 instanceOffset = 0;
    for (GfxBatch& batch : batches)
    {
        if (batch.ActionMask & GfxBatch::Action_SetClipRect)
        {
            Rect clipRect = batch.ClipRect.Value();
            D3D12_RECT rect
            {
                .left = (LONG)clipRect.Min.X,
                .top = (LONG)clipRect.Min.Y,
                .right = (LONG)clipRect.Max.X,
                .bottom = (LONG)clipRect.Max.Y
            };
            commandList->RSSetScissorRects(1, &rect);
        }

        u32 texture = (u32)batch.Texture;
        commandList->SetGraphicsRootDescriptorTable(1, g_Dx12.SrvHeap.GpuHandle(texture * kDescriptorsPerTexture));

        commandList->DrawInstanced(6, batch.InstancesNum, 0, instanceOffset);
        instanceOffset += batch.InstancesNum;
    }
}


static void RenderFrame(ID3D12GraphicsCommandList* commandList, u32 frameIndex, GfxFrame& frameData)
{
    ID3D12Resource* backBuffer = nullptr;
    HRESULT res = g_Dx12.SwapChain->GetBuffer(frameIndex, IID_PPV_ARGS(&backBuffer));
    HAX_PANIC(res == S_OK, L"Unable to get back buffer: %08X", res);

    g_Dx12.Device->CreateRenderTargetView(backBuffer, nullptr, g_Dx12.RtvHeap.CpuHandle(frameIndex));

    ResourceBarrier(commandList, backBuffer, D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET);

    CopyRenderItems(frameIndex, frameData.Items);

    D3D12_CPU_DESCRIPTOR_HANDLE rtv = g_Dx12.RtvHeap.CpuHandle(frameIndex);
    commandList->OMSetRenderTargets(1, &rtv, FALSE, nullptr);

    // Оверлей накладывается ПОВЕРХ уже отрендеренного кадра игры, поэтому
    // back buffer НЕ очищаем: элементы UI блендятся premultiplied-alpha
    // (ONE / INV_SRC_ALPHA) и сохраняют игровую сцену на фоне.
    // Прежняя очистка в светло-серый цвет (0.9568, alpha=1.0) стирала кадр
    // и давала серый фон позади меню.

    ID3D12DescriptorHeap* heaps[] = {g_Dx12.SrvHeap.Heap};
    commandList->SetDescriptorHeaps(1, heaps);
    commandList->SetGraphicsRootSignature(g_Dx12.RootSignature);
    commandList->SetPipelineState(g_Dx12.PipelineState);

    SetupRootConstants(commandList, frameData.ClientSize);

    D3D12_VIEWPORT viewport
    {
        .TopLeftX = 0.0f,
        .TopLeftY = 0.0f,
        .Width = frameData.ClientSize.X,
        .Height = frameData.ClientSize.Y,
        .MinDepth = 0.0f,
        .MaxDepth = 1.0f
    };
    commandList->RSSetViewports(1, &viewport);

    D3D12_RECT scissor
    {
        .left = 0,
        .top = 0,
        .right = (LONG)frameData.ClientSize.X,
        .bottom = (LONG)frameData.ClientSize.Y
    };
    commandList->RSSetScissorRects(1, &scissor);

    commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    D3D12_VERTEX_BUFFER_VIEW vertexBuffer{};
    vertexBuffer.BufferLocation = g_Dx12.InstanceBuffers[frameIndex]->GetGPUVirtualAddress();
    vertexBuffer.SizeInBytes = (UINT)g_Dx12.InstanceBufferCapacities[frameIndex];
    vertexBuffer.StrideInBytes = sizeof(GfxItem);
    commandList->IASetVertexBuffers(0, 1, &vertexBuffer);

    RenderLayers(commandList, frameData.Batches);

    ResourceBarrier(commandList, backBuffer, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT);
    backBuffer->Release();
}


static void ReleaseResources()
{
    if (g_Dx12.CommandQueue && g_Dx12.Fence && g_Dx12.FenceEvent)
    {
        g_Dx12.FenceValue++;
        g_Dx12.CommandQueue->Signal(g_Dx12.Fence, g_Dx12.FenceValue);
        g_Dx12.Fence->SetEventOnCompletion(g_Dx12.FenceValue, g_Dx12.FenceEvent);
        ::WaitForSingleObject(g_Dx12.FenceEvent, INFINITE);
    }

    for (u32 i = 0; i < kMaxFrames; ++i)
    {
        ReleasePendingUploads(i);

        if (g_Dx12.InstanceBuffers[i])
        {
            g_Dx12.InstanceBuffers[i]->Release();
            g_Dx12.InstanceBuffers[i] = nullptr;
        }
        g_Dx12.InstanceBufferCapacities[i] = 0;

        if (g_Dx12.CommandLists[i])
        {
            g_Dx12.CommandLists[i]->Release();
            g_Dx12.CommandLists[i] = nullptr;
        }

        if (g_Dx12.Allocators[i])
        {
            g_Dx12.Allocators[i]->Release();
            g_Dx12.Allocators[i] = nullptr;
        }
    }

    for (TextureData& data : g_Dx12.Textures)
        if (data.Resource && data.Owned)
        {
            data.Resource->Release();
            data.Resource = nullptr;
        }

    g_Dx12.Textures.Clear();

    if (g_Dx12.PipelineState)
    {
        g_Dx12.PipelineState->Release();
        g_Dx12.PipelineState = nullptr;
    }

    if (g_Dx12.RootSignature)
    {
        g_Dx12.RootSignature->Release();
        g_Dx12.RootSignature = nullptr;
    }

    if (g_Dx12.SrvHeap.Heap)
    {
        g_Dx12.SrvHeap.Heap->Release();
        g_Dx12.SrvHeap = {};
    }

    if (g_Dx12.RtvHeap.Heap)
    {
        g_Dx12.RtvHeap.Heap->Release();
        g_Dx12.RtvHeap = {};
    }

    if (g_Dx12.Fence)
    {
        g_Dx12.Fence->Release();
        g_Dx12.Fence = nullptr;
    }

    if (g_Dx12.FenceEvent)
    {
        ::CloseHandle(g_Dx12.FenceEvent);
        g_Dx12.FenceEvent = nullptr;
    }

    g_Dx12.FenceValue = 0;
    for (u32 i = 0; i < kMaxFrames; ++i)
        g_Dx12.FrameFence[i] = 0;

    g_Dx12.FramesNum = 0;
    g_Dx12.CommandQueue = nullptr;
    g_Dx12.SwapChain = nullptr;
    g_Dx12.Device = nullptr;
}

bool Graphics::Dx12::Init(const InitInfo& info)
{
    HAX_ASSERT(info.Device != nullptr);
    HAX_ASSERT(info.CommandQueue != nullptr);
    HAX_ASSERT(info.SwapChain != nullptr);
    HAX_ASSERT(g_Dx12.Device == nullptr && "API already initialized");

    g_Dx12.Device = info.Device;
    g_Dx12.CommandQueue = info.CommandQueue;
    g_Dx12.SwapChain = info.SwapChain;

    DXGI_SWAP_CHAIN_DESC swapChainDesc{};
    HRESULT res = g_Dx12.SwapChain->GetDesc(&swapChainDesc);
    HAX_PANIC(res == S_OK, L"Unable to get swap chain desc: %08X", res);

    g_Dx12.FramesNum = swapChainDesc.BufferCount;
    HAX_ASSERT(g_Dx12.FramesNum >= 1 && g_Dx12.FramesNum <= kMaxFrames);

    if (!CreateRootSignature())
    {
        ReleaseResources();
        return false;
    }

    if (!CreatePipelineState(swapChainDesc.BufferDesc.Format))
    {
        ReleaseResources();
        return false;
    }

    if (!CreateDescriptorHeap(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, kMaxTextures * kDescriptorsPerTexture, true, g_Dx12.SrvHeap))
    {
        ReleaseResources();
        return false;
    }

    if (!CreateDescriptorHeap(D3D12_DESCRIPTOR_HEAP_TYPE_RTV, g_Dx12.FramesNum, false, g_Dx12.RtvHeap))
    {
        ReleaseResources();
        return false;
    }

    res = g_Dx12.Device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&g_Dx12.Fence));
    HAX_PANIC(res == S_OK, L"Unable to create fence: %08X", res);

    g_Dx12.FenceEvent = ::CreateEventW(nullptr, FALSE, FALSE, nullptr);
    HAX_ASSERT(g_Dx12.FenceEvent != nullptr);

    for (u32 i = 0; i < g_Dx12.FramesNum; ++i)
    {
        res = g_Dx12.Device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&g_Dx12.Allocators[i]));
        HAX_PANIC(res == S_OK, L"Unable to create command allocator: %08X", res);

        res = g_Dx12.Device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, g_Dx12.Allocators[i], nullptr, IID_PPV_ARGS(&g_Dx12.CommandLists[i]));
        HAX_PANIC(res == S_OK, L"Unable to create command list: %08X", res);

        res = g_Dx12.CommandLists[i]->Close();
        HAX_PANIC(res == S_OK, L"Unable to close command list: %08X", res);
    }

    g_Dx12.Textures.PushBack({});
    FillTextureTable(0);

    return true;
}


bool Graphics::Dx12::Inited()
{
    return g_Dx12.Device != nullptr;
}

void Graphics::Dx12::Render()
{
    HAX_ASSERT(g_Dx12.Device != nullptr && "API not initialized");

    u32 frameIndex = g_Dx12.SwapChain->GetCurrentBackBufferIndex();

    WaitForFrame(frameIndex);
    ReleasePendingUploads(frameIndex);

    ID3D12CommandAllocator* allocator = g_Dx12.Allocators[frameIndex];
    ID3D12GraphicsCommandList* commandList = g_Dx12.CommandLists[frameIndex];

    HRESULT res = allocator->Reset();
    HAX_PANIC(res == S_OK, L"Unable to reset command allocator: %08X", res);

    res = commandList->Reset(allocator, nullptr);
    HAX_PANIC(res == S_OK, L"Unable to reset command list: %08X", res);

    ProcessCommands(commandList, frameIndex);

    auto& frameData = GfxFrame::GetFront();
    RenderFrame(commandList, frameIndex, frameData);

    res = commandList->Close();
    HAX_PANIC(res == S_OK, L"Unable to close command list: %08X", res);

    ID3D12CommandList* commandLists[] = {commandList};
    g_Dx12.CommandQueue->ExecuteCommandLists(1, commandLists);

    g_Dx12.FenceValue++;
    res = g_Dx12.CommandQueue->Signal(g_Dx12.Fence, g_Dx12.FenceValue);
    HAX_PANIC(res == S_OK, L"Unable to signal fence: %08X", res);
    g_Dx12.FrameFence[frameIndex] = g_Dx12.FenceValue;
}

void Graphics::Dx12::Shutdown()
{
    ReleaseResources();
}

