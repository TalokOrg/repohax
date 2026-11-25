#pragma once

#include <type_traits>
#include <stdio.h>
#include <stdarg.h>

#include "vector.h"
#include "../types.h"
#include "../assert.h"
#include "../math.h"
#include "../hash.h"

template <typename T> concept CharT = std::is_same_v<T, c8> || std::is_same_v<T, c16>;
template <CharT T> constexpr usize StrLen(const T* s) noexcept { if (!s) return 0; usize len = 0; while (s[len] != 0) len++; return len; }

struct String
{
    constexpr String() = default;
    String(const c16* str)                                  { operator=(str); }
    String(const c8* ascii)                                   { operator=(ascii); }
    String(const String& str) : m_Data(str.m_Data)              {}
    String(String&& str) : m_Data(std::move(str.m_Data))        {}
    String(std::nullptr_t) = delete;
    ~String()                                                   { ClearFree(); }

    String&             operator=(const c16* str);
    String&             operator=(const c8* ascii);
    String&             operator=(const String& str)            { return operator=(str.CStr()); }

    const c16*      CStr()   const                          { return Empty() ? L"" : m_Data.Data(); }
    bool                Empty() const                           { return m_Data.Size() <= 1; }
    usize              Length() const                          { usize sz = m_Data.Size(); return sz > 0 ? sz - 1 : 0; }
    usize              Size() const                            { return Length(); }

    c16&            First()                                 { return m_Data.First(); }
    c16&            Last()                                  { return m_Data.Last(); }

    void                Clear()                                 { m_Data.Clear(); }
    void                ClearFree()                             { m_Data.ClearFree(); }
    void                Reserve(usize n)                       { m_Data.Reserve(n); }
    c16*            Data()                                  { return m_Data.Data(); }
    void                Erase(usize i)                         { m_Data.Erase(i); }

    void                Append(const c16* str);

    bool                Equals(const c16* str) const;

    bool                operator==(const c16* str) const    { return Equals(str); }
    bool                operator==(const String& other) const   { return Equals(other.CStr()); }

    c16&            operator[](usize i)                    { return m_Data[i]; }
    const c16&      operator[](usize i) const              { return m_Data[i]; }

    Vector<c16>     m_Data;
};

inline String& String::operator=(const c16* str)
{
    if (str == CStr())
        return *this;

    ClearFree();

    if (str && str[0] != '\0')
    {
        usize len = 0;
        while (str[len]) len++;
        m_Data.Resize(len + 1);
        memcpy(m_Data.Data(), str, (len + 1) * sizeof(c16));
    }

    return *this;
}

inline String& String::operator=(const c8* ascii)
{
    ClearFree();

    if (ascii && ascii[0] != '\0')
    {
        i32 len = 0;
        while (ascii[len]) len++;
        m_Data.Resize(len + 1ULL);
        while (len >= 0)
        {
            m_Data[len] = (c16)ascii[len];
            len--;
        }
    }

    return *this;
}

inline void String::Append(const c16* str) 
{
    if (str && str[0] != '\0')
    {
        usize addLen = 0;
        while (str[addLen]) addLen++;

        usize oldLen = Length();
        m_Data.Resize(oldLen + addLen + 1);
        memcpy(m_Data.Data() + oldLen, str, (addLen + 1) * sizeof(c16));
    }
}

inline bool String::Equals(const c16* str) const 
{
    if (!str || str[0] == '\0') 
        return Empty();

    const c16* p1 = CStr();
    while (*p1 && (*p1 == *str))
    {
        p1++; str++;
    }

    return *p1 == *str;
}

template <CharT T>
struct StringViewImpl
{
    constexpr                   StringViewImpl() = default;
    constexpr                   StringViewImpl(const StringViewImpl& other) = default;
    constexpr                   StringViewImpl(const T* str, usize len) : m_Str(str), m_Len(len) {}
    constexpr                   StringViewImpl(const T* s) : m_Str(s), m_Len(StrLen(s)) {}
                                StringViewImpl(std::nullptr_t) = delete;
                                StringViewImpl(std::nullptr_t, usize len) = delete;

    constexpr StringViewImpl&   operator=(const StringViewImpl& other) = default;

    constexpr const T*          begin()  const                                  { return m_Str; }
    constexpr const T*          end()    const                                  { return m_Str + m_Len; }

    constexpr usize            Length() const                                  { return m_Len; }
    constexpr usize            Size() const                                    { return m_Len; }
    constexpr bool              Empty() const                                   { return m_Len == 0; }

    constexpr const T&          operator[](usize i) const                      { HAX_ASSERT(i < m_Len); return m_Str[i]; }

    constexpr const T&          First() const                                   { HAX_ASSERT(m_Len > 0); return m_Str[0]; }
    constexpr const T&          Last() const                                    { HAX_ASSERT(m_Len > 0); return m_Str[m_Len - 1]; }

    constexpr const T*          Data() const                                    { return m_Str; }

