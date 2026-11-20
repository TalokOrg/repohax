#pragma once

#include "../math.h"

struct Color;

struct LinearColor
{
    constexpr                   LinearColor() = default;
    constexpr                   LinearColor(f32 r, f32 g, f32 b, f32 a = 1.f) : R(r), G(g), B(b), A(a) {}
    constexpr                   LinearColor(const Color& color);
    constexpr                   LinearColor(u32 hex);

    constexpr LinearColor&      operator*=(f32 rhs) { R *= rhs; G *= rhs; B *= rhs; return *this; }

    constexpr Color             ToColor() const;

    constexpr Vector4            ToHSV() const;
    static constexpr LinearColor FromHSV(f32 h, f32 s, f32 v, f32 a = 1.f);

    LinearColor                 Brighten(f32 factor) const;
    LinearColor                 Darken(f32 factor) const;

    static const LinearColor    White;
    static const LinearColor    Gray;
    static const LinearColor    Black;
    static const LinearColor    Transparent;
    static const LinearColor    Red;
    static const LinearColor    Green;
    static const LinearColor    Blue;
    static const LinearColor    Yellow;

    union
    {
        struct                  { f32 R, G, B, A; };
        f32                   RGBA[4]{1.f, 1.f, 1.f, 1.f};
    };
};

inline constexpr LinearColor LinearColor::White(1.f,1.f,1.f);
inline constexpr LinearColor LinearColor::Gray(0.5f,0.5f,0.5f);
inline constexpr LinearColor LinearColor::Black(0,0,0);
inline constexpr LinearColor LinearColor::Transparent(0,0,0,0);
inline constexpr LinearColor LinearColor::Red(1.f,0,0);
inline constexpr LinearColor LinearColor::Green(0,1.f,0);
inline constexpr LinearColor LinearColor::Blue(0,0,1.f);
inline constexpr LinearColor LinearColor::Yellow(1.f,1.f,0);

struct Color
{
    constexpr                   Color() = default;
    constexpr                   Color(const Color& c) = default;
    constexpr                   Color(u8 r, u8 g, u8 b, u8 a = 255) : R(r), G(g), B(b), A(a) {}

    constexpr                   Color(u32 col) : A(col & 0xFF),
                                                    B((col >> 8) & 0xFF),
                                                    G((col >> 16) & 0xFF),
                                                    R((col >> 24) & 0xFF) {}

    constexpr bool              IsTransparent() const { return A == 0; }

    static const Color          White;
    static const Color          Black;
    static const Color          Transparent;
    static const Color          Red;
    static const Color          Green;
    static const Color          Blue;
    static const Color          Yellow;
    static const Color          Cyan;
    static const Color          Magenta;
    static const Color          Orange;
    static const Color          Purple;
    static const Color          Turquoise;
    static const Color          Silver;
    static const Color          Emerald;

    union
    {
        struct                  { u8 R, G, B, A; };
        u32                  Bits = 0xFFFFFFFF;
    };
};

inline constexpr Color Color::White(255,255,255);
inline constexpr Color Color::Black(0,0,0);
inline constexpr Color Color::Transparent(0, 0, 0, 0);
inline constexpr Color Color::Red(255,0,0);
inline constexpr Color Color::Green(0,255,0);
inline constexpr Color Color::Blue(0,0,255);
inline constexpr Color Color::Yellow(255,255,0);
inline constexpr Color Color::Cyan(0,255,255);
inline constexpr Color Color::Magenta(255,0,255);
inline constexpr Color Color::Orange(243, 156, 18);
inline constexpr Color Color::Purple(169, 7, 228);
inline constexpr Color Color::Turquoise(26, 188, 156);
inline constexpr Color Color::Silver(189, 195, 199);
inline constexpr Color Color::Emerald(46, 204, 113);

constexpr LinearColor Lerp(const LinearColor& a, const LinearColor& b, f32 t)
{
    return LinearColor
    (
        Lerp(a.R, b.R, t),
        Lerp(a.G, b.G, t),
        Lerp(a.B, b.B, t),
        Lerp(a.A, b.A, t)
    );
}

constexpr Color Lerp(const Color& a, const Color& b, f32 t)
{
    return Lerp(LinearColor(a), LinearColor(b), t).ToColor();
}

constexpr Vector4 LinearColor::ToHSV() const
{
    f32 r = R;
    f32 g = G;
    f32 b = B;
    f32 a = A;

    f32 K = 0.f;
    if (g < b)
    {
        Swap(g, b);
        K = -1.f;
    }
    if (r < g)
    {
        Swap(r, g);
        K = -2.f / 6.f - K;
    }

    const f32 chroma = r - (g < b ? g : b);
    f32 h = Abs(K + (g - b) / (6.f * chroma + 1e-20f));
    f32 s = chroma / (r + 1e-20f);
    f32 v = r;

    return {h, s, v, a};
}

constexpr LinearColor LinearColor::FromHSV(f32 h, f32 s, f32 v, f32 a)
{
    f32 r, g, b;

    if (s == 0.0f)
    {
        r = g = b = v;
        return LinearColor(r, g, b);
    }

    h = Mod(h, 1.0f) / (60.0f / 360.0f);
    int   i = (int)h;
    f32 f = h - (f32)i;
    f32 p = v * (1.0f - s);
    f32 q = v * (1.0f - s * f);
    f32 t = v * (1.0f - s * (1.0f - f));

    switch (i)
    {
        case 0: r = v; g = t; b = p; break;
        case 1: r = q; g = v; b = p; break;
        case 2: r = p; g = v; b = t; break;
        case 3: r = p; g = q; b = v; break;
        case 4: r = t; g = p; b = v; break;
        case 5: 
        default: r = v; g = p; b = q; break;
    }

    return LinearColor(r, g, b);
}

constexpr f32 k1To255 = 1.f / 255.f;
constexpr LinearColor::LinearColor(const Color& color) : R(static_cast<f32>(color.R) * k1To255), 
                                                         G(static_cast<f32>(color.G) * k1To255), 
                                                         B(static_cast<f32>(color.B) * k1To255), 
                                                         A(static_cast<f32>(color.A) * k1To255) {}

constexpr LinearColor::LinearColor(u32 hex) : LinearColor(Color(hex)) {}

constexpr Color LinearColor::ToColor() const
{
    return Color
    (
        (u8)(0.5f + Clamp(R, 0.f, 1.f) * 255.f),
        (u8)(0.5f + Clamp(G, 0.f, 1.f) * 255.f),
        (u8)(0.5f + Clamp(B, 0.f, 1.f) * 255.f),
        (u8)(0.5f + Clamp(A, 0.f, 1.f) * 255.f)
    );
}