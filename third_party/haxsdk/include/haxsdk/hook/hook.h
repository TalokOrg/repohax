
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

// Controls how the user supplied address is turned into the address that is actually patched.
struct HookCreateOptions
{
    // Follow a leading unconditional jump (E9 rel32 / EB rel8) and install the hook where the
    // jump leads. A function that starts with a jump is usually a thunk, and hooking the thunk
    // only intercepts the callers that go through it.
    bool followJumps = true;
    // Also follow FF 25 disp32 (jmp qword ptr [rip + disp32]) thunks, e.g. import thunks that
    // live in the target module and jump through a pointer stored right after the jump.
    bool followMemoryJumps = true;
    // Hard limit on the number of jumps followed before giving up (0 means "use the default").
    uint32_t maxJumpDepth = 8;
};

struct HookCreateResult
{
    // Address the hook is actually installed at (after any jump resolution).
    void* resolvedTarget = nullptr;
    // Number of leading jumps that were followed to reach the address above.
    uint32_t jumpHops = 0;
};

namespace Hook
{
    HookStatus Init();
    HookStatus Shutdown();

    // Equivalent to CreateEx() with default HookCreateOptions, so a leading jump is followed.
    HookStatus Create(void* pTarget, void* pDetour, void** ppOriginal);
    HookStatus CreateEx(void* pTarget, void* pDetour, const HookCreateOptions& options, void** ppOriginal, HookCreateResult* pResult);
    // Resolves the address a leading jump chain leads to without creating a hook.
    // pTarget itself is returned when there is nothing to follow.
    HookStatus ResolveTarget(void* pTarget, void** ppResolvedTarget);

    HookStatus Remove(void* pOriginal);
    HookStatus Enable(void* pOriginal);
    HookStatus Disable(void* pOriginal);
    HookStatus QueueEnable(void* pOriginal);
    HookStatus QueueDisable(void* pOriginal);
    HookStatus ApplyQueued();

    //const char* StatusToString(HookStatus status);
}