
#pragma once

#include <cstdint>

enum class HookStatus
{
    UNKNOWN = -1,
    OK = 0,
    kERROR_ALREADY_INITIALIZED,
    ERROR_NOT_INITIALIZED,
    ERROR_ALREADY_CREATED,
    ERROR_NOT_CREATED,
    ERROR_ENABLED,
    ERROR_DISABLED,
    ERROR_NOT_EXECUTABLE,
    ERROR_UNSUPPORTED_FUNCTION,
    ERROR_MEMORY_ALLOC,
    ERROR_MEMORY_PROTECT,
    ERROR_MODULE_NOT_FOUND,
    ERROR_FUNCTION_NOT_FOUND
};

#define ALL_HOOKS nullptr

namespace Hook
{
    HookStatus Init();
    HookStatus Shutdown();

    HookStatus Create(void* pTarget, void* pDetour, void** ppOriginal);

    HookStatus Remove(void* pOriginal);
    HookStatus Enable(void* pOriginal);
    HookStatus Disable(void* pOriginal);
    HookStatus QueueEnable(void* pOriginal);
    HookStatus QueueDisable(void* pOriginal);
    HookStatus ApplyQueued();

    //const char* StatusToString(HookStatus status);
}