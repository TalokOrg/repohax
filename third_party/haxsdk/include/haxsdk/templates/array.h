#pragma once

#include "../types.h"

#include <initializer_list>

template <TriCo T, usize N>
struct Array
{
    constexpr               Array() = default;
    constexpr               Array(const T& val) { for (usize i = 0; i < N; ++i) m_Data[i] = val; }
    constexpr               Array(std::initializer_list<T> list) { HAX_ASSERT(list.size() <= N); usize i = 0; for (const auto& item : list) m_Data[i++] = item; for (; i < N; ++i) m_Data[i] = T{}; }
                    
    constexpr usize        Size() const { return N; }

    constexpr T&            operator[](usize index)                { HAX_ASSERT(index < N); return m_Data[index]; }
    constexpr const T&      operator[](usize index) const          { HAX_ASSERT(index < N); return m_Data[index]; }

    constexpr bool          operator==(const Array<T, N>& o) const  { for (usize i = 0; i < N; ++i) if (m_Data[i] != o.m_Data[i]) return false; return true; }
    Array&                  operator=(const Array& o) = default;

    constexpr T*            begin()                                 { return m_Data; }
    constexpr const T*      begin() const                           { return m_Data; }
    constexpr T*            end()                                   { return m_Data + N; }
    constexpr const T*      end() const                             { return m_Data + N; }

private:
    T                       m_Data[N];
};