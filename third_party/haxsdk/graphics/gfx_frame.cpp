#include "gfx_frame.h"

class GfxFrameBuffer
{
public:
    GfxFrame& GetBack() 
    { 
        return m_Buffers[m_BackIndex]; 
    }

    GfxFrame& GetFront()
    {
        SpareInfo spare = m_Spare.Load(AtomicMemOrder::Relaxed);
        if (spare.IsFresh) 
        {
            SpareInfo newInfo{m_FrontIndex, false};
            SpareInfo prevInfo = m_Spare.Exchange(newInfo, AtomicMemOrder::AcqRel);
            m_FrontIndex = prevInfo.Index;
        }
        return m_Buffers[m_FrontIndex];
    }

    void RefreshSpare()
    {
        SpareInfo newInfo{m_BackIndex, true}; 
        SpareInfo prevInfo = m_Spare.Exchange(newInfo, AtomicMemOrder::AcqRel); 
        m_BackIndex = prevInfo.Index;
    }

private:

    struct SpareInfo 
    {
        i32 Index;
        u32 IsFresh;
    };

    GfxFrame                m_Buffers[3];
    Atomic<SpareInfo>       m_Spare = SpareInfo(1, false);
    int                     m_FrontIndex;
    int                     m_BackIndex = 2;
};
static GfxFrameBuffer g_Buffer;

GfxFrame& GfxFrame::GetFront()
{
    return g_Buffer.GetFront();
}

GfxFrame& GfxFrame::GetBack()
{
    return g_Buffer.GetBack();
}

void GfxFrame::RefreshSpare()
{
    g_Buffer.RefreshSpare();
}