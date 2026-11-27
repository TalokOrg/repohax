#define NOMINMAX

#include "hook.h"

#include <windows.h>
#include <tlhelp32.h>

#include <algorithm>
#include <cstring>
#include <new>

#include "detours.h"
#include "../types.h"
#include "../templates/vector.h"

namespace
{
    constexpr u32 kMaxPatchSize = 64;
    constexpr u32 kMaxInstructions = 32;
    constexpr u32 kExpansionReserve = 32;
    constexpr uint64_t kMaxDistance = 0x7FFFFFFFull;
    constexpr u32 kMaxJumpDepthLimit = 16;
    constexpr u32 kDefaultMaxJumpDepth = 8;
    constexpr u32 kMaxJumpPrefixLength = 8;

#pragma pack(push, 1)
    struct RelJump
    {
        u8 opcode;
        int32_t operand;
    };

    struct AbsJump
    {
        u8 opcode0;
        u8 opcode1;
        u32 offset;
    };

    struct EpilogueRel
    {
        RelJump jmpToOriginal;
        AbsJump jmpToDetour;
        uint64_t detourAddress;
    };

    struct EpilogueAbs
    {
        AbsJump jmpToOriginal;
        uint64_t originalAddress;
    };
#pragma pack(pop)

    struct HookEntry;

    struct TargetRecord
    {
        void* target;
        Vector<u8> originalBytes;
        HookEntry* activeEntry;
        // Number of leading bytes that the currently applied patch overwrites (0 while the record
        // is unpatched). originalBytes is a kMaxPatchSize sized read window used by the prologue
        // analysis and can overlap the patched window of a neighbouring hook, so on apply only this
        // prefix is restored instead of the whole snapshot.
        u32 patchedSize;
    };

    struct HookEntry
    {
        void* target;
        void* requestedTarget;
        void* detour;
        void* relay;
        TargetRecord* record;
        u8* allocation;
        size_t allocationSize;
        u32 patchSize;
        bool farHook;
        bool enabled;
        bool queueEnabled;
        u32 instructionCount;
        u32 oldOffsets[kMaxInstructions];
        u32 newOffsets[kMaxInstructions];
    };

    struct PendingChange
    {
        HookEntry* entry;
        bool enable;
        bool relocate;
    };

    struct FrozenThreads
    {
        Vector<DWORD> ids;
    };

    struct HookContext
    {
        volatile LONG spinLock;
        bool initialized;
        Vector<HookEntry*> entries;
        Vector<TargetRecord*> records;
    };

    HookContext g_context = {};

    void LockContext()
    {
        SIZE_T spinCount = 0;
        while (InterlockedCompareExchange(&g_context.spinLock, TRUE, FALSE) != FALSE)
        {
            if (spinCount < 32)
            {
                Sleep(0);
            }
            else
            {
                Sleep(1);
            }
            ++spinCount;
        }
    }

    void UnlockContext()
    {
        InterlockedExchange(&g_context.spinLock, FALSE);
    }

    struct ContextGuard
    {
        ContextGuard()
        {
            LockContext();
        }

        ~ContextGuard()
        {
            UnlockContext();
        }

        ContextGuard(const ContextGuard&) = delete;
        ContextGuard& operator=(const ContextGuard&) = delete;
    };

    bool IsExecutableAddress(void* address)
    {
        MEMORY_BASIC_INFORMATION info;
        if (VirtualQuery(address, &info, sizeof(info)) == 0)
        {
            return false;
        }
        if (info.State != MEM_COMMIT)
        {
            return false;
        }
        if ((info.Protect & PAGE_NOACCESS) != 0 || (info.Protect & PAGE_GUARD) != 0)
        {
            return false;
        }
        return (info.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) != 0;
    }

