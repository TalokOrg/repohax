#define NOMINMAX

#include "hook.h"

#include <windows.h>
#include <tlhelp32.h>

#include <algorithm>
#include <cstring>
#include <new>
#include <vector>

#include "detours.h"

namespace
{
    constexpr uint32_t kMaxPatchSize = 64;
    constexpr uint32_t kMaxInstructions = 32;
    constexpr uint32_t kExpansionReserve = 32;
    constexpr uint64_t kMaxDistance = 0x7FFFFFFFull;

#pragma pack(push, 1)
    struct RelJump
    {
        uint8_t opcode;
        int32_t operand;
    };

    struct AbsJump
    {
        uint8_t opcode0;
        uint8_t opcode1;
        uint32_t offset;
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
        std::vector<uint8_t> originalBytes;
        HookEntry* activeEntry;
    };

    struct HookEntry
    {
        void* target;
        void* detour;
        void* relay;
        TargetRecord* record;
        uint8_t* allocation;
        size_t allocationSize;
        uint32_t patchSize;
        bool farHook;
        bool enabled;
        bool queueEnabled;
        uint32_t instructionCount;
        uint32_t oldOffsets[kMaxInstructions];
        uint32_t newOffsets[kMaxInstructions];
    };

    struct PendingChange
    {
        HookEntry* entry;
        bool enable;
        bool relocate;
    };

    struct FrozenThreads
    {
        std::vector<DWORD> ids;
    };

    struct HookContext
    {
        volatile LONG spinLock;
        bool initialized;
        std::vector<HookEntry*> entries;
        std::vector<TargetRecord*> records;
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

