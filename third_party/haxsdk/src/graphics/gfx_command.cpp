#include "gfx_command.h"
#include "../../include/haxsdk/templates/atomic.h"

struct GfxCommandBuffer
{
    GfxCommandBuffer()
    {
        m_Buffers[0].Reserve(256);
        m_Buffers[1].Reserve(256);
    }

    void PushCommand(GfxCommand cmd)
    {
        usize idx = m_WriteIndex.Load(AtomicMemOrder::Relaxed);
        m_Buffers[idx].PushBack(cmd);
    }

    void Clear()
    {
        usize idx = m_WriteIndex.Load(AtomicMemOrder::Relaxed);
        m_Buffers[idx].Clear();
    }

    Vector<GfxCommand>& SwapAndGetCommands()
    {
        usize oldWriteIdx = m_WriteIndex.Load(AtomicMemOrder::Relaxed);
        usize newWriteIdx = 1 - oldWriteIdx;
        m_Buffers[newWriteIdx].Clear();
        m_WriteIndex.Store(newWriteIdx, AtomicMemOrder::Release);
        return m_Buffers[oldWriteIdx];
    }

private:
    Vector<GfxCommand> m_Buffers[2];
    Atomic<usize> m_WriteIndex = 0;
};

static GfxCommandBuffer g_GfxCommands;

void PushCommand(GfxCommand cmd)
{
    g_GfxCommands.PushCommand(cmd);
}

Vector<GfxCommand>& SwapAndGetCommands()
{
    return g_GfxCommands.SwapAndGetCommands();
}