    bool IsReadableAddress(const void* address, size_t size)
    {
        MEMORY_BASIC_INFORMATION info;
        if (VirtualQuery(address, &info, sizeof(info)) == 0)
        {
            return false;
        }
        if (info.State != MEM_COMMIT)
        {
            return false;
        }
        if ((info.Protect & PAGE_NOACCESS) != 0 || (info.Protect & PAGE_GUARD) != 0)
        {
            return false;
        }
        if ((info.Protect & (PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY |
                             PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) == 0)
        {
            return false;
        }

        const uintptr_t start = reinterpret_cast<uintptr_t>(address);
        const uintptr_t base = reinterpret_cast<uintptr_t>(info.BaseAddress);
        return start >= base && (start - base) + size <= info.RegionSize;
    }

    // Kind of a leading jump whose destination can be resolved without running the code.
    enum class JumpKind
    {
        None,       // no leading unconditional jump, or it cannot be resolved statically
        Rel8,       // EB rel8
        Rel32,      // E9 rel32
        RipMemory,  // FF 25 disp32 (jmp qword ptr [rip + disp32])
    };

    struct JumpTarget
    {
        JumpKind kind;
        void* destination;
        u32 length;
    };

    // Decodes the leading instruction and returns the destination of an unconditional jump.
    // Conditional jumps, calls, jmp reg, jmp [absolute] and prefixed forms return JumpKind::None,
    // so only real thunks are followed.
    JumpTarget DecodeLeadingJump(u8* code)
    {
        JumpTarget result = { JumpKind::None, nullptr, 0 };

        u8* cursor = code;
        for (u32 i = 0; i < kMaxJumpPrefixLength; ++i)
        {
            const u8 prefix = cursor[0];
            if (prefix == 0x66 || prefix == 0x67)
            {
                // Operand/address size overrides change the encoding of the jumps below.
                return result;
            }
            if (prefix == 0xF0 || prefix == 0xF2 || prefix == 0xF3 ||
                prefix == 0x26 || prefix == 0x2E || prefix == 0x36 || prefix == 0x3E ||
                prefix == 0x64 || prefix == 0x65 ||
                (prefix & 0xF0) == 0x40)
            {
                ++cursor;
                continue;
            }
            break;
        }

        if (cursor[0] == 0xE9)
        {
            int32_t displacement = 0;
            std::memcpy(&displacement, cursor + 1, sizeof(displacement));
            result.kind = JumpKind::Rel32;
            result.destination = cursor + 5 + displacement;
            result.length = static_cast<u32>(cursor - code) + 5;
            return result;
        }

        if (cursor[0] == 0xEB)
        {
            int8_t displacement = 0;
            std::memcpy(&displacement, cursor + 1, sizeof(displacement));
            result.kind = JumpKind::Rel8;
            result.destination = cursor + 2 + displacement;
            result.length = static_cast<u32>(cursor - code) + 2;
            return result;
        }

        if (cursor[0] == 0xFF && cursor[1] == 0x25)
        {
            int32_t displacement = 0;
            std::memcpy(&displacement, cursor + 2, sizeof(displacement));

            u8* slot = cursor + 6 + displacement;
            if (!IsReadableAddress(slot, sizeof(void*)))
            {
                // The pointer is not readable, do not risk reading it.
                return result;
            }

            void* destination = nullptr;
            std::memcpy(&destination, slot, sizeof(destination));
            result.kind = JumpKind::RipMemory;
            result.destination = destination;
            result.length = static_cast<u32>(cursor - code) + 6;
            return result;
        }

        return result;
    }

    bool InRange(u8* address, const Vector<u8*>& desired, uint64_t maxDistance)
    {
        for (u8* target : desired)
        {
            const uint64_t delta = (address > target) ? static_cast<uint64_t>(address - target)
                                                      : static_cast<uint64_t>(target - address);
            if (delta > maxDistance)
            {
                return false;
            }
        }
        return true;
    }

    void* FindPreviousFreeRegion(void* address, void* minimum, u32 granularity)
    {
        uintptr_t tryAddress = reinterpret_cast<uintptr_t>(address);
        tryAddress -= tryAddress % granularity;
        tryAddress -= granularity;

        while (tryAddress >= reinterpret_cast<uintptr_t>(minimum))
        {
            MEMORY_BASIC_INFORMATION info;
            if (VirtualQuery(reinterpret_cast<void*>(tryAddress), &info, sizeof(info)) == 0)
            {
                break;
            }
            if (info.State == MEM_FREE)
            {
                return reinterpret_cast<void*>(tryAddress);
            }
            if (reinterpret_cast<uintptr_t>(info.AllocationBase) < granularity)
            {
                break;
            }
            tryAddress = reinterpret_cast<uintptr_t>(info.AllocationBase) - granularity;
        }
        return nullptr;
    }

    void* FindNextFreeRegion(void* address, void* maximum, u32 granularity)
    {
        uintptr_t tryAddress = reinterpret_cast<uintptr_t>(address);
        tryAddress -= tryAddress % granularity;
        tryAddress += granularity;

        while (tryAddress <= reinterpret_cast<uintptr_t>(maximum))
        {
            MEMORY_BASIC_INFORMATION info;
            if (VirtualQuery(reinterpret_cast<void*>(tryAddress), &info, sizeof(info)) == 0)
            {
                break;
            }
            if (info.State == MEM_FREE)
            {
                return reinterpret_cast<void*>(tryAddress);
            }
            tryAddress = reinterpret_cast<uintptr_t>(info.BaseAddress) + info.RegionSize;
            tryAddress += granularity - 1;
            tryAddress -= tryAddress % granularity;
        }
        return nullptr;
    }

    u8* AllocateNear(const Vector<u8*>& desired, size_t size, uint64_t maxDistance)
    {
        if (desired.Empty())
        {
            return static_cast<u8*>(VirtualAlloc(nullptr, size, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
        }

        SYSTEM_INFO systemInfo;
        GetSystemInfo(&systemInfo);

        u8* minimum = static_cast<u8*>(systemInfo.lpMinimumApplicationAddress);
        u8* maximum = static_cast<u8*>(systemInfo.lpMaximumApplicationAddress);
        u8* desiredAddress = desired[0];

        if (static_cast<uint64_t>(desiredAddress - minimum) > maxDistance)
        {
            minimum = desiredAddress - maxDistance;
        }
        if (static_cast<uint64_t>(maximum - desiredAddress) > maxDistance)
        {
            maximum = desiredAddress + maxDistance;
        }
        if (maximum - minimum > size)
        {
            maximum -= size - 1;
        }

        u8* candidate = desiredAddress;
        while (reinterpret_cast<uintptr_t>(candidate) >= reinterpret_cast<uintptr_t>(minimum))
        {
            candidate = static_cast<u8*>(FindPreviousFreeRegion(candidate, minimum, systemInfo.dwAllocationGranularity));
            if (candidate == nullptr)
            {
                break;
            }
            if (InRange(candidate, desired, maxDistance))
            {
                void* region = VirtualAlloc(candidate, size, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
                if (region != nullptr)
                {
                    return static_cast<u8*>(region);
                }
            }
            candidate -= 1;
        }

        candidate = desiredAddress;
        while (reinterpret_cast<uintptr_t>(candidate) <= reinterpret_cast<uintptr_t>(maximum))
        {
            candidate = static_cast<u8*>(FindNextFreeRegion(candidate, maximum, systemInfo.dwAllocationGranularity));
            if (candidate == nullptr)
            {
                break;
            }
            if (InRange(candidate, desired, maxDistance))
            {
                void* region = VirtualAlloc(candidate, size, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
                if (region != nullptr)
                {
                    return static_cast<u8*>(region);
                }
            }
            candidate += systemInfo.dwAllocationGranularity;
        }

        return nullptr;
    }

    bool AnalyzePrologue(u8* target, size_t codeSize, u32 minimumSize, Vector<u8*>& desired, u32& covered, u32& count)
    {
        desired.Clear();
        desired.PushBack(target);

        Vector<u8*> branchTargets;
        covered = 0;
        count = 0;

        while (covered < minimumSize)
        {
            if (count >= kMaxInstructions || covered >= codeSize)
            {
                return false;
            }

            PVOID branchTarget = nullptr;
            LONG extra = 0;
            u8* next = static_cast<u8*>(DetourCopyInstruction(nullptr, nullptr, target + covered, &branchTarget, &extra));
            if (next == nullptr)
            {
                return false;
            }

            const u32 sourceLength = static_cast<u32>(next - (target + covered));
            if (sourceLength == 0 || covered + sourceLength > codeSize)
            {
                return false;
            }

            if (branchTarget != nullptr && branchTarget != DETOUR_INSTRUCTION_TARGET_DYNAMIC)
            {
                branchTargets.PushBack(static_cast<u8*>(branchTarget));
            }

            covered += sourceLength;
            ++count;
        }

        for (u8* branchTarget : branchTargets)
        {
            if (branchTarget >= target && branchTarget < target + covered)
            {
                return false;
            }
            desired.PushBack(branchTarget);
        }

        return true;
    }

    bool EmitPrologue(u8* target, u8* trampoline, u32 covered, PVOID* ppPool, HookEntry* entry, u32& destinationSize)
    {
        u8* source = target;
        u8* sourceEnd = target + covered;
        u8* cursor = trampoline;

        entry->instructionCount = 0;

        while (source < sourceEnd)
        {
            if (entry->instructionCount >= kMaxInstructions)
            {
                return false;
            }

            PVOID branchTarget = nullptr;
            LONG extra = 0;
            u8* next = static_cast<u8*>(DetourCopyInstruction(cursor, ppPool, source, &branchTarget, &extra));
            if (next == nullptr || next <= source)
            {
                return false;
            }

            entry->oldOffsets[entry->instructionCount] = static_cast<u32>(source - target);
            entry->newOffsets[entry->instructionCount] = static_cast<u32>(cursor - trampoline);
            ++entry->instructionCount;

            cursor += (next - source);
            if (extra > 0)
            {
                cursor += extra;
            }
            source = next;
        }

        destinationSize = static_cast<u32>(cursor - trampoline);
        return true;
    }

    HookStatus SetupRelHook(HookEntry* entry)
    {
        u8* target = static_cast<u8*>(entry->target);
        TargetRecord* record = entry->record;

        Vector<u8*> desired;
        u32 covered = 0;
        u32 count = 0;
        if (!AnalyzePrologue(target, record->originalBytes.Size(), static_cast<u32>(sizeof(RelJump)), desired, covered, count))
        {
            return HookStatus::ERROR_UNSUPPORTED_FUNCTION;
        }

        const u32 allocationSize = covered + kExpansionReserve * count + static_cast<u32>(sizeof(EpilogueRel)) + kExpansionReserve;
        u8* trampoline = AllocateNear(desired, allocationSize, kMaxDistance);
        if (trampoline == nullptr)
        {
            return HookStatus::ERROR_MEMORY_ALLOC;
        }

        std::memset(trampoline, 0xCC, allocationSize);

        PVOID pool = trampoline + allocationSize;
        u32 instructionSize = 0;
        if (!EmitPrologue(target, trampoline, covered, &pool, entry, instructionSize))
        {
            VirtualFree(trampoline, 0, MEM_RELEASE);
            return HookStatus::ERROR_UNSUPPORTED_FUNCTION;
        }

        EpilogueRel* epilogue = reinterpret_cast<EpilogueRel*>(trampoline + instructionSize);
        epilogue->jmpToOriginal.opcode = 0xE9;
        epilogue->jmpToOriginal.operand = static_cast<int32_t>(
            static_cast<int64_t>(reinterpret_cast<uintptr_t>(target + covered)) -
            static_cast<int64_t>(reinterpret_cast<uintptr_t>(&epilogue->jmpToOriginal) + sizeof(RelJump)));
        epilogue->jmpToDetour.opcode0 = 0xFF;
        epilogue->jmpToDetour.opcode1 = 0x25;
        epilogue->jmpToDetour.offset = 0;
        epilogue->detourAddress = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(entry->detour));

        entry->allocation = trampoline;
        entry->allocationSize = allocationSize;
        entry->relay = &epilogue->jmpToDetour;
        entry->patchSize = covered;
        entry->farHook = false;
        return HookStatus::OK;
    }

    // Verifies that an instruction can be copied verbatim to an arbitrary address.
    // Detours rewrites the bytes of any instruction with a position dependent operand
    // (relative branch or RIP-relative reference), so a copy that differs from the source
    // must not be used by the absolute (non-relocated) hook path.
    bool IsPositionIndependent(const u8* code, u32 length)
    {
        u8 scratch[64];
        std::memset(scratch, 0, sizeof(scratch));

        PVOID branchTarget = nullptr;
        LONG extra = 0;
        u8* next = static_cast<u8*>(DetourCopyInstruction(scratch, nullptr, const_cast<u8*>(code), &branchTarget, &extra));
        if (next == nullptr || next <= code)
        {
            return false;
        }

        const u32 copiedLength = static_cast<u32>(next - code);
        if (copiedLength != length || copiedLength > sizeof(scratch))
        {
            return false;
        }

        return std::memcmp(scratch, code, length) == 0;
    }

    HookStatus SetupAbsHook(HookEntry* entry)
    {
        u8* target = static_cast<u8*>(entry->target);
        TargetRecord* record = entry->record;

        const u8* code = record->originalBytes.Data();
        const size_t codeSize = record->originalBytes.Size();
        const u32 minimumSize = static_cast<u32>(sizeof(AbsJump) + sizeof(uint64_t));

        u32 covered = 0;
        u32 count = 0;
        u32 offsets[kMaxInstructions];

        while (covered < minimumSize)
        {
            if (count >= kMaxInstructions || covered >= codeSize)
            {
                return HookStatus::ERROR_UNSUPPORTED_FUNCTION;
            }

            PVOID branchTarget = nullptr;
            LONG extra = 0;
            u8* next = static_cast<u8*>(DetourCopyInstruction(nullptr, nullptr, const_cast<u8*>(code) + covered, &branchTarget, &extra));
            if (next == nullptr)
            {
                return HookStatus::ERROR_UNSUPPORTED_FUNCTION;
            }

            const u32 sourceLength = static_cast<u32>(next - (code + covered));
            if (sourceLength == 0 || covered + sourceLength > codeSize)
            {
                return HookStatus::ERROR_UNSUPPORTED_FUNCTION;
            }
            if (branchTarget != nullptr && branchTarget != DETOUR_INSTRUCTION_TARGET_DYNAMIC)
            {
                return HookStatus::ERROR_UNSUPPORTED_FUNCTION;
            }
            if (!IsPositionIndependent(code + covered, sourceLength))
            {
                // The instruction has a position dependent operand, so it cannot be copied
                // verbatim by the non-relocated fallback.
                return HookStatus::ERROR_UNSUPPORTED_FUNCTION;
            }

            offsets[count] = covered;
            ++count;
            covered += sourceLength;
        }

        const size_t trampolineSize = static_cast<size_t>(covered) + sizeof(EpilogueAbs);
        u8* trampoline = static_cast<u8*>(VirtualAlloc(nullptr, trampolineSize, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
        if (trampoline == nullptr)
        {
            return HookStatus::ERROR_MEMORY_ALLOC;
        }

        std::memcpy(trampoline, code, covered);

        EpilogueAbs* epilogue = reinterpret_cast<EpilogueAbs*>(trampoline + covered);
        epilogue->jmpToOriginal.opcode0 = 0xFF;
        epilogue->jmpToOriginal.opcode1 = 0x25;
        epilogue->jmpToOriginal.offset = 0;
        epilogue->originalAddress = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(target + covered));

        entry->allocation = trampoline;
        entry->allocationSize = trampolineSize;
        entry->relay = entry->detour;
        entry->patchSize = covered;
        entry->farHook = true;
        entry->instructionCount = count;
        for (u32 i = 0; i < count; ++i)
        {
            entry->oldOffsets[i] = offsets[i];
            entry->newOffsets[i] = offsets[i];
        }
        return HookStatus::OK;
    }

    HookStatus ApplyRecord(TargetRecord* record)
    {
        u8* target = static_cast<u8*>(record->target);

        HookEntry* active = record->activeEntry;
        const u32 newPatchSize = active != nullptr ? active->patchSize : 0;

        // Restore/write/protect only the bytes that were or are actually patched. Touching the whole
        // originalBytes window (up to kMaxPatchSize) would overwrite the jump installed by another
        // hook whose target lives within that window.
        u32 touchedSize = record->patchedSize > newPatchSize ? record->patchedSize : newPatchSize;
        if (touchedSize > record->originalBytes.Size())
        {
            touchedSize = static_cast<u32>(record->originalBytes.Size());
        }
        if (touchedSize == 0)
        {
            return HookStatus::OK;
        }

        const SIZE_T regionSize = static_cast<SIZE_T>(touchedSize);

        DWORD oldProtect = 0;
        if (!VirtualProtect(target, regionSize, PAGE_EXECUTE_READWRITE, &oldProtect))
        {
            return HookStatus::ERROR_MEMORY_PROTECT;
        }

        std::memcpy(target, record->originalBytes.Data(), regionSize);

        if (active != nullptr)
        {
            if (active->farHook)
            {
                AbsJump jump;
                jump.opcode0 = 0xFF;
                jump.opcode1 = 0x25;
                jump.offset = 0;
                std::memcpy(target, &jump, sizeof(jump));
                std::memcpy(target + sizeof(jump), &active->detour, sizeof(void*));
            }
            else
            {
                RelJump jump;
                jump.opcode = 0xE9;
                jump.operand = static_cast<int32_t>(
                    static_cast<int64_t>(reinterpret_cast<uintptr_t>(active->relay)) -
                    static_cast<int64_t>(reinterpret_cast<uintptr_t>(target) + sizeof(RelJump)));
                std::memcpy(target, &jump, sizeof(jump));
            }
        }

        record->patchedSize = newPatchSize;

        DWORD temporaryProtect = 0;
        VirtualProtect(target, regionSize, oldProtect, &temporaryProtect);
        FlushInstructionCache(GetCurrentProcess(), target, regionSize);
        return HookStatus::OK;
    }

    void ProcessThreadIPs(HANDLE thread, const Vector<PendingChange>& changes)
    {
        CONTEXT context;
        context.ContextFlags = CONTEXT_CONTROL;
        if (!GetThreadContext(thread, &context))
        {
            return;
        }

        bool changed = false;
        for (const PendingChange& change : changes)
        {
            if (!change.relocate)
            {
                continue;
            }

            HookEntry* entry = change.entry;
            const uint64_t ip = static_cast<uint64_t>(context.Rip);

            if (change.enable)
            {
                for (u32 i = 0; i < entry->instructionCount; ++i)
                {
                    const uint64_t address = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(static_cast<u8*>(entry->target) + entry->oldOffsets[i]));
                    if (ip == address)
                    {
                        context.Rip = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(entry->allocation + entry->newOffsets[i]));
                        changed = true;
                        break;
                    }
                }
            }
            else
            {
                for (u32 i = 0; i < entry->instructionCount; ++i)
                {
                    const uint64_t address = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(entry->allocation + entry->newOffsets[i]));
                    if (ip == address)
                    {
                        context.Rip = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(static_cast<u8*>(entry->target) + entry->oldOffsets[i]));
                        changed = true;
                        break;
                    }
                }
            }
        }

        if (changed)
        {
            SetThreadContext(thread, &context);
        }
    }

    void FreezeThreads(FrozenThreads& frozen, const Vector<PendingChange>& changes)
    {
        const DWORD access = THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION | THREAD_SET_CONTEXT;
        HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
        if (snapshot == INVALID_HANDLE_VALUE)
        {
            return;
        }

        const DWORD processId = GetCurrentProcessId();
        const DWORD currentThread = GetCurrentThreadId();

        THREADENTRY32 threadEntry;
        threadEntry.dwSize = static_cast<DWORD>(sizeof(threadEntry));
        if (Thread32First(snapshot, &threadEntry))
        {
            do
            {
                if (threadEntry.th32OwnerProcessID == processId && threadEntry.th32ThreadID != currentThread)
                {
                    HANDLE thread = OpenThread(access, FALSE, threadEntry.th32ThreadID);
                    if (thread != nullptr)
                    {
                        if (SuspendThread(thread) != static_cast<DWORD>(-1))
                        {
                            ProcessThreadIPs(thread, changes);
                            frozen.ids.PushBack(threadEntry.th32ThreadID);
                        }
                        CloseHandle(thread);
                    }
                }
                threadEntry.dwSize = static_cast<DWORD>(sizeof(threadEntry));
            } while (Thread32Next(snapshot, &threadEntry));
        }

        CloseHandle(snapshot);
    }

    void UnfreezeThreads(FrozenThreads& frozen)
    {
        for (DWORD id : frozen.ids)
        {
            HANDLE thread = OpenThread(THREAD_SUSPEND_RESUME, FALSE, id);
            if (thread != nullptr)
            {
                ResumeThread(thread);
                CloseHandle(thread);
            }
        }
        frozen.ids.Clear();
    }

    HookEntry* FindEntry(void* allocation)
    {
        for (HookEntry* entry : g_context.entries)
        {
            if (static_cast<void*>(entry->allocation) == allocation)
            {
                return entry;
            }
        }
        return nullptr;
    }

    TargetRecord* FindRecord(void* target)
    {
        for (TargetRecord* record : g_context.records)
        {
            if (record->target == target)
            {
                return record;
            }
        }
        return nullptr;
    }

    TargetRecord* GetRecord(void* target)
    {
        TargetRecord* existing = FindRecord(target);
        if (existing != nullptr)
        {
            return existing;
        }

        MEMORY_BASIC_INFORMATION info;
        if (VirtualQuery(target, &info, sizeof(info)) == 0)
        {
            return nullptr;
        }

        const uintptr_t start = reinterpret_cast<uintptr_t>(target);
        const uintptr_t end = reinterpret_cast<uintptr_t>(info.BaseAddress) + info.RegionSize;
        size_t available = kMaxPatchSize;
        if (end > start && end - start < available)
        {
            available = static_cast<size_t>(end - start);
        }
        if (available == 0)
        {
            return nullptr;
        }

        TargetRecord* record = new (std::nothrow) TargetRecord();
        if (record == nullptr)
        {
            return nullptr;
        }
        record->target = target;
        record->activeEntry = nullptr;
        record->patchedSize = 0;
        record->originalBytes.Resize(available);
        std::memcpy(record->originalBytes.Data(), target, available);
        g_context.records.PushBack(record);
        return record;
    }

    void ReleaseRecord(TargetRecord* record)
    {
        for (HookEntry* entry : g_context.entries)
        {
            if (entry->record == record)
            {
                return;
            }
        }

        for (auto it = g_context.records.begin(); it != g_context.records.end(); ++it)
        {
            if (*it == record)
            {
                g_context.records.Erase(it);
                break;
            }
        }
        delete record;
    }

    bool IsInsideAllocation(void* address)
    {
        const uintptr_t value = reinterpret_cast<uintptr_t>(address);
        for (HookEntry* entry : g_context.entries)
        {
            if (entry->allocation == nullptr || entry->allocationSize == 0)
            {
                continue;
            }

            const uintptr_t begin = reinterpret_cast<uintptr_t>(entry->allocation);
            const uintptr_t end = begin + entry->allocationSize;
            if (value >= begin && value < end)
            {
                return true;
            }
        }
        return false;
    }

    bool IsInsidePatchedWindow(void* address)
    {
        const uintptr_t value = reinterpret_cast<uintptr_t>(address);
        for (TargetRecord* record : g_context.records)
        {
            const uintptr_t begin = reinterpret_cast<uintptr_t>(record->target);
            const uintptr_t end = begin + record->originalBytes.Size();
            if (value > begin && value < end)
            {
                return true;
            }
        }
        return false;
    }

    struct JumpResolution
    {
        void* destination;
        u32 hops;
        JumpKind kind;
    };

    // Follows leading unconditional jumps (function thunks) and returns the address the hook
    // should be installed at. Stops at anything that cannot be resolved safely and never walks
    // through patches or trampolines installed by this library.
    JumpResolution ResolveLeadingJumps(void* target, bool followMemoryJumps, u32 maxDepth)
    {
        JumpResolution resolution = { target, 0, JumpKind::None };

        void* addresses[kMaxJumpDepthLimit];
        u32 addressCount = 0;

        u8* current = static_cast<u8*>(target);
        for (u32 depth = 0; depth < maxDepth && depth < kMaxJumpDepthLimit; ++depth)
        {
            if (!IsExecutableAddress(current))
            {
                break;
            }

            const JumpTarget jump = DecodeLeadingJump(current);
            if (jump.kind == JumpKind::None)
            {
                break;
            }
            if (jump.kind == JumpKind::RipMemory && !followMemoryJumps)
            {
                break;
            }

            u8* next = static_cast<u8*>(jump.destination);
            if (next == nullptr || next == current)
            {
                break;
            }
            if (next >= current && next < current + jump.length)
            {
                break;
            }
            if (!IsExecutableAddress(next))
            {
                break;
            }
            if (IsInsideAllocation(next) || IsInsidePatchedWindow(next))
            {
                break;
            }

            bool alreadyVisited = false;
            for (u32 i = 0; i < addressCount; ++i)
            {
                if (addresses[i] == next)
                {
                    alreadyVisited = true;
                    break;
                }
            }
            if (alreadyVisited)
            {
                break;
            }

            // The destination is already managed by this library, hook it directly instead of
            // walking through a patch this library installed itself.
            if (FindRecord(next) != nullptr)
            {
                current = next;
                ++resolution.hops;
                if (resolution.kind == JumpKind::None)
                {
                    resolution.kind = jump.kind;
                }
                break;
            }

            addresses[addressCount++] = current;
            current = next;
            ++resolution.hops;
            if (resolution.kind == JumpKind::None)
            {
                resolution.kind = jump.kind;
            }
        }

        resolution.destination = current;
        return resolution;
    }

    bool ShouldRelocateOnDisable(HookEntry* entry)
    {
        TargetRecord* record = entry->record;
        if (record->activeEntry != entry)
        {
            return false;
        }
        for (HookEntry* other : g_context.entries)
        {
            if (other != entry && other->record == record && other->enabled)
            {
                return false;
            }
        }
        return true;
    }

    HookStatus ApplyChanges(const Vector<PendingChange>& changes)
    {
        if (changes.Empty())
        {
            return HookStatus::OK;
        }

        Vector<TargetRecord*> touched;
        for (const PendingChange& change : changes)
        {
            HookEntry* entry = change.entry;
            TargetRecord* record = entry->record;

            if (std::find(touched.begin(), touched.end(), record) == touched.end())
            {
                touched.PushBack(record);
            }

            entry->enabled = change.enable;
            entry->queueEnabled = change.enable;

            if (change.enable)
            {
                record->activeEntry = entry;
            }
            else if (record->activeEntry == entry)
            {
                record->activeEntry = nullptr;
                for (HookEntry* other : g_context.entries)
                {
                    if (other != entry && other->record == record && other->enabled)
                    {
                        record->activeEntry = other;
                    }
                }
            }
        }

        FrozenThreads frozen;
        FreezeThreads(frozen, changes);

        HookStatus hookStatus = HookStatus::OK;
        for (TargetRecord* record : touched)
        {
            HookStatus result = ApplyRecord(record);
            if (result != HookStatus::OK)
            {
                hookStatus = result;
            }
        }

        UnfreezeThreads(frozen);
        return hookStatus;
    }

    PendingChange MakeChange(HookEntry* entry, bool enable)
    {
        PendingChange change;
        change.entry = entry;
        change.enable = enable;
        change.relocate = enable ? true : ShouldRelocateOnDisable(entry);
        return change;
    }
}

namespace Hook
{
    HookStatus Init()
    {
        ContextGuard guard;
        if (g_context.initialized)
        {
            return HookStatus::kERROR_ALREADY_INITIALIZED;
        }
        g_context.initialized = true;
        return HookStatus::OK;
    }