    constexpr StringViewImpl    Substr(usize pos, usize n = (usize)-1) const { HAX_ASSERT(pos <= m_Len); return StringViewImpl(m_Str + pos, Min(n, m_Len - pos)); }
    constexpr bool              Equals(const StringViewImpl& other) const       { return Compare(other) == 0; }
    constexpr bool              EndsWith(const StringViewImpl& suf) const       { if (m_Len < suf.m_Len) return false; for (usize i = 0; i < suf.m_Len; ++i) if (m_Str[m_Len - suf.m_Len + i] != suf.m_Str[i]) return false; return true; }
    constexpr bool              StartsWith(const StringViewImpl& suf) const     { if (m_Len < suf.m_Len) return false; for (usize i = 0; i < suf.m_Len; ++i) if (m_Str[i] != suf.m_Str[i]) return false; return true; }
    constexpr i32               Compare(const StringViewImpl& other) const 
    {
        usize minLen = (m_Len < other.m_Len) ? m_Len : other.m_Len;

        for (usize i = 0; i < minLen; ++i)
            if (m_Str[i] != other.m_Str[i])
                return (i32)m_Str[i] - (i32)other.m_Str[i];

        if (m_Len < other.m_Len) return -1;
        if (m_Len > other.m_Len) return 1;
        return 0;
    }

    constexpr void              RemovePrefix(usize n) { n = Min(n, m_Len); m_Str += n; m_Len -= n; }
    constexpr void              RemoveSuffix(usize n) { n = Min(n, m_Len); m_Len -= n; }

    constexpr bool              operator<(const StringViewImpl& other) const { return Compare(other) < 0; }
    constexpr bool              operator==(const StringViewImpl& other) const   { return Equals(other); }

private:
    const T*                    m_Str = nullptr;
    usize                      m_Len = 0;
};
inline usize Hash(const String& s) { return Hash(StringViewImpl(s.CStr(), s.Length())); }

using WStringView  = StringViewImpl<c16>;
using StringView = StringViewImpl<c8>;

template <CharT T>
inline constexpr usize Hash(StringViewImpl<T> sv) 
{
    usize hash = kFnvOffset;
    for (usize i = 0; i < sv.Length(); ++i) 
    {
        hash ^= static_cast<usize>(sv[i]);
        hash *= kFnvPrime;
    }
    return hash;
}

template <CharT T>
inline constexpr usize Hash(const T* str)
{
    return Hash(StringViewImpl(str));
}

template <CharT T>
inline consteval usize ConstHash(const T* str)
{
    return Hash(StringViewImpl(str));
}

template <CharT T, usize N>
inline constexpr usize Hash(const T (&str)[N])
{
    return Hash(StringViewImpl(str, N - 1)); 
}

template <typename T>
inline usize Hash(T* v) requires (!CharT<T>)
{
    return (usize)((uintptr_t)v >> 3);
}

template <typename T>
constexpr usize GetTypeId() 
{ 
    return Hash(__FUNCSIG__);
}

template<CharT T, usize MaxLength = 128>
struct BasicStringBuilder
{
    static_assert(MaxLength <= 1024);

    BasicStringBuilder() = default;

    T&                  operator[](usize idx)                  { HAX_ASSERT(idx < m_Length); return m_Data[idx]; }
    const T&            operator[](usize idx) const            { HAX_ASSERT(idx < m_Length); return m_Data[idx]; }

    void                Clear()                                 { m_Data[0] = 0; m_Length = 0; }
    bool                Empty() const                           { return m_Length == 0; }
    usize              Length() const                          { return m_Length; }
    usize              Size() const                            { return m_Length; }
    usize              SizeInBytes() const                     { return m_Length * sizeof(T); }

    void                AppendF(const T* fmt, ...);
    void                Append(StringViewImpl<T> sv);

    StringViewImpl<T>   View()                                  { return StringViewImpl<T>(m_Data, m_Length); }
    const T*            CStr() const                            { return m_Data; }
    T*                  CStr()                                  { return m_Data; }

private:
    i32                 VPrintf(c8* buf, usize bufSize, const c8* fmt, va_list args)       { return vsnprintf(buf, bufSize, fmt, args); }
    i32                 VPrintf(c16* buf, usize bufSize, const c16* fmt, va_list args) { return vswprintf(buf, bufSize, fmt, args); }

    T                   m_Data[MaxLength + 1]{};
    usize              m_Length = 0;
};

template <usize MaxLen = 128> using StringBuilder = BasicStringBuilder<c8, MaxLen>;
template <usize MaxLen = 128> using WStringBuilder = BasicStringBuilder<c16, MaxLen>;

template<CharT T, usize MaxLength>
void BasicStringBuilder<T, MaxLength>::AppendF(const T* fmt, ...)
{
    if (m_Length < MaxLength)
    {
        va_list args;
        va_start(args, fmt);

        i32 written = this->VPrintf(m_Data + m_Length, MaxLength - m_Length + 1, fmt, args);
        HAX_ASSERT(written >= 0);

        va_end(args);

        if (written > 0)
            m_Length = Min(m_Length + (usize)written, MaxLength);
    }
}

template<CharT T, usize MaxLength>
void BasicStringBuilder<T, MaxLength>::Append(StringViewImpl<T> sv)
{
    usize spaceLeft = MaxLength - m_Length;
    if (spaceLeft > 0 && sv.Size() > 0)
    {
        usize written = Min(sv.Size(), spaceLeft);
        memcpy(m_Data + m_Length, sv.Data(), written * sizeof(T));
        m_Length += written;
        m_Data[m_Length] = 0;
    }
}