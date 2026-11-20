#pragma once

#include "../assert.h"
#include "../types.h"

template<TriCo T>
struct Span
{
                            Span() = default;
                            Span(T* data, size_t size) : m_Data(data), m_Size(size) {}
    template<size_t N>      Span(T (&arr)[N]) : m_Data(arr), m_Size(N) {}
    template<typename Cont> Span(Cont& c) : m_Data(c.begin()), m_Size(c.Size()) {}

    const T&                operator[](size_t idx) const        { HAX_ASSERT(idx < m_Size); return m_Data[idx]; }
    T&                      operator[](size_t idx)              { HAX_ASSERT(idx < m_Size); return m_Data[idx]; }

    const T*                begin() const                       { return m_Data; }
    T*                      begin()                             { return m_Data; }
    const T*                end()   const                       { return m_Data + m_Size; }
    T*                      end()                               { return m_Data + m_Size; }

    usize                   Size() const                        { return m_Size; }
    bool                    Empty() const                       { return m_Size == 0; }

    const T*                Data() const                        { return m_Data; }

private:
    T*                      m_Data = nullptr;
    usize                   m_Size = 0;
};