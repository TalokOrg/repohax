#pragma once

#include "types.h"
#include "assert.h"
#include <cmath>

template <TriCo T> __forceinline constexpr void Swap(T& a, T& b) noexcept { T temp = a; a = b; b = temp; }
template <TriCo T> __forceinline constexpr T Max(T a, T b) noexcept { return (a < b) ? b : a; }
template <TriCo T> __forceinline constexpr T Min(T a, T b) noexcept { return (b < a) ? b : a; }

constexpr f32 kPi = 3.14159265358979323846f;

template <TriCo T> __forceinline constexpr T Clamp(T v, T lo, T hi) noexcept { return (v < lo) ? lo : (hi < v) ? hi : v; }
template <TriCo T> __forceinline constexpr T Lerp(T a, T b, f32 t) noexcept { return static_cast<T>(a + t * (b - a)); }
template <TriCo T> __forceinline constexpr T Abs(T v) noexcept { return v < 0 ? -v : v; }

__forceinline f32 Sqrt(f32 v) noexcept { HAX_ASSERT(v >= 0.f); return std::sqrtf(v); }
__forceinline f32 Sin(f32 radians) noexcept { return std::sinf(radians); }
__forceinline f32 Cos(f32 radians) noexcept { return std::cosf(radians); }

__forceinline f32 Floor(f32 v) noexcept { return std::floorf(v); }
__forceinline f32 Ceil(f32 v) noexcept { return std::ceilf(v); }
__forceinline f32 Round(f32 v) noexcept { return std::roundf(v); }

__forceinline constexpr f32 Trunc(f32 v) noexcept { return v < 0.f ? -static_cast<f32>(static_cast<i32>(-v)) : static_cast<f32>(static_cast<i32>(v)); }
__forceinline constexpr f32 Mod(f32 x, f32 y) noexcept { if (y == 0.f) return 0.f; return x - Trunc(x / y) * y; }

__forceinline constexpr f32 RadToDeg(f32 angleRad) noexcept { return angleRad * 180.f / kPi; }
__forceinline constexpr f32 DegToRad(f32 angleDeg) noexcept { return angleDeg * kPi / 180.f; }

struct Vector2
{
    __forceinline constexpr bool        operator==(const Vector2& o) const noexcept = default;
    __forceinline constexpr bool        operator!=(const Vector2& o) const noexcept = default;
    __forceinline constexpr explicit    operator bool() const noexcept              { return X != 0.f && Y != 0.f; }

    __forceinline constexpr Vector2     operator-() const noexcept                  { return Vector2(-X, -Y); }
    __forceinline constexpr Vector2     operator*(f32 v) const noexcept             { return Vector2(X * v, Y * v); }
    __forceinline constexpr Vector2     operator*(const Vector2& o) const noexcept  { return Vector2(X * o.X, Y * o.Y); }
    __forceinline constexpr Vector2     operator/(f32 v) const noexcept             { return Vector2(X / v, Y / v); }
    __forceinline constexpr Vector2     operator/(const Vector2& o) const noexcept  { return Vector2(X / o.X, Y / o.Y); }
    __forceinline constexpr Vector2     operator+(const Vector2& o) const noexcept  { return Vector2(X + o.X, Y + o.Y); }
    __forceinline constexpr Vector2     operator-(const Vector2& o) const noexcept  { return Vector2(X - o.X, Y - o.Y); }

    __forceinline constexpr Vector2&    operator*=(f32 rhs) noexcept              { X *= rhs; Y *= rhs; return *this; }
    __forceinline constexpr Vector2&    operator/=(f32 rhs) noexcept              { X /= rhs; Y /= rhs; return *this; }
    __forceinline constexpr Vector2&    operator+=(const Vector2& rhs) noexcept   { X += rhs.X; Y += rhs.Y; return *this; }
    __forceinline constexpr Vector2&    operator-=(const Vector2& rhs) noexcept   { X -= rhs.X; Y -= rhs.Y; return *this; }
    __forceinline constexpr Vector2&    operator*=(const Vector2& rhs) noexcept   { X *= rhs.X; Y *= rhs.Y; return *this; }
    __forceinline constexpr Vector2&    operator/=(const Vector2& rhs) noexcept   { X /= rhs.X; Y /= rhs.Y; return *this; }

    __forceinline constexpr f32         LengthSq() const noexcept                   { return X * X + Y * Y; }
    __forceinline f32                   Length() const noexcept                     { return Sqrt(X * X + Y * Y); }

    f32                                 X, Y;
};

__forceinline constexpr Vector2 operator*(f32 lhs, const Vector2& rhs) noexcept { return Vector2(lhs * rhs.X, lhs * rhs.Y); }
__forceinline constexpr Vector2 Min(const Vector2& v1, const Vector2& v2) noexcept { return Vector2(Min(v1.X, v2.X), Min(v1.Y, v2.Y)); }
__forceinline constexpr Vector2 Max(const Vector2& v1, const Vector2& v2) noexcept { return Vector2(Max(v1.X, v2.X), Max(v1.Y, v2.Y)); }
__forceinline Vector2 Round(const Vector2& v) noexcept { return Vector2(Round(v.X), Round(v.Y)); }
__forceinline Vector2 Floor(const Vector2& v) noexcept { return Vector2(Floor(v.X), Floor(v.Y)); }
__forceinline Vector2 Trunc(const Vector2& v) noexcept { return Vector2(Trunc(v.X), Trunc(v.Y)); }