    bool InRange(uint8_t* address, const std::vector<uint8_t*>& desired, uint64_t maxDistance)
    {
        for (uint8_t* target : desired)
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

    void* FindPreviousFreeRegion(void* address, void* minimum, uint32_t granularity)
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

    void* FindNextFreeRegion(void* address, void* maximum, uint32_t granularity)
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

    uint8_t* AllocateNear(const std::vector<uint8_t*>& desired, size_t size, uint64_t maxDistance)
    {
        if (desired.empty())
        {
            return static_cast<uint8_t*>(VirtualAlloc(nullptr, size, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
        }

        SYSTEM_INFO systemInfo;
        GetSystemInfo(&systemInfo);

        uint8_t* minimum = static_cast<uint8_t*>(systemInfo.lpMinimumApplicationAddress);
        uint8_t* maximum = static_cast<uint8_t*>(systemInfo.lpMaximumApplicationAddress);
        uint8_t* desiredAddress = desired[0];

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

        uint8_t* candidate = desiredAddress;
        while (reinterpret_cast<uintptr_t>(candidate) >= reinterpret_cast<uintptr_t>(minimum))
        {
            candidate = static_cast<uint8_t*>(FindPreviousFreeRegion(candidate, minimum, systemInfo.dwAllocationGranularity));
            if (candidate == nullptr)
            {
                break;
            }
            if (InRange(candidate, desired, maxDistance))
            {
                void* region = VirtualAlloc(candidate, size, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
                if (region != nullptr)
                {
                    return static_cast<uint8_t*>(region);
                }
            }
            candidate -= 1;
        }

        candidate = desiredAddress;
        while (reinterpret_cast<uintptr_t>(candidate) <= reinterpret_cast<uintptr_t>(maximum))
        {
            candidate = static_cast<uint8_t*>(FindNextFreeRegion(candidate, maximum, systemInfo.dwAllocationGranularity));
            if (candidate == nullptr)
            {
                break;
            }
            if (InRange(candidate, desired, maxDistance))
            {
                void* region = VirtualAlloc(candidate, size, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
                if (region != nullptr)
                {
                    return static_cast<uint8_t*>(region);
                }
            }
            candidate += systemInfo.dwAllocationGranularity;
        }

        return nullptr;
    }

    bool AnalyzePrologue(uint8_t* target, size_t codeSize, uint32_t minimumSize, std::vector<uint8_t*>& desired, uint32_t& covered, uint32_t& count)
    {
        desired.clear();
        desired.push_back(target);

        std::vector<uint8_t*> branchTargets;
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
            uint8_t* next = static_cast<uint8_t*>(DetourCopyInstruction(nullptr, nullptr, target + covered, &branchTarget, &extra));
            if (next == nullptr)
            {
                return false;
            }

            const uint32_t sourceLength = static_cast<uint32_t>(next - (target + covered));
            if (sourceLength == 0 || covered + sourceLength > codeSize)
            {
                return false;
            }

            if (branchTarget != nullptr && branchTarget != DETOUR_INSTRUCTION_TARGET_DYNAMIC)
            {
                branchTargets.push_back(static_cast<uint8_t*>(branchTarget));
            }

            covered += sourceLength;
            ++count;
        }

        for (uint8_t* branchTarget : branchTargets)
        {
            if (branchTarget >= target && branchTarget < target + covered)
            {
                return false;
            }
            desired.push_back(branchTarget);
        }

        return true;
    }

    bool EmitPrologue(uint8_t* target, uint8_t* trampoline, uint32_t covered, PVOID* ppPool, HookEntry* entry, uint32_t& destinationSize)
    {
        uint8_t* source = target;
        uint8_t* sourceEnd = target + covered;
        uint8_t* cursor = trampoline;

        entry->instructionCount = 0;

        while (source < sourceEnd)
        {
            if (entry->instructionCount >= kMaxInstructions)
            {
                return false;
            }

            PVOID branchTarget = nullptr;
            LONG extra = 0;
            uint8_t* next = static_cast<uint8_t*>(DetourCopyInstruction(cursor, ppPool, source, &branchTarget, &extra));
            if (next == nullptr || next <= source)
            {
                return false;
            }

            entry->oldOffsets[entry->instructionCount] = static_cast<uint32_t>(source - target);
            entry->newOffsets[entry->instructionCount] = static_cast<uint32_t>(cursor - trampoline);
            ++entry->instructionCount;

            cursor += (next - source);
            if (extra > 0)
            {
                cursor += extra;
            }
            source = next;
        }

        destinationSize = static_cast<uint32_t>(cursor - trampoline);
        return true;
    }

    HookStatus SetupRelHook(HookEntry* entry)
    {
        uint8_t* target = static_cast<uint8_t*>(entry->target);
        TargetRecord* record = entry->record;

        std::vector<uint8_t*> desired;
        uint32_t covered = 0;
        uint32_t count = 0;
        if (!AnalyzePrologue(target, record->originalBytes.size(), static_cast<uint32_t>(sizeof(RelJump)), desired, covered, count))
        {
            return HookStatus::ERROR_UNSUPPORTED_FUNCTION;
        }

        const uint32_t allocationSize = covered + kExpansionReserve * count + static_cast<uint32_t>(sizeof(EpilogueRel)) + kExpansionReserve;
        uint8_t* trampoline = AllocateNear(desired, allocationSize, kMaxDistance);
        if (trampoline == nullptr)
        {
            return HookStatus::ERROR_MEMORY_ALLOC;
        }

        std::memset(trampoline, 0xCC, allocationSize);

        PVOID pool = trampoline + allocationSize;
        uint32_t instructionSize = 0;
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

    HookStatus SetupAbsHook(HookEntry* entry)
    {
        uint8_t* target = static_cast<uint8_t*>(entry->target);
        TargetRecord* record = entry->record;

        const uint8_t* code = record->originalBytes.data();
        const size_t codeSize = record->originalBytes.size();
        const uint32_t minimumSize = static_cast<uint32_t>(sizeof(AbsJump) + sizeof(uint64_t));

        uint32_t covered = 0;
        uint32_t count = 0;
        uint32_t offsets[kMaxInstructions];

        while (covered < minimumSize)
        {
            if (count >= kMaxInstructions || covered >= codeSize)
            {
                return HookStatus::ERROR_UNSUPPORTED_FUNCTION;
            }

            PVOID branchTarget = nullptr;
            LONG extra = 0;
            uint8_t* next = static_cast<uint8_t*>(DetourCopyInstruction(nullptr, nullptr, const_cast<uint8_t*>(code) + covered, &branchTarget, &extra));
            if (next == nullptr)
            {
                return HookStatus::ERROR_UNSUPPORTED_FUNCTION;
            }

            const uint32_t sourceLength = static_cast<uint32_t>(next - (code + covered));
            if (sourceLength == 0 || covered + sourceLength > codeSize)
            {
                return HookStatus::ERROR_UNSUPPORTED_FUNCTION;
            }
            if (branchTarget != nullptr && branchTarget != DETOUR_INSTRUCTION_TARGET_DYNAMIC)
            {
                return HookStatus::ERROR_UNSUPPORTED_FUNCTION;
            }

            offsets[count] = covered;
            ++count;
            covered += sourceLength;
        }

        const size_t trampolineSize = static_cast<size_t>(covered) + sizeof(EpilogueAbs);
        uint8_t* trampoline = static_cast<uint8_t*>(VirtualAlloc(nullptr, trampolineSize, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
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
        for (uint32_t i = 0; i < count; ++i)
        {
            entry->oldOffsets[i] = offsets[i];
            entry->newOffsets[i] = offsets[i];
        }
        return HookStatus::OK;
    }

    HookStatus ApplyRecord(TargetRecord* record)
    {
        uint8_t* target = static_cast<uint8_t*>(record->target);
        const SIZE_T regionSize = static_cast<SIZE_T>(record->originalBytes.size());

        DWORD oldProtect = 0;
        if (!VirtualProtect(target, regionSize, PAGE_EXECUTE_READWRITE, &oldProtect))
        {
            return HookStatus::ERROR_MEMORY_PROTECT;
        }

        std::memcpy(target, record->originalBytes.data(), regionSize);

        HookEntry* active = record->activeEntry;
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

        DWORD temporaryProtect = 0;
        VirtualProtect(target, regionSize, oldProtect, &temporaryProtect);
        FlushInstructionCache(GetCurrentProcess(), target, regionSize);
        return HookStatus::OK;
    }

    void ProcessThreadIPs(HANDLE thread, const std::vector<PendingChange>& changes)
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
                for (uint32_t i = 0; i < entry->instructionCount; ++i)
                {
                    const uint64_t address = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(static_cast<uint8_t*>(entry->target) + entry->oldOffsets[i]));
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
                for (uint32_t i = 0; i < entry->instructionCount; ++i)
                {
                    const uint64_t address = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(entry->allocation + entry->newOffsets[i]));
                    if (ip == address)
                    {
                        context.Rip = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(static_cast<uint8_t*>(entry->target) + entry->oldOffsets[i]));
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

    void FreezeThreads(FrozenThreads& frozen, const std::vector<PendingChange>& changes)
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
                            frozen.ids.push_back(threadEntry.th32ThreadID);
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
        frozen.ids.clear();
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

    TargetRecord* GetRecord(void* target)
    {
        for (TargetRecord* record : g_context.records)
        {
            if (record->target == target)
            {
                return record;
            }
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
        record->originalBytes.resize(available);
        std::memcpy(record->originalBytes.data(), target, available);
        g_context.records.push_back(record);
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
                g_context.records.erase(it);
                break;
            }
        }
        delete record;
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

    HookStatus ApplyChanges(const std::vector<PendingChange>& changes)
    {
        if (changes.empty())
        {
            return HookStatus::OK;
        }

        std::vector<TargetRecord*> touched;
        for (const PendingChange& change : changes)
        {
            HookEntry* entry = change.entry;
            TargetRecord* record = entry->record;

            if (std::find(touched.begin(), touched.end(), record) == touched.end())
            {
                touched.push_back(record);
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

        std::vector<PendingChange> changes;
        for (HookEntry* entry : g_context.entries)
        {
            if (entry->enabled)
            {
                changes.push_back(MakeChange(entry, false));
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
        g_context.entries.clear();

        for (TargetRecord* record : g_context.records)
        {
            delete record;
        }
        g_context.records.clear();

        g_context.initialized = false;
        return HookStatus::OK;
    }

    HookStatus Create(void* pTarget, void* pDetour, void** ppOriginal)
    {
        if (ppOriginal != nullptr)
        {
            *ppOriginal = nullptr;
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

        TargetRecord* record = GetRecord(pTarget);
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
        entry->target = pTarget;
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

        HookStatus HookStatus = SetupRelHook(entry);
        if (HookStatus != HookStatus::OK)
        {
            HookStatus = SetupAbsHook(entry);
        }
        if (HookStatus != HookStatus::OK)
        {
            delete entry;
            ReleaseRecord(record);
            return HookStatus;
        }

        if (entry->patchSize > record->originalBytes.size())
        {
            VirtualFree(entry->allocation, 0, MEM_RELEASE);
            delete entry;
            ReleaseRecord(record);
            return HookStatus::ERROR_UNSUPPORTED_FUNCTION;
        }

        g_context.entries.push_back(entry);

        if (ppOriginal != nullptr)
        {
            *ppOriginal = entry->allocation;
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
            std::vector<PendingChange> changes;
            changes.push_back(MakeChange(entry, false));
            ApplyChanges(changes);
        }

        TargetRecord* record = entry->record;
        for (auto it = g_context.entries.begin(); it != g_context.entries.end(); ++it)
        {
            if (*it == entry)
            {
                g_context.entries.erase(it);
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
            std::vector<PendingChange> changes;
            for (HookEntry* entry : g_context.entries)
            {
                if (!entry->enabled)
                {
                    changes.push_back(MakeChange(entry, true));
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

        std::vector<PendingChange> changes;
        changes.push_back(MakeChange(entry, true));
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
            std::vector<PendingChange> changes;
            for (HookEntry* entry : g_context.entries)
            {
                if (entry->enabled)
                {
                    changes.push_back(MakeChange(entry, false));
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

        std::vector<PendingChange> changes;
        changes.push_back(MakeChange(entry, false));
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

        std::vector<PendingChange> changes;
        for (HookEntry* entry : g_context.entries)
        {
            if (entry->enabled != entry->queueEnabled)
            {
                changes.push_back(MakeChange(entry, entry->queueEnabled));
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

