#pragma once

#include "../types.h"

extern "C"
{
    void _ReadWriteBarrier(void);

    char      _InterlockedExchange8(char volatile* _Target, char _Value);
    short     _InterlockedExchange16(short volatile* _Target, short _Value);
    long      _InterlockedExchange(long volatile* _Target, long _Value);
    long long _InterlockedExchange64(long long volatile* _Target, long long _Value);

    char      _InterlockedCompareExchange8(char volatile* _Destination, char _Exchange, char _Comparand);
    short     _InterlockedCompareExchange16(short volatile* _Destination, short _Exchange, short _Comparand);
    long      _InterlockedCompareExchange(long volatile* _Destination, long _Exchange, long _Comparand);
    long long _InterlockedCompareExchange64(long long volatile* _Destination, long long _Exchange, long long _Comparand);

    char      _InterlockedExchangeAdd8(char volatile* _Addend, char _Value);
    short     _InterlockedExchangeAdd16(short volatile* _Addend, short _Value);
    long      _InterlockedExchangeAdd(long volatile* _Addend, long _Value);
    long long _InterlockedExchangeAdd64(long long volatile* _Addend, long long _Value);
}


enum class AtomicMemOrder
{
    Relaxed, // Без барьеров (просто атомарная инструкция, подходит для счетчиков и флагов в одном потоке)
    Acquire, // Запрещает перенос чтения/записи ПОСЛЕ этой операции ДО неё (для чтения флага готовности)
    Release, // Запрещает перенос чтения/записи ДО этой операции ПОСЛЕ неё (для публикации данных)
    AcqRel,
    SeqCst   // Полный барьер памяти (по умолчанию, максимально безопасно)
};

template<typename T>
class Atomic
{
    static_assert(sizeof(T) == 1 || sizeof(T) == 2 || sizeof(T) == 4 || sizeof(T) == 8,
        "Atomic supports only 1, 2, 4, or 8 byte trivial types");
    static_assert(__is_trivially_copyable(T),
        "Atomic type must be trivially copyable");

public:
    constexpr Atomic() noexcept : m_Value{} {}
    constexpr Atomic(T initial) noexcept : m_Value(initial) {}

    Atomic(const Atomic&) = delete;
    Atomic& operator=(const Atomic&) = delete;

    // Чтение значения
    T Load(AtomicMemOrder order = AtomicMemOrder::SeqCst) const noexcept
    {
        T val{};
        if constexpr (sizeof(T) == 1)
            val = BitCast<T>(*reinterpret_cast<const volatile u8*>(&m_Value));
        else if constexpr (sizeof(T) == 2)
            val = BitCast<T>(*reinterpret_cast<const volatile u16*>(&m_Value));
        else if constexpr (sizeof(T) == 4)
            val = BitCast<T>(*reinterpret_cast<const volatile u32*>(&m_Value));
        else
            val = BitCast<T>(*reinterpret_cast<const volatile u64*>(&m_Value));

        if (order != AtomicMemOrder::Relaxed)
            _ReadWriteBarrier();

        return val;
    }

    // Запись значения
    void Store(T val, AtomicMemOrder order = AtomicMemOrder::SeqCst) noexcept
    {
        if (order == AtomicMemOrder::SeqCst)
        {
            Exchange(val);
        }
        else
        {
            if (order == AtomicMemOrder::Release)
                _ReadWriteBarrier();

            if constexpr (sizeof(T) == 1)
                *reinterpret_cast<volatile u8*>(&m_Value) = BitCast<u8>(val);
            else if constexpr (sizeof(T) == 2)
                *reinterpret_cast<volatile u16*>(&m_Value) = BitCast<u16>(val);
            else if constexpr (sizeof(T) == 4)
                *reinterpret_cast<volatile u32*>(&m_Value) = BitCast<u32>(val);
            else
                *reinterpret_cast<volatile u64*>(&m_Value) = BitCast<u64>(val);
        }
    }