struct Vector3
{
    __forceinline constexpr Vector3     operator+(f32 rhs) const noexcept           { return Vector3(X + rhs, Y + rhs, Z + rhs); }
    __forceinline constexpr Vector3     operator-(f32 rhs) const noexcept           { return Vector3(X - rhs, Y - rhs, Z - rhs); }

    f32                                 X, Y, Z;
};

struct Vector4
{
    constexpr Vector4() noexcept = default;
    __forceinline constexpr Vector4(f32 x, f32 y, f32 z, f32 w) noexcept : X(x), Y(y), Z(z), W(w) {}
    __forceinline constexpr Vector4(f32 v) noexcept : X(v), Y(v), Z(v), W(v) {}

    __forceinline constexpr Vector4     operator+(f32 rhs) const noexcept           { return Vector4(X + rhs, Y + rhs, Z + rhs, W + rhs); }
    __forceinline constexpr Vector4     operator-(f32 rhs) const noexcept           { return Vector4(X - rhs, Y - rhs, Z - rhs, W - rhs); }

    f32                                 X, Y, Z, W;
};

struct Rect
{
    __forceinline static constexpr Rect FromFloats(f32 xMin, f32 yMin, f32 xMax, f32 yMax) noexcept { return { { xMin, yMin }, { xMax, yMax } }; }
    __forceinline static constexpr Rect FromMinMax(const Vector2& min, const Vector2& max) noexcept { return { min, max }; }
    __forceinline static constexpr Rect FromPosSize(const Vector2& pos, const Vector2& size) noexcept { return { pos, pos + size }; }

    __forceinline constexpr bool        operator==(const Rect& o) const noexcept    { return Min == o.Min && Max == o.Max; }
    __forceinline constexpr bool        operator!=(const Rect& o) const noexcept    { return !(*this == o); }

    __forceinline constexpr Vector2     GetCenter() const noexcept                  { return Vector2((Min.X + Max.X) * 0.5f, (Min.Y + Max.Y) * 0.5f); }
    __forceinline constexpr Vector2     GetSize() const noexcept                    { return Max - Min; }
    __forceinline constexpr Vector2     GetTL() const noexcept                      { return Min; }
    __forceinline constexpr Vector2     GetTR() const noexcept                      { return Vector2(Max.X, Min.Y); }
    __forceinline constexpr Vector2     GetBL() const noexcept                      { return Vector2(Min.X, Max.Y); }
    __forceinline constexpr Vector2     GetBR() const noexcept                      { return Max; }
    __forceinline constexpr f32         GetWidth() const noexcept                   { return Max.X - Min.X; }
    __forceinline constexpr f32         GetHeight() const noexcept                  { return Max.Y - Min.Y; }

    __forceinline constexpr bool        Contains(const Vector2& p) const noexcept   { return p.X >= Min.X && p.Y >= Min.Y && p.X < Max.X && p.Y < Max.Y; }
    __forceinline constexpr bool        Contains(const Rect& r) const noexcept      { return Contains(r.Min) && Contains(r.Max); }
    __forceinline constexpr bool        Intersects(const Rect& r) const noexcept    { return r.Min.X < Max.X && r.Min.Y < Max.Y && r.Max.X > Min.X && r.Max.Y > Min.Y; }
    __forceinline constexpr void        ClipWith(const Rect& o) noexcept            { Min = ::Max(o.Min, Min); Max = ::Min(o.Max, Max); }
    __forceinline constexpr Rect        Intersect(const Rect& o) const noexcept     { return Rect(::Max(o.Min, Min), ::Min(o.Max, Max)); }
    __forceinline constexpr bool        IsInverted() const noexcept                 { return Min.X > Max.X || Min.Y > Max.Y; }

    __forceinline constexpr void        Add(const Vector2& p) noexcept              { if (Min.X > p.X) Min.X = p.X; if (Min.Y > p.Y) Min.Y = p.Y; if (Max.X < p.X) Max.X = p.X; if (Max.Y < p.Y) Max.Y = p.Y; }
    __forceinline constexpr void        Add(const Rect& r) noexcept                 { if (Min.X > r.Min.X) Min.X = r.Min.X; if (Min.Y > r.Min.Y) Min.Y = r.Min.Y; if (Max.X < r.Max.X) Max.X = r.Max.X; if (Max.Y < r.Max.Y) Max.Y = r.Max.Y; }

    Vector2                             Min, Max;
};

struct URect
{
    __forceinline constexpr bool        IsInverted() const noexcept                 { return MinX > MaxX || MinY > MaxY; }

    u32                                 MinX, MinY, MaxX, MaxY;
};

struct Point
{
    i32                                 X, Y;
};