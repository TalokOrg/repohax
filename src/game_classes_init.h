#include "haxsdk/unity/unity.h"
#define CUSTOM_CODE(...)
#define BEGIN_CLASS_BASE_EX(n, bns, bn) { using CurrentClass = n;
#define BEGIN_CLASS_BASE(n, bn)         { using CurrentClass = n;
#define BEGIN_CLASS(n)                  { using CurrentClass = n;
#define END_CLASS()                     }
#define COMMA ,

#define META(a, ns, c) \
    CurrentClass::s_Type = System::Type::GetType(a, ConstHash(ns), ConstHash(c), true);

#define META_NESTED(a, ns, b, n)\
    CurrentClass::s_Type = System::Type::GetType(a, ConstHash(ns), ConstHash(b), true).GetNestedType(ConstHash(n));

#define STATIC_FIELD(n, t) \
    CurrentClass::s_##n = CurrentClass::s_Type.GetField(ConstHash(#n), true).GetStaticAddress();

#define FIELD(n, t) \
    CurrentClass::s_##n = CurrentClass::s_Type.GetField(ConstHash(#n), true).GetFieldOffset();

#define STRUCT_FIELD(n, t) \
    CurrentClass::s_##n = CurrentClass::s_Type.GetField(ConstHash(#n), true).GetFieldOffset();

#define FIELD_EX(f, n, t) \
    CurrentClass::s_##f = CurrentClass::s_Type.GetField(ConstHash(n), true).GetFieldOffset();

#define STATIC_PROPERTY(n, t) \
    CurrentClass::s_##n = CurrentClass::s_Type.GetField(ConstHash("<" #n ">k__BackingField"), true).GetStaticAddress();

#define PROPERTY(n, t) \
    CurrentClass::s_##n = CurrentClass::s_Type.GetField(ConstHash("<" #n ">k__BackingField"), true).GetFieldOffset();

#define ENUM_VALUE(n) \
    { \
        System::FieldInfo field = CurrentClass::s_Type.GetField(ConstHash(#n), true); \
        HAX_ASSERT(field.IsLiteral()); \
        field.GetStaticValue(&CurrentClass::s_##n); \
    }

#define METHOD(n) \
    CurrentClass::s_##n = CurrentClass::s_Type.GetMethod(ConstHash(#n), nullptr, true);

#define METHOD_EX(n, sig) \
    CurrentClass::s_##n = CurrentClass::s_Type.GetMethod(ConstHash(#n), sig, true);

#define METHOD_WRAPPER(n) \
    CurrentClass::s_##n = CurrentClass::s_Type.GetMethod(ConstHash(#n), nullptr, true).Wrap(System::MethodInfoWrapperFlags::Thunk | System::MethodInfoWrapperFlags::Address);

#define METHOD_WRAPPER_EX(n, sig) \
    CurrentClass::s_##n = CurrentClass::s_Type.GetMethod(ConstHash(#n), sig, true).Wrap(System::MethodInfoWrapperFlags::Thunk | System::MethodInfoWrapperFlags::Address);

#define ICALL_WRAPPER(n) \
    CurrentClass::s_##n = CurrentClass::s_Type.GetMethod(ConstHash(#n), nullptr, true).Wrap(System::MethodInfoWrapperFlags::ICall);

#define ICALL_WRAPPER_EX(n, sig) \
    CurrentClass::s_##n = CurrentClass::s_Type.GetMethod(ConstHash(#n), sig, true).Wrap(System::MethodInfoWrapperFlags::ICall);

usize th = Unity::AttachThread();
#include "game_classes.h"
Unity::DetachThread(th);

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