    HookStatus Shutdown()
    {
        ContextGuard guard;
        if (!g_context.initialized)
        {
            return HookStatus::ERROR_NOT_INITIALIZED;
        }

        Vector<PendingChange> changes;
        for (HookEntry* entry : g_context.entries)
        {
            if (entry->enabled)
            {
                changes.PushBack(MakeChange(entry, false));
            }
        }
        ApplyChanges(changes);

        for (HookEntry* entry : g_context.entries)
        {
            if (entry->allocation != nullptr)
            {
                VirtualFree(entry->allocation, 0, MEM_RELEASE);
            }
            delete entry;
        }
        g_context.entries.Clear();

        for (TargetRecord* record : g_context.records)
        {
            delete record;
        }
        g_context.records.Clear();

        g_context.initialized = false;
        return HookStatus::OK;
    }

    HookStatus CreateEx(void* pTarget, void* pDetour, const HookCreateOptions& options, void** ppOriginal, HookCreateResult* pResult)
    {
        if (ppOriginal != nullptr)
        {
            *ppOriginal = nullptr;
        }
        if (pResult != nullptr)
        {
            pResult->resolvedTarget = pTarget;
            pResult->jumpHops = 0;
        }

        ContextGuard guard;

        if (!g_context.initialized)
        {
            return HookStatus::ERROR_NOT_INITIALIZED;
        }
        if (!IsExecutableAddress(pTarget) || !IsExecutableAddress(pDetour))
        {
            return HookStatus::ERROR_NOT_EXECUTABLE;
        }

        void* resolvedTarget = pTarget;
        u32 jumpHops = 0;

        // A function that starts with an unconditional jump is usually a thunk. Patch the code the
        // jump leads to, otherwise only the callers that go through the thunk would be intercepted.
        // Addresses that this library already patches are never followed, so chained hooks keep working.
        if (options.followJumps && FindRecord(pTarget) == nullptr && !IsInsideAllocation(pTarget))
        {
            const u32 maxDepth = options.maxJumpDepth == 0 ? kDefaultMaxJumpDepth : options.maxJumpDepth;
            const JumpResolution resolution = ResolveLeadingJumps(pTarget, options.followMemoryJumps, maxDepth);
            if (resolution.destination != nullptr && IsExecutableAddress(resolution.destination))
            {
                resolvedTarget = resolution.destination;
                jumpHops = resolution.hops;
            }
        }

        if (pResult != nullptr)
        {
            pResult->resolvedTarget = resolvedTarget;
            pResult->jumpHops = jumpHops;
        }

        TargetRecord* record = GetRecord(resolvedTarget);
        if (record == nullptr)
        {
            return HookStatus::ERROR_MEMORY_ALLOC;
        }

        HookEntry* entry = new (std::nothrow) HookEntry();
        if (entry == nullptr)
        {
            ReleaseRecord(record);
            return HookStatus::ERROR_MEMORY_ALLOC;
        }
        entry->target = resolvedTarget;
        entry->requestedTarget = pTarget;
        entry->detour = pDetour;
        entry->relay = nullptr;
        entry->record = record;
        entry->allocation = nullptr;
        entry->allocationSize = 0;
        entry->patchSize = 0;
        entry->farHook = false;
        entry->enabled = false;
        entry->queueEnabled = false;
        entry->instructionCount = 0;

        HookStatus hookStatus = SetupRelHook(entry);
        if (hookStatus != HookStatus::OK)
        {
            const HookStatus absoluteStatus = SetupAbsHook(entry);
            if (absoluteStatus != HookStatus::OK)
            {
                // Keep the more specific reason: a trampoline that cannot be placed close enough
                // is a different problem than an instruction that cannot be relocated at all.
                delete entry;
                ReleaseRecord(record);
                return hookStatus == HookStatus::ERROR_MEMORY_ALLOC ? hookStatus : absoluteStatus;
            }
        }

        if (entry->patchSize > record->originalBytes.Size())
        {
            VirtualFree(entry->allocation, 0, MEM_RELEASE);
            delete entry;
            ReleaseRecord(record);
            return HookStatus::ERROR_UNSUPPORTED_FUNCTION;
        }

        g_context.entries.PushBack(entry);

        if (ppOriginal != nullptr)
        {
            *ppOriginal = entry->allocation;
        }

        return HookStatus::OK;
    }

