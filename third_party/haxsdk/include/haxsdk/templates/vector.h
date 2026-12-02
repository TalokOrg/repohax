#pragma once

#include <new>

#include "../assert.h"
#include "../math.h"

template <typename T>
struct Vector
{
    static_assert(alignof(T) <= 16, "Vector uses malloc: over-aligned types are not supported");

    Vector() = default;
    Vector(const Vector<T>& src)                                { operator=(src); }
    Vector(Vector<T>&& src)                                     { operator=(std::move(src)); }
    ~Vector()                                                   { ClearFree(); }

    Vector<T>&          operator=(const Vector<T>& src);
    Vector<T>&          operator=(Vector<T>&& src)              { if (&src == this) return *this; ClearFree(); m_Data = src.m_Data; m_Size = src.m_Size; m_Capacity = src.m_Capacity; src.m_Data = nullptr; src.m_Capacity = src.m_Size = 0; return *this; }

    void                Clear()                                 { DestroyRange(0, m_Size); m_Size = 0; }
    void                ClearFree()                             { if (m_Data) { DestroyRange(0, m_Size); m_Size = m_Capacity = 0; free(m_Data); m_Data = nullptr; } }

    T*                  Data()                                  { return m_Data; }
    const T*            Data() const                            { return m_Data; }
    bool                Empty() const                           { return m_Size == 0; }
    usize               Size() const                            { return m_Size; }
    usize               Capacity() const                        { return m_Capacity; }

    T&                  operator[](usize i)                    { HAX_ASSERT(i >= 0 && i < m_Size); return m_Data[i]; }
    const T&            operator[](usize i) const              { HAX_ASSERT(i >= 0 && i < m_Size); return m_Data[i]; }

    T*                  begin()                                 { return m_Data; }
    const T*            begin() const                           { return m_Data; }
    T*                  end()                                   { return m_Data + m_Size; }
    const T*            end() const                             { return m_Data + m_Size; }

    T&                  First()                                 { HAX_ASSERT(m_Size > 0); return m_Data[0]; }
    const T&            First() const                           { HAX_ASSERT(m_Size > 0); return m_Data[0]; }
    T&                  Last()                                  { HAX_ASSERT(m_Size > 0); return m_Data[m_Size - 1]; }
    const T&            Last() const                            { HAX_ASSERT(m_Size > 0); return m_Data[m_Size - 1]; }

    void                EnsureCapacity(usize desired);
    void                Resize(usize newSize);
    void                Resize(usize newSize, const T& v);
    void                Reserve(usize newCapacity);

    T*                  Insert(const T* it, const T& v);
    T*                  Insert(usize off, const T& v);
    T*                  Erase(const T* it);
    T*                  Erase(usize off);
    T*                  Erase(const T* it, const T* itLast);    

    void                PushBack(const T& v);
    void                PushBack(T&& v);
    void                PopBack()                               { HAX_ASSERT(m_Size > 0); m_Size--; }
    void                PushFront(const T& v)                   { if (m_Size == 0) PushBack(v); else Insert(m_Data, v); }

    bool                Contains(const T& v) const              { const T* data = m_Data; const T* dataEnd = m_Data + m_Size; while (data < dataEnd) if (*data++ == v) return true; return false; }
    T*                  Find(const T& v)                        { T* data = m_Data; const T* dataEnd = m_Data + m_Size; while (data < dataEnd) if (*data == v) break; else ++data; return data; }
    const T*            Find(const T& v) const                  { const T* data = m_Data; const T* dataEnd = m_Data + m_Size; while (data < dataEnd) if (*data == v) break; else ++data; return data; }
    usize              FindIndex(const T& v) const             { const T* end = m_Data + m_Size; const T* it = Find(v); if (it == end) return (usize)-1; return (usize)(it - m_Data); }
    bool                FindErase(const T& v)                   { const T* it = Find(v); if (it < m_Data + m_Size) { Erase(it); return true; } return false; }

private:
    static constexpr bool kTrivial = std::is_trivially_copyable_v<T>;

    void                Reallocate(usize newCapacity);
    void                DestroyRange(usize first, usize last) { if constexpr (!kTrivial) { for (usize i = first; i < last; ++i) m_Data[i].~T(); } }

    usize              m_Size = 0;
    usize              m_Capacity = 0;
    T*                  m_Data = nullptr;
};

template <typename T>
Vector<T>& Vector<T>::operator=(const Vector<T>& src)
{
    if (&src == this)
        return *this;

    ClearFree();
    Reserve(src.m_Size);

    if constexpr (kTrivial)
    {
        if (src.m_Size)
            memcpy(m_Data, src.m_Data, src.m_Size * sizeof(T));
    }
    else
    {
        for (usize i = 0; i < src.m_Size; ++i)
            ::new (static_cast<void*>(m_Data + i)) T(src.m_Data[i]);
    }

    m_Size = src.m_Size;
    return *this;
}

template <typename T>
void Vector<T>::Reallocate(usize newCapacity)
{
    HAX_ASSERT(newCapacity >= m_Size);

    T* newData = (T*)malloc(newCapacity * sizeof(T));
    HAX_ASSERT(newData);

    if (m_Data)
    {
        if constexpr (kTrivial)
        {
            memcpy(newData, m_Data, m_Size * sizeof(T));
        }
        else
        {
            for (usize i = 0; i < m_Size; ++i)
            {
                ::new (static_cast<void*>(newData + i)) T(std::move(m_Data[i]));
                m_Data[i].~T();
            }
        }
        free(m_Data);
    }

    m_Data = newData;
    m_Capacity = newCapacity;
}

