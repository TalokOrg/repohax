#pragma once

template <typename T>
struct UniquePtr 
{
                UniquePtr() : m_RawPtr(nullptr) {}
    explicit    UniquePtr(T* ptr) : m_RawPtr(ptr) {}
                UniquePtr(const UniquePtr&) = delete;
                UniquePtr(UniquePtr&& other) noexcept { m_RawPtr = other.m_RawPtr; other.m_RawPtr = nullptr; }
                ~UniquePtr() { Reset(); }

    UniquePtr&  operator=(const UniquePtr&) = delete;
    UniquePtr&  operator=(UniquePtr&& other) noexcept 
    {
        if (this != &other) {
            Reset();
            m_RawPtr = other.m_RawPtr;
            other.m_RawPtr = nullptr;
        }
        return *this;
    }

    T* Get() const { return m_RawPtr; }
    
    T* Release() 
    {
        T* temp = m_RawPtr;
        m_RawPtr = nullptr;
        return temp;
    }

    void Reset(T* newPtr = nullptr) 
    {
        if (m_RawPtr)
            delete m_RawPtr; // Вызываем деструктор и чистим память
        m_RawPtr = newPtr;
    }

    T& operator*() const { return *m_RawPtr; }
    T* operator->() const { return m_RawPtr; }
    
    explicit operator bool() const { return m_RawPtr != nullptr; }

private:
    T* m_RawPtr = nullptr;
};

template <typename T, typename... Args>
UniquePtr<T> MakeUnique(Args&&... args) 
{
    return UniquePtr<T>(new T(static_cast<Args&&>(args)...));
}