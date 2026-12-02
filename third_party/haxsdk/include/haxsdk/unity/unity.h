#pragma once

#include "../include.h"
#include "../templates/hashmap.h"

inline constexpr usize HAX_UNITY_BOX_POOL_SIZE = 4;
inline constexpr bool HAX_UNITY_IS_MONO = true;
inline constexpr bool HAX_UNITY_IS_BURST = true;

namespace Unity
{
    void Init();
    void Shutdown();
    bool IsUnityGame();
    usize AttachThread();
    void DetachThread(usize hThread);

    namespace Internal
    {
        usize GetUvmHandle();
        HashMap<const c8*, void*>& GetAssembliesCache();
        bool ICallsReturnHandle();
    }

    // Old
    // void    Initialize();
    // bool    IsUnityProcess();
    // usize   GetUvmHandle();
    // usize   AttachThread();
    // void    DetachThread(usize hThread);
    // void    RegisterICall(const char* name, void* func);
}

//#ifndef HAX_UNITY_SRC

// #include "modules/unity_mscorlib.h"
// #include "modules/unity_core.h"
// #include "modules/unity_ai.h"
// #include "modules/unity_photon.h"
// #include "modules/unity_physics.h"
// #include "modules/unity_physics2d.h"

// #define META(a, ns, c)\
// private: inline static System::Type s_Type = System::RequestType(a, ns, c);\
// public: __forceinline static System::Type typeof() { return s_Type; }

// #define STATIC_FIELD(n, t)                            \
// private: static inline System::IntPtr s_ ## n = System::RequestStaticField(s_Type, #n);\
// public: __forceinline static t& n() { return *(t*)s_ ## n ## .Value; }

// #define FIELD(n, t)                                   \
// private: static inline System::Int32 s_ ## n = System::RequestFieldOffset(s_Type, #n);     \
// public: __forceinline t& n() const { THROW_IF_NULL(); return *(t*)((char*)m_Ptr + s_ ## n ## .Value); }

// #define STRUCT_FIELD(n, t)\
// private: static inline System::Int32 s_ ## n = System::RequestFieldOffset(s_Type, #n);     \
// public: __forceinline t& n() const { return *(t*)((char*)this + (s_ ## n ## .Value - 0x10)); }

// #define FIELD_EX(f, n, t)                                   \
// private: static inline System::Int32 s_ ## f = System::RequestFieldOffset(s_Type, n); \
// public: __forceinline t& f() const { THROW_IF_NULL(); return *(t*)((char*)m_Ptr + s_ ## f ## .Value); }

// #define STATIC_PROPERTY(n, t)                            \
// private: static inline System::IntPtr s_ ## n = System::RequestStaticField(s_Type, "<" ## #n ## ">k__BackingField");        \
// public: __forceinline static t& n() { return *(t*)s_ ## n ## .Value; }

// #define PROPERTY(n, t) \
// private: static inline System::Int32 s_ ## n = System::RequestFieldOffset(s_Type, "<" ## #n ## ">k__BackingField"); \
// public: __forceinline t& n() const { THROW_IF_NULL(); return *(t*)((char*)m_Ptr + s_ ## n ## .Value); }

// #define ENUM_VALUE(n)                                 \
// private: static inline System::UInt32 s_ ## n = System::RequestEnum(s_Type, #n); \
// public: __forceinline static uint32_t n() { return s_ ## n ## .Value; }

// #define METHOD(n)\
// static inline System::MethodInfo s_ ## n = System::RequestMethod(s_Type, #n, nullptr)

// #define METHOD_EX(n, sig)\
// static inline System::MethodInfo s_ ## n = System::RequestMethod(s_Type, #n, sig)

// #define METHOD_WRAPPER(n)\
// static inline System::MethodInfoWrapper s_ ## n = System::RequestMethodWrapper(s_Type, #n, nullptr, System::MethodInfoWrapperFlags::Thunk | System::MethodInfoWrapperFlags::Address)

// #define METHOD_WRAPPER_EX(n, sig)\
// static inline System::MethodInfoWrapper s_ ## n = System::RequestMethodWrapper(s_Type, #n, sig, System::MethodInfoWrapperFlags::Thunk | System::MethodInfoWrapperFlags::Address)

// #define ICALL_WRAPPER(n)\
// static inline System::MethodInfoWrapper s_ ## n = System::RequestMethodWrapper(s_Type, #n, nullptr, System::MethodInfoWrapperFlags::ICall)

// #define ICALL_WRAPPER_EX(n, sig)\
// static inline System::MethodInfoWrapper s_ ## n = System::RequestMethodWrapper(s_Type, #n, sig, System::MethodInfoWrapperFlags::ICall)

// #define COMMA ,

// #endif