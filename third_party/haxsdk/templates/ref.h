#pragma once

#include "../assert.h"
#include "../types.h"
#include "../templates/atomic.h"

template <typename T> struct RemoveExtent { using Type = T; };
template <typename T> struct RemoveExtent<T[]> { using Type = T; };
template <typename T, usize N> struct RemoveExtent<T[N]> { using Type = T; };

template <typename T>
struct Ref
{
                    Ref() : m_Ptr(nullptr), m_RefCount(nullptr) {}
                    ~Ref() { Release(); }

    explicit        Ref(T* ptr);
                    Ref(const Ref& other);
                    Ref(Ref&& other) noexcept;

    Ref&      operator=(const Ref& other);
    Ref&      operator=(Ref&& other) noexcept;

    T&              operator*()  const      { HAX_ASSERT(m_Ptr); return *m_Ptr; }
    T*              operator->() const      { HAX_ASSERT(m_Ptr); return m_Ptr; }
    T*              Get()        const      { return m_Ptr; }
    u32             UseCount()   const      { return m_RefCount ? m_RefCount->Load() : 0; }
    void            Reset()                 { Release(); }
                    operator bool() const   { return m_Ptr != nullptr; }

private:
    void            Release();

    T*              m_Ptr = nullptr;
    Atomic<u32>*    m_RefCount = nullptr;
};

template <typename T>
struct Ref<T[]>
{
                    Ref() : m_Ptr(nullptr), m_RefCount(nullptr) {}
                    ~Ref() { Release(); }

    explicit        Ref(T* ptr);
                    Ref(const Ref& other);
                    Ref(Ref&& other) noexcept;

    Ref&            operator=(const Ref& other);
    Ref&            operator=(Ref&& other) noexcept;

    T&              operator[](size_t index) const { return m_Ptr[index]; }
    T*              Get()                    const { return m_Ptr; }
    u32    UseCount()               const { return m_RefCount ? m_RefCount->Load() : 0; }
    void            Reset()                        { Release(); }
                    operator bool()          const { return m_Ptr != nullptr; }

private:
    void            Release();
    
    T*              m_Ptr = nullptr;
    Atomic<u32>*    m_RefCount = nullptr;
};

template <typename T, typename... Args>
Ref<T> MakeShared(Args&&... args)
{ 
    return Ref<T>(new T(static_cast<Args&&>(args)...)); 
}

template <typename T>
Ref<T> MakeSharedArray(size_t size) 
{ 
    return Ref<T>(new typename RemoveExtent<T>::type[size]()); 
}

template <typename T>
void Ref<T>::Release()
{
    if (m_RefCount)
    {
        if (m_RefCount->FetchSub(1, AtomicMemOrder::AcqRel) == 1)
        {
            delete m_Ptr;
            delete m_RefCount;
        }
    }
    m_Ptr = nullptr;
    m_RefCount = nullptr;
}

template <typename T>
Ref<T>::Ref(T* ptr)
{
    if (ptr)
    {
        m_Ptr = ptr;
        m_RefCount = new Atomic<u32>(1);
    }
}

template <typename T>
Ref<T>::Ref(const Ref& other)
{
    m_Ptr = other.m_Ptr;
    m_RefCount = other.m_RefCount;
    if (m_RefCount)
        m_RefCount->FetchAdd(1, AtomicMemOrder::Relaxed);
}

template <typename T>
Ref<T>::Ref(Ref&& other) noexcept
{
    m_Ptr = other.m_Ptr;
    m_RefCount = other.m_RefCount;
    other.m_Ptr = nullptr;
    other.m_RefCount = nullptr;
}

template <typename T>
Ref<T>& Ref<T>::operator=(const Ref& other)
{
    if (other.m_RefCount)
        other.m_RefCount->FetchAdd(1, AtomicMemOrder::Relaxed);

    Release();
    m_Ptr = other.m_Ptr;
    m_RefCount = other.m_RefCount;
    return *this;
}

template <typename T>
Ref<T>& Ref<T>::operator=(Ref&& other) noexcept
{
    if (this != &other)
    {
        Release();
        m_Ptr = other.m_Ptr;
        m_RefCount = other.m_RefCount;
        other.m_Ptr = nullptr;
        other.m_RefCount = nullptr;
    }
    return *this;
}

template <typename T>
void Ref<T[]>::Release()
{
    if (m_RefCount)
    {
        if (m_RefCount->FetchSub(1, AtomicMemOrder::AcqRel) == 1)
        {
            delete[] m_Ptr;
            delete m_RefCount;
        }
    }
    m_Ptr = nullptr;
    m_RefCount = nullptr;
}

template <typename T>
Ref<T[]>::Ref(T* ptr)
{
    if (ptr)
    {
        m_Ptr = ptr;
        m_RefCount = new Atomic<u32>(1);
    }
}

template <typename T>
Ref<T[]>::Ref(const Ref& other)
{
    m_Ptr = other.m_Ptr;
    m_RefCount = other.m_RefCount;
    if (m_RefCount)
        m_RefCount->FetchAdd(1, AtomicMemOrder::Relaxed);
}

template <typename T>
Ref<T[]>::Ref(Ref&& other) noexcept
{
    m_Ptr = other.m_Ptr;
    m_RefCount = other.m_RefCount;
    other.m_Ptr = nullptr;
    other.m_RefCount = nullptr;
}

template <typename T>
Ref<T[]>& Ref<T[]>::operator=(const Ref& other)
{
    if (this != &other)
    {
        Release();
        m_Ptr = other.m_Ptr;
        m_RefCount = other.m_RefCount;
        if (m_RefCount)
            m_RefCount->FetchAdd(1, AtomicMemOrder::Relaxed);
    }
    return *this;
}

template <typename T>
Ref<T[]>& Ref<T[]>::operator=(Ref&& other) noexcept
{
    if (this != &other)
    {
        Release();
        m_Ptr = other.m_Ptr;
        m_RefCount = other.m_RefCount;
        other.m_Ptr = nullptr;
        other.m_RefCount = nullptr;
    }
    return *this;
}