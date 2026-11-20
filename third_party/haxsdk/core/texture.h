#pragma once

#include "../types.h"
#include "../math.h"
#include "../templates/span.h"
#include "../templates/ref.h"

enum class HTexture : usize { Invalid = 0 };

namespace Texture
{
    enum class Format
    {
        R8_UNorm,
        R8G8B8A8_UNorm,
        R8G8B8A8_SRGB
    };

    HTexture Create(const Ref<u8[]>& pixels, u32 w, u32 h, Format fmt = Format::R8G8B8A8_UNorm);
    HTexture CreateFromImage(Span<const u8> image);
    HTexture CreateFromNative(void* nativeTex, Format fmt = Format::R8G8B8A8_UNorm);
    int GetChannelCount(Format format);
    int GetBytesPerChannel(Format format);
    
    Vector2 GetSize(HTexture tex);
    void Update(HTexture tex, const URect& rect, const Ref<u8[]>& src);
    void Destroy(HTexture tex);

    namespace Internal
    {
        struct SharedData
        {
            u32 W, H;
            Format Format;
        };

        void Init();
        void Shutdown();
    }
}