    HookStatus Create(void* pTarget, void* pDetour, void** ppOriginal)
    {
        HookCreateOptions options;
        return CreateEx(pTarget, pDetour, options, ppOriginal, nullptr);
    }

    HookStatus ResolveTarget(void* pTarget, void** ppResolvedTarget)
    {
        if (ppResolvedTarget != nullptr)
        {
            *ppResolvedTarget = pTarget;
        }

        if (!IsExecutableAddress(pTarget))
        {
            return HookStatus::ERROR_NOT_EXECUTABLE;
        }

        ContextGuard guard;

        // Addresses that this library patches are returned as is, hooking them must not walk
        // through our own jump.
        if (FindRecord(pTarget) != nullptr || IsInsideAllocation(pTarget))
        {
            return HookStatus::OK;
        }

        const JumpResolution resolution = ResolveLeadingJumps(pTarget, true, kDefaultMaxJumpDepth);
        if (ppResolvedTarget != nullptr)
        {
            *ppResolvedTarget = resolution.destination;
        }
        return HookStatus::OK;
    }

    HookStatus Remove(void* pOriginal)
    {
        ContextGuard guard;
        if (!g_context.initialized)
        {
            return HookStatus::ERROR_NOT_INITIALIZED;
        }

        HookEntry* entry = FindEntry(pOriginal);
        if (entry == nullptr)
        {
            return HookStatus::ERROR_NOT_CREATED;
        }

        if (entry->enabled)
        {
            Vector<PendingChange> changes;
            changes.PushBack(MakeChange(entry, false));
            ApplyChanges(changes);
        }

        TargetRecord* record = entry->record;
        for (auto it = g_context.entries.begin(); it != g_context.entries.end(); ++it)
        {
            if (*it == entry)
            {
                g_context.entries.Erase(it);
                break;
            }
        }

        if (entry->allocation != nullptr)
        {
            VirtualFree(entry->allocation, 0, MEM_RELEASE);
        }
        delete entry;

        ReleaseRecord(record);
        return HookStatus::OK;
    }

