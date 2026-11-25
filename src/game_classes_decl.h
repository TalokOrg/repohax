
#pragma once

#include <haxsdk/unity/include.h>

#define CUSTOM_CODE(...) __VA_ARGS__
#define BEGIN_CLASS_BASE_EX(n, bns, bn) struct n : bns::bn { using bns::bn::bn;
#define BEGIN_CLASS_BASE(n, bn)         struct n : bn { using bn::bn;
#define BEGIN_CLASS(n)                  struct n {
#define END_CLASS()                     }
#define COMMA ,

#define META(a, ns, c) \
    inline static System::Type s_Type{}; \
    __forceinline static System::Type typeof() { return s_Type; }

#define META_NESTED(a, ns, b, n)\
    inline static System::Type s_Type{}; \
    __forceinline static System::Type typeof() { return s_Type; }

#define STATIC_FIELD(n, t) \
    inline static System::IntPtr s_##n{}; \
    __forceinline static t& n() { return *(t*)s_##n.Value; }

#define FIELD(n, t) \
    inline static System::Int32 s_##n{}; \
    __forceinline t& n() const { THROW_IF_NULL(); return *(t*)((char*)m_Ptr + s_##n.Value); }

#define STRUCT_FIELD(n, t) \
    inline static System::Int32 s_##n{}; \
    __forceinline t& n() const { return *(t*)((char*)this + (s_##n.Value - 0x10)); }

#define FIELD_EX(f, n, t) \
    inline static System::Int32 s_##f{}; \
    __forceinline t& f() const { THROW_IF_NULL(); return *(t*)((char*)m_Ptr + s_##f.Value); }

#define STATIC_PROPERTY(n, t) \
    inline static System::IntPtr s_##n{}; \
    __forceinline static t& n() { return *(t*)s_##n.Value; }

#define PROPERTY(n, t) \
    inline static System::Int32 s_##n{}; \
    __forceinline t& n() const { THROW_IF_NULL(); return *(t*)((char*)m_Ptr + s_##n.Value); }

#define ENUM_VALUE(n) \
    inline static System::UInt32 s_##n{}; \
    __forceinline static uint32_t n() { return s_##n.Value; }

#define METHOD(n) \
    inline static System::MethodInfo s_##n{}

#define METHOD_EX(n, sig) \
    inline static System::MethodInfo s_##n{}

#define METHOD_WRAPPER(n) \
    inline static System::MethodInfoWrapper s_##n{}

#define METHOD_WRAPPER_EX(n, sig) \
    inline static System::MethodInfoWrapper s_##n{}

#define ICALL_WRAPPER(n) \
    inline static System::MethodInfoWrapper s_##n{}

#define ICALL_WRAPPER_EX(n, sig) \
    inline static System::MethodInfoWrapper s_##n{}

#include "game_classes.h"

#undef GAME_CLASSES_DECL
#undef GAME_CLASSES_INIT
#undef COMMA
#undef BEGIN_CLASS_BASE_EX
#undef BEGIN_CLASS_BASE
#undef BEGIN_CLASS
#undef END_CLASS
#undef META
#undef META_NESTED
#undef STATIC_FIELD
#undef FIELD
#undef STRUCT_FIELD
#undef FIELD_EX
#undef STATIC_PROPERTY
#undef PROPERTY
#undef ENUM_VALUE
#undef METHOD
#undef METHOD_EX
#undef METHOD_WRAPPER
#undef METHOD_WRAPPER_EX
#undef ICALL_WRAPPER
#undef ICALL_WRAPPER_EX
#undef CUSTOM_CODE