template <typename T>
void Vector<T>::EnsureCapacity(usize desired)
{
    if (desired <= m_Capacity)
        return;

    usize newCapacity = m_Capacity ? (m_Capacity + m_Capacity / 2) : 8;
    newCapacity = Max(newCapacity, desired);

    Reallocate(newCapacity);
}

template <typename T>
void Vector<T>::Reserve(usize newCapacity)
{
    if (newCapacity <= m_Capacity)
        return;

    Reallocate(newCapacity);
}

template <typename T>
void Vector<T>::Resize(usize newSize)
{
    EnsureCapacity(newSize);

    // Trivial types are left uninitialized on growth (same as before).
    if constexpr (!kTrivial)
    {
        if (newSize < m_Size)
        {
            DestroyRange(newSize, m_Size);
        }
        else
        {
            for (usize i = m_Size; i < newSize; ++i)
                ::new (static_cast<void*>(m_Data + i)) T();
        }
    }

    m_Size = newSize;
}

template <typename T>
void Vector<T>::Resize(usize newSize, const T& v)
{
    if constexpr (kTrivial)
    {
        EnsureCapacity(newSize);
        if (newSize > m_Size)
            for (usize i = m_Size; i < newSize; ++i)
                memcpy(&m_Data[i], &v, sizeof(v));
    }
    else
    {
        T copy(v); // v may live inside this vector and be invalidated by reallocation
        EnsureCapacity(newSize);

        if (newSize < m_Size)
        {
            DestroyRange(newSize, m_Size);
        }
        else
        {
            for (usize i = m_Size; i < newSize; ++i)
                ::new (static_cast<void*>(m_Data + i)) T(copy);
        }
    }

    m_Size = newSize;
}

template <typename T>
void Vector<T>::PushBack(const T& v)
{
    if constexpr (kTrivial)
    {
        EnsureCapacity(m_Size + 1);
        m_Data[m_Size++] = v;
    }
    else
    {
        if (m_Size == m_Capacity)
        {
            T copy(v); // v may live inside this vector and be invalidated by reallocation
            EnsureCapacity(m_Size + 1);
            ::new (static_cast<void*>(m_Data + m_Size)) T(std::move(copy));
        }
        else
        {
            ::new (static_cast<void*>(m_Data + m_Size)) T(v);
        }
        m_Size++;
    }
}

template <typename T>
void Vector<T>::PushBack(T&& v)
{
    if constexpr (kTrivial)
    {
        EnsureCapacity(m_Size + 1);
        m_Data[m_Size++] = v;
    }
    else
    {
        EnsureCapacity(m_Size + 1);
        ::new (static_cast<void*>(m_Data + m_Size)) T(std::move(v));
        m_Size++;
    }
}

template <typename T>
T* Vector<T>::Insert(const T* it, const T& v)
{
    const usize off = it - m_Data;
    HAX_ASSERT(off >= 0 && off <= m_Size);
    return Insert(off, v);
}

template <typename T>
T* Vector<T>::Insert(usize off, const T& v)
{
    HAX_ASSERT(off <= m_Size);

    if constexpr (kTrivial)
    {
        EnsureCapacity(m_Size + 1);
        if (off < m_Size)
            memmove(m_Data + off + 1, m_Data + off, (m_Size - off) * sizeof(T));

        memcpy(&m_Data[off], &v, sizeof(v));
    }
    else
    {
        T copy(v); // v may live inside this vector and be invalidated by reallocation/shift
        EnsureCapacity(m_Size + 1);

        for (usize i = m_Size; i > off; --i)
        {
            ::new (static_cast<void*>(m_Data + i)) T(std::move(m_Data[i - 1]));
            m_Data[i - 1].~T();
        }
        ::new (static_cast<void*>(m_Data + off)) T(std::move(copy));
    }

    m_Size++;
    return m_Data + off;
}

template <typename T>
T* Vector<T>::Erase(const T* it)
{
    const usize off = it - m_Data;
    return Erase(off);
}

template <typename T>
T* Vector<T>::Erase(usize off)
{
    HAX_ASSERT(off < m_Size);

    if constexpr (kTrivial)
    {
        if (off < m_Size - 1)
            memmove(m_Data + off, m_Data + off + 1, (m_Size - off - 1) * sizeof(T));
    }
    else
    {
        m_Data[off].~T();
        for (usize i = off; i + 1 < m_Size; ++i)
        {
            ::new (static_cast<void*>(m_Data + i)) T(std::move(m_Data[i + 1]));
            m_Data[i + 1].~T();
        }
    }

    m_Size--;

    return m_Data + off;
}

template <typename T>
T* Vector<T>::Erase(const T* it, const T* itLast)
{
    const usize off = it - m_Data;
    HAX_ASSERT(off >= 0 && off < m_Size && itLast >= it && itLast <= m_Data + m_Size);

    const usize count = itLast - it;

    if constexpr (kTrivial)
    {
        memmove(m_Data + off, m_Data + off + count, (m_Size - off - count) * sizeof(T));
    }
    else
    {
        DestroyRange(off, off + count);
        for (usize i = off; i + count < m_Size; ++i)
        {
            ::new (static_cast<void*>(m_Data + i)) T(std::move(m_Data[i + count]));
            m_Data[i + count].~T();
        }
    }

    m_Size -= count;
    return m_Data + off;
}