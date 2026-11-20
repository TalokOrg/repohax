#pragma once

#include <type_traits>

using i8  = signed char;
using i16 = short;
using i32 = int;
using i64 = long long;

using u8  = unsigned char;
using u16 = unsigned short;
using u32 = unsigned int;
using u64 = unsigned long long;

using f32 = float;
using f64 = double;

using c8  = char;
using c16 = wchar_t;

#if defined(_WIN64)
using usize = u64;
using isize = i64;
using uptr  = u64;
using iptr  = i64;
#else
using usize = u32;
using isize = i32;
using uptr  = u32;
using iptr  = i32;
#endif

template <typename T> concept TriCo = std::is_trivially_copyable_v<T>;

template <typename T, size_t N>
constexpr size_t countof(const T(&)[N]) noexcept 
{
    return N;
}