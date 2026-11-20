#pragma once

//#include "hax_string_view.h"

#include "types.h"

#ifdef _WIN64
static constexpr size_t kFnvOffset = 0xcbf29ce484222325ULL;
static constexpr size_t kFnvPrime  = 0x100000001b3ULL;
#else
static constexpr size_t kFnvOffset = 0x811c9dc5U;
static constexpr size_t kFnvPrime  = 0x01000193U;
#endif

inline size_t Hash(const void* data, size_t sizeBytes, size_t seed = kFnvOffset) 
{
    const uint8_t* ptr = static_cast<const uint8_t*>(data);
    for (size_t i = 0; i < sizeBytes; ++i) 
    {
        seed ^= ptr[i];
        seed *= kFnvPrime;
    }
    return seed;
}

template <TriCo T>
inline size_t Hash(const T& v)
{
    T tmp = v;
    __builtin_zero_non_value_bits(&tmp);

    return Hash(&tmp, sizeof(T));
}

inline constexpr size_t Hash(int v)             { return static_cast<size_t>(v); }
inline constexpr size_t Hash(int64_t v)           { return static_cast<size_t>(v); }
inline constexpr size_t Hash(unsigned int v)    { return static_cast<size_t>(v); }