    // Атомарная замена значения с возвратом старого (XCHG)
    T Exchange(T val, AtomicMemOrder order = AtomicMemOrder::SeqCst) noexcept
    {
        (void)order; // На x86/x64 инструкция LOCK XCHG всегда дает полный барьер
        if constexpr (sizeof(T) == 1)
            return BitCast<T>(_InterlockedExchange8(AsVolatile<char>(), BitCast<char>(val)));
        else if constexpr (sizeof(T) == 2)
            return BitCast<T>(_InterlockedExchange16(AsVolatile<short>(), BitCast<short>(val)));
        else if constexpr (sizeof(T) == 4)
            return BitCast<T>(_InterlockedExchange(AsVolatile<long>(), BitCast<long>(val)));
        else
            return BitCast<T>(_InterlockedExchange64(AsVolatile<long long>(), BitCast<long long>(val)));
    }

    // Compare-And-Swap (LOCK CMPXCHG): если текущее == expected, ставит desired и возвращает true
    bool CompareExchange(T& expected, T desired, AtomicMemOrder order = AtomicMemOrder::SeqCst) noexcept
    {
        (void)order; // На x86/x64 инструкция LOCK CMPXCHG всегда дает полный барьер
        T prev{};
        if constexpr (sizeof(T) == 1)
            prev = BitCast<T>(_InterlockedCompareExchange8(AsVolatile<char>(), BitCast<char>(desired), BitCast<char>(expected)));
        else if constexpr (sizeof(T) == 2)
            prev = BitCast<T>(_InterlockedCompareExchange16(AsVolatile<short>(), BitCast<short>(desired), BitCast<short>(expected)));
        else if constexpr (sizeof(T) == 4)
            prev = BitCast<T>(_InterlockedCompareExchange(AsVolatile<long>(), BitCast<long>(desired), BitCast<long>(expected)));
        else
            prev = BitCast<T>(_InterlockedCompareExchange64(AsVolatile<long long>(), BitCast<long long>(desired), BitCast<long long>(expected)));

        if (prev == expected)
            return true;

        expected = prev;
        return false;
    }

    // Атомарное сложение (LOCK XADD) — только для целых чисел и указателей
    T FetchAdd(T arg, AtomicMemOrder order = AtomicMemOrder::SeqCst) noexcept
    {
        (void)order; // На x86/x64 инструкция LOCK XADD всегда дает полный барьер
        if constexpr (sizeof(T) == 1)
            return BitCast<T>(_InterlockedExchangeAdd8(AsVolatile<char>(), BitCast<char>(arg)));
        else if constexpr (sizeof(T) == 2)
            return BitCast<T>(_InterlockedExchangeAdd16(AsVolatile<short>(), BitCast<short>(arg)));
        else if constexpr (sizeof(T) == 4)
            return BitCast<T>(_InterlockedExchangeAdd(AsVolatile<long>(), BitCast<long>(arg)));
        else
            return BitCast<T>(_InterlockedExchangeAdd64(AsVolatile<long long>(), BitCast<long long>(arg)));
    }

    T FetchSub(T arg, AtomicMemOrder order = AtomicMemOrder::SeqCst) noexcept
    {
        return FetchAdd(static_cast<T>(0 - arg), order);
    }

    // Удобные операторы для повседневного кода
    operator T() const noexcept { return Load(); }
    T operator=(T val) noexcept { Store(val); return val; }
    T operator++() noexcept { return FetchAdd(1) + 1; }
    T operator++(int) noexcept { return FetchAdd(1); }
    T operator--() noexcept { return FetchSub(1) - 1; }
    T operator--(int) noexcept { return FetchSub(1); }

private:
    template<typename To, typename From>
    static To BitCast(From src) noexcept
    {
        static_assert(sizeof(To) == sizeof(From));
        return __builtin_bit_cast(To, src); // Встроено в MSVC 2019/2022+ (zero overhead)
    }

    template<typename Raw>
    volatile Raw* AsVolatile() noexcept
    {
        return reinterpret_cast<volatile Raw*>(&m_Value);
    }

    alignas(sizeof(T)) T m_Value; // Гарантируем выравнивание в памяти для атомарности x86/x64
};