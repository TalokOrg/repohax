#pragma once

#include "../../include/haxsdk/math.h"
#include "../../include/haxsdk/core/color.h"
#include "../../include/haxsdk/templates/optional.h"
#include "../../include/haxsdk/templates/vector.h"
#include "../../include/haxsdk/core/texture.h"

struct GfxItem
{
    enum class Type
    {
        Nop = 0,
        Ellipse = 1,
        Rect = 2,
        Triangle = 3,
        Line = 4,
        Image = 5,
        MsdfGlyph = 6,
        Glyph = 7,
        Logo = 8
    };

    bool operator==(const GfxItem& other) const { return memcmp(this, &other, sizeof(GfxItem)) == 0; }

    union
    {
        struct
        {
            float Params14[4];
            float Params58[4];
            float Params912[4];
            float Param13;
            float Param14;
        };

        struct { Vector2 Center; Vector2 R; float BorderTh; } Ellipse;
        struct { Vector2 Min; Vector2 Max; Vector4 R; float BorderTh; } Rect;
        struct { Vector2 A; Vector2 B; float Th; } Line;
        struct { Vector2 A; Vector2 B; Vector2 C; float BorderTh; } Triangle;
        struct { Vector2 A; Vector2 B; Vector2 UVmin; Vector2 UVmax; float R; } Image;
        struct { Vector2 A; Vector2 B; Vector2 UVmin; Vector2 UVmax; } Glyph;
        struct { Vector2 A; Vector2 B; } Logo;
    };

    Type Type;
    Color Color1, Color2;
    float Sin, Cos;
};

struct GfxBatch
{
    enum Action : u32
    {
        Action_None = 0,
        Action_SetClipRect = 1 << 0,
        Action_SetTexture = 1 << 1,
        Action_SetFont = 1 << 2,
    };

    Optional<Rect>  ClipRect;
    HTexture        Texture;
    u32          InstancesNum;
    u32          ActionMask = Action_None;
};

struct GfxFrame
{
    static GfxFrame& GetFront();
    static GfxFrame& GetBack();
    static void RefreshSpare();

    Vector<GfxItem> Items;
    Vector<GfxBatch> Batches;
    Vector2 ClientSize;
};