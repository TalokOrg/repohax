#include "../../include/haxsdk/core/texture.h"
#include "../../include/haxsdk/templates/ref.h"
#include "../graphics/gfx_command.h"

#include <wrl/client.h>
#include <wincodec.h>
#pragma comment(lib, "Windowscodecs.lib")

using Microsoft::WRL::ComPtr;

struct TextureManager
{
    bool Inited = false;
    Vector<Ref<Texture::Internal::SharedData>> CreatedTextures{};
};

static TextureManager g_Manager;

HTexture Texture::Create(const Ref<u8[]>& pixels, u32 w, u32 h, Format fmt)
{
    usize id = g_Manager.CreatedTextures.Size();
    auto shared = MakeShared<Texture::Internal::SharedData>(w, h, fmt);
    g_Manager.CreatedTextures.PushBack(shared);

    GfxCommand cmd = GfxCreateTexture1
    {
        .Id = (HTexture)id,
        .Pixels = pixels,
        .SharedData = shared
    };

    PushCommand(cmd);
    return (HTexture)id;
}

HTexture Texture::CreateFromImage(Span<const u8> image)
{
    ComPtr<IWICImagingFactory> pFactory;
    HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&pFactory));
    HAX_ASSERT(SUCCEEDED(hr) && "Failed to create WIC Factory");

    ComPtr<IWICStream> pWICStream;
    hr = pFactory->CreateStream(&pWICStream);
    HAX_ASSERT(SUCCEEDED(hr));

    hr = pWICStream->InitializeFromMemory(const_cast<BYTE*>(image.Data()), (DWORD)image.Size());
    HAX_ASSERT(SUCCEEDED(hr) && "Invalid image data in memory");

    ComPtr<IWICBitmapDecoder> pDecoder;
    hr = pFactory->CreateDecoderFromStream(pWICStream.Get(), NULL, WICDecodeMetadataCacheOnLoad, &pDecoder);
    HAX_ASSERT(SUCCEEDED(hr) && "Failed to decode image");

    ComPtr<IWICBitmapFrameDecode> pFrame;
    hr = pDecoder->GetFrame(0, &pFrame);
    HAX_ASSERT(SUCCEEDED(hr));

    u32 w, h;
    pFrame->GetSize(&w, &h);

    ComPtr<IWICFormatConverter> pConverter;
    hr = pFactory->CreateFormatConverter(&pConverter);
    HAX_ASSERT(SUCCEEDED(hr));

    hr = pConverter->Initialize
    (
        pFrame.Get(),
        GUID_WICPixelFormat32bppRGBA,
        WICBitmapDitherTypeNone,
        NULL, 0.0f,
        WICBitmapPaletteTypeCustom
    );
    HAX_ASSERT(SUCCEEDED(hr));

    u8* pixels = new u8[w * h * 4];
    hr = pConverter->CopyPixels(NULL, w * 4, w * h * 4, pixels);
    HAX_ASSERT(SUCCEEDED(hr));

    return Create(Ref<u8[]>{pixels}, w, h);
}

HTexture Texture::CreateFromNative(void* nativeTex, Format fmt)
{
    usize id = g_Manager.CreatedTextures.Size();
    auto shared = MakeShared<Texture::Internal::SharedData>();
    g_Manager.CreatedTextures.PushBack(shared);

    GfxCommand cmd = GfxCreateTexture2
    {
        .Id = (HTexture)id,
        .Texture = nativeTex,
        .SharedData = shared
    };

    PushCommand(cmd);
    return (HTexture)id;
}

int Texture::GetChannelCount(Format format)
{
    switch (format)
    {
        case Format::R8_UNorm:
            return 1;
        case Format::R8G8B8A8_UNorm:
        case Format::R8G8B8A8_SRGB:
            return 4;
    }

    return 0;
}

int Texture::GetBytesPerChannel(Format format)
{
    switch (format)
    {
        case Format::R8_UNorm:
        case Format::R8G8B8A8_UNorm:
        case Format::R8G8B8A8_SRGB:
            return 1;
    }

    return 0;
}

Vector2 Texture::GetSize(HTexture tex)
{
    if (tex == HTexture::Invalid)
        return {0.f, 0.f};

    auto& shared = g_Manager.CreatedTextures[(usize)tex];
    return Vector2((float)shared->W, (float)shared->H);
}

void Texture::Update(HTexture tex, const URect& rect, const Ref<u8[]>& src)
{
    if (tex == HTexture::Invalid)
        return;

    GfxCommand cmd = GfxUpdateTexture
    {
        .Id = tex,
        .Rect = rect,
        .Src = src
    };

    PushCommand(cmd);
}

void Texture::Destroy(HTexture tex)
{
    if (tex != HTexture::Invalid)
    {
        GfxCommand cmd = GfxDestroyTexture{.Id = tex};
        PushCommand(cmd);
    }
}

void Texture::Internal::Init()
{
    HAX_ASSERT(!g_Manager.Inited);
    g_Manager.Inited = true;

    g_Manager.CreatedTextures.Resize(1);
}

void Texture::Internal::Shutdown()
{
    HAX_ASSERT(g_Manager.Inited);

    for (usize i = 1; i < g_Manager.CreatedTextures.Size(); ++i)
        Texture::Destroy((HTexture)i);

    g_Manager = {};
}