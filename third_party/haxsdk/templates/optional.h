#pragma once

#include "../types.h"

template <TriCo T>
struct Optional
{
    constexpr               Optional() : m_Empty(0), m_HasValue(false) {}
    constexpr               Optional(const T& val) : m_Value(val), m_HasValue(true) {}
    constexpr               Optional(const Optional&) = default;

    constexpr Optional&     operator=(const Optional&) = default;
    constexpr Optional&     operator=(const T& val)             { m_Value = val; m_HasValue = true; return *this; }

    constexpr void          Reset()                             { m_HasValue = false; }

    constexpr bool          HasValue() const                    { return m_HasValue; }
    constexpr T&            Value()                             { HAX_ASSERT(m_HasValue); return m_Value; }
    constexpr const T&      Value() const                       { HAX_ASSERT(m_HasValue); return m_Value; }

    constexpr T             ValueOr(const T& defaultValue) const{ return m_HasValue ? m_Value : defaultValue; }

    constexpr T*            operator->()                        { return &Value(); }
    constexpr T&            operator*()                         { return Value(); }

    constexpr bool          operator==(const T& val) const      { return m_HasValue && m_Value == val; }
    constexpr bool          operator==(const Optional& other) const { if (m_HasValue != other.m_HasValue) return false; return !m_HasValue || m_Value == other.m_Value; }

    constexpr explicit      operator bool() const { return m_HasValue; }

private:
    union 
    {
        char m_Empty;
        T    m_Value;
    };
    bool     m_HasValue;
};