    HookStatus Enable(void* pOriginal)
    {
        ContextGuard guard;
        if (!g_context.initialized)
        {
            return HookStatus::ERROR_NOT_INITIALIZED;
        }

        if (pOriginal == ALL_HOOKS)
        {
            Vector<PendingChange> changes;
            for (HookEntry* entry : g_context.entries)
            {
                if (!entry->enabled)
                {
                    changes.PushBack(MakeChange(entry, true));
                }
            }
            return ApplyChanges(changes);
        }

        HookEntry* entry = FindEntry(pOriginal);
        if (entry == nullptr)
        {
            return HookStatus::ERROR_NOT_CREATED;
        }
        if (entry->enabled)
        {
            return HookStatus::ERROR_ENABLED;
        }

        Vector<PendingChange> changes;
        changes.PushBack(MakeChange(entry, true));
        return ApplyChanges(changes);
    }

    HookStatus Disable(void* pOriginal)
    {
        ContextGuard guard;
        if (!g_context.initialized)
        {
            return HookStatus::ERROR_NOT_INITIALIZED;
        }

        if (pOriginal == ALL_HOOKS)
        {
            Vector<PendingChange> changes;
            for (HookEntry* entry : g_context.entries)
            {
                if (entry->enabled)
                {
                    changes.PushBack(MakeChange(entry, false));
                }
            }
            return ApplyChanges(changes);
        }

        HookEntry* entry = FindEntry(pOriginal);
        if (entry == nullptr)
        {
            return HookStatus::ERROR_NOT_CREATED;
        }
        if (!entry->enabled)
        {
            return HookStatus::ERROR_DISABLED;
        }

        Vector<PendingChange> changes;
        changes.PushBack(MakeChange(entry, false));
        return ApplyChanges(changes);
    }

