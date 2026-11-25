#include "unity.h"
#include "haxsdk/unity/unity.h"
#include "vm.h"

#include <Windows.h>
#include <TlHelp32.h>

struct Data
{
    usize UvmHandle;
    HashMap<const c8*, void*> AssembliesCache;
    bool ICallsReturnHandle;
};

static Data* G;

void Unity::Init()
{
    HAX_ASSERT(!G);
    G = new Data();

    HAX_ASSERT(Internal::GetUvmHandle() != 0 && "Not a unity game");

    if constexpr (HAX_UNITY_IS_MONO)
    {
        UvmThread* thread = uvm_thread_attach(uvm_get_root_domain());
        UvmMethod* method = uvm_class_get_method_from_name(uvm_appdomain_get_class(), ConstHash("getRootDomain"), {});
        HAX_ASSERT(method != nullptr);  
        using Func = void*(*)(MonoError*);
        Func icall = (Func)uvm_lookup_internal_call(method);
        HAX_ASSERT(icall != nullptr);   
        MonoError err{};
        UvmAppDomain* variant1 = (UvmAppDomain*)icall(&err);
        UvmAppDomain** variant2 = (UvmAppDomain**)variant1; 
        UvmDomain* domain = uvm_get_root_domain();
        if (variant1->UvmDomain == domain)
            G->ICallsReturnHandle = false;   
        else
        {
            HAX_ASSERT((*variant2)->UvmDomain == domain);
            G->ICallsReturnHandle = true;
        }
        uvm_thread_detach(thread);
    }

    // UvmThread* thread = uvm_thread_attach(uvm_get_root_domain());
    // g_ICallsReturnHandle = GetInternalCallsReturnHandles();
    // System::HandleMetadataRequests();
    // uvm_thread_detach(thread);
}

void Unity::Shutdown()
{
    HAX_ASSERT(G);
    delete G;
}

bool Unity::IsUnityGame()
{
    DWORD processId = ::GetProcessId(::GetCurrentProcess());
    HANDLE hSnapshot = ::CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, processId);

    MODULEENTRY32W me = {};
    me.dwSize = sizeof(MODULEENTRY32W);
    if (::Module32FirstW(hSnapshot, &me))
    {
        do
        {
            if (_wcsicmp(me.szModule, L"UnityPlayer.dll") == 0)
            {
                ::CloseHandle(hSnapshot);
                return true;
            }
        } while (::Module32NextW(hSnapshot, &me));
    }

    ::CloseHandle(hSnapshot);
    return false;
}

usize Unity::AttachThread()
{
    return (usize)uvm_thread_attach(uvm_get_root_domain());
}

void Unity::DetachThread(usize hThread)
{
    uvm_thread_detach((UvmThread*)hThread);
}

usize Unity::Internal::GetUvmHandle()
{
    HAX_ASSERT(G);
    if (G->UvmHandle)
        return G->UvmHandle;

    MODULEENTRY32W me = {.dwSize = sizeof(MODULEENTRY32W)};
    HANDLE hSnapshot = ::CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, GetCurrentProcessId());
    if (::Module32FirstW(hSnapshot, &me))
    {
        do
        {
            if (me.hModule == 0)
                continue;

            if (::GetProcAddress(me.hModule, "il2cpp_init") != nullptr)
            {
                if constexpr (!HAX_UNITY_IS_MONO)
                {
                    G->UvmHandle = (usize)me.hModule;
                    break;
                }
                else
                    HAX_ASSERT(false); //! TODO: add msg
            }
            if (::GetProcAddress(me.hModule, "mono_init") != nullptr)
            {
                if constexpr (HAX_UNITY_IS_MONO)
                {
                    G->UvmHandle = (usize)me.hModule;
                    break;
                }
                else
                    HAX_ASSERT(false); //! TODO: add msg
            }
        } while (::Module32NextW(hSnapshot, &me));
    }
    ::CloseHandle(hSnapshot);

    return G->UvmHandle;
}

bool Unity::Internal::ICallsReturnHandle()
{
    HAX_ASSERT(G);
    return G->ICallsReturnHandle;
}

HashMap<const c8*, void*>& Unity::Internal::GetAssembliesCache()
{
    HAX_ASSERT(G);
    return G->AssembliesCache;
}

// static bool GetInternalCallsReturnHandles()
// {
//     if constexpr (HAX_UNITY_IS_MONO)
//     {
//         UvmMethod* method = uvm_class_get_method_from_name(uvm_appdomain_get_class(), "getRootDomain", {});
//         HAX_ASSERT(method != nullptr);

//         using Func = void*(*)(MonoError*);
//         Func icall = (Func)uvm_lookup_internal_call(method);
//         HAX_ASSERT(icall != nullptr);

//         MonoError err{};
//         UvmAppDomain* variant1 = (UvmAppDomain*)icall(&err);
//         UvmAppDomain** variant2 = (UvmAppDomain**)variant1;

//         UvmDomain* domain = uvm_get_root_domain();
//         if (variant1->UvmDomain == domain)
//             return false;

//         HAX_ASSERT((*variant2)->UvmDomain == domain);
//         return true;
//     }
//     else
//     {
//         return false;
//     }
// }

// namespace System
// {
//     extern void HandleMetadataRequests(); // hax_unity_mscorlib.cpp
// }

// namespace Unity
// {
//     bool g_ICallsReturnHandle;

//     void RegisterICall(const char* name, void* func)
//     {
//         uvm_add_internal_call(name, func);
//     }
// }

// namespace Unity
// {
//     extern bool g_ICallsReturnHandle;
// }

