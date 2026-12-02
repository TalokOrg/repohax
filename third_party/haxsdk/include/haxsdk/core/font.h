#pragma once

#include "../types.h"
#include "../templates/string.h"
#include "../templates/span.h"
#include "../math.h"

enum class HFont : usize { Invalid = 0 };

namespace Font
{
    enum class Weight : u32
    {
        Thin        = 100,
        ExtraLight  = 200,
        UltraLight  = 200,
        Light       = 300,
        SemiLight   = 350,
        Normal      = 400,
        Regular     = 400,
        Medium      = 500,
        SemiBold    = 600,
        DemiBold    = 600,
        Bold        = 700,
        ExtraBold   = 800,
        UltraBold   = 800,
        Black       = 900,
        Heavy       = 900,
        ExtraBlack  = 950,
        UltraBlack  = 950
    };

    struct Metrics
    {
        f32 Ascent;
        f32 CapHeight;
        f32 Descent;
        f32 LineHeight;
    };

    struct Glyph
    {
        bool Baked;

        f32 OffX, OffY;
        i32 W, H;
        Vector2 UV0, UV1;
        f32 Advance;
    };

    HFont LoadFromMemory(Span<const u8> bytes);
    HFont LoadSystem(const c16* family, Weight weight = Weight::Regular, bool italic = false);
    void Unload(HFont font);

    Metrics GetMetrics(HFont font, f32 size);
    f32 GetAscent(HFont font, f32 size);
    f32 GetDescent(HFont font, f32 size);
    f32 GetCapHeight(HFont font, f32 size);
    f32 GetLineHeight(HFont font, f32 size);

    Vector2 CalcTextSize(HFont font, WStringView text, f32 size, f32 spacing = 1.f);
    Vector2 GetGlyphSize(HFont font, c16 sym, f32 size);
    void BakeRange(HFont font, c16 from, c16 to, u32 size);

    namespace Internal
    {
        void Init();
        void Shutdown();
        void SendFontAtlas();
        const Glyph& GetGlyph(HFont font, u32 sym, u32 size);
        inline const Glyph& GetGlyph(HFont font, u32 sym, f32 size) { return GetGlyph(font, sym, (u32)Round(size)); }
    }
}