    HookStatus QueueEnable(void* pOriginal)
    {
        ContextGuard guard;
        if (!g_context.initialized)
        {
            return HookStatus::ERROR_NOT_INITIALIZED;
        }

        if (pOriginal == ALL_HOOKS)
        {
            for (HookEntry* entry : g_context.entries)
            {
                entry->queueEnabled = true;
            }
            return HookStatus::OK;
        }

        HookEntry* entry = FindEntry(pOriginal);
        if (entry == nullptr)
        {
            return HookStatus::ERROR_NOT_CREATED;
        }
        entry->queueEnabled = true;
        return HookStatus::OK;
    }

    HookStatus QueueDisable(void* pOriginal)
    {
        ContextGuard guard;
        if (!g_context.initialized)
        {
            return HookStatus::ERROR_NOT_INITIALIZED;
        }

        if (pOriginal == ALL_HOOKS)
        {
            for (HookEntry* entry : g_context.entries)
            {
                entry->queueEnabled = false;
            }
            return HookStatus::OK;
        }

        HookEntry* entry = FindEntry(pOriginal);
        if (entry == nullptr)
        {
            return HookStatus::ERROR_NOT_CREATED;
        }
        entry->queueEnabled = false;
        return HookStatus::OK;
    }

    HookStatus ApplyQueued()
    {
        ContextGuard guard;
        if (!g_context.initialized)
        {
            return HookStatus::ERROR_NOT_INITIALIZED;
        }

        Vector<PendingChange> changes;
        for (HookEntry* entry : g_context.entries)
        {
            if (entry->enabled != entry->queueEnabled)
            {
                changes.PushBack(MakeChange(entry, entry->queueEnabled));
            }
        }
        return ApplyChanges(changes);
    }

    // const char* HookStatusToString(HookStatus HookStatus)
    // {
    //     switch (HookStatus)
    //     {
    //     case UNKNOWN:
    //         return "UNKNOWN";
    //     case OK:
    //         return "OK";
    //     case ERROR_ALREADY_INITIALIZED:
    //         return "ERROR_ALREADY_INITIALIZED";
    //     case HookStatus::ERROR_NOT_INITIALIZED:
    //         return "HookStatus::ERROR_NOT_INITIALIZED";
    //     case ERROR_ALREADY_CREATED:
    //         return "ERROR_ALREADY_CREATED";
    //     case ERROR_NOT_CREATED:
    //         return "ERROR_NOT_CREATED";
    //     case ERROR_ENABLED:
    //         return "ERROR_ENABLED";
    //     case ERROR_DISABLED:
    //         return "ERROR_DISABLED";
    //     case ERROR_NOT_EXECUTABLE:
    //         return "ERROR_NOT_EXECUTABLE";
    //     case HookStatus::ERROR_UNSUPPORTED_FUNCTION:
    //         return "HookStatus::ERROR_UNSUPPORTED_FUNCTION";
    //     case HookStatus::ERROR_MEMORY_ALLOC:
    //         return "HookStatus::ERROR_MEMORY_ALLOC";
    //     case ERROR_MEMORY_PROTECT:
    //         return "ERROR_MEMORY_PROTECT";
    //     case ERROR_MODULE_NOT_FOUND:
    //         return "ERROR_MODULE_NOT_FOUND";
    //     case ERROR_FUNCTION_NOT_FOUND:
    //         return "ERROR_FUNCTION_NOT_FOUND";
    //     }

    //     return "UNKNOWN";
    // }
}

