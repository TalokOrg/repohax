#include "../../include/haxsdk/core/time.h"
#include "../../include/haxsdk/assert.h"
#include "../../include/haxsdk/math.h"

#include <windows.h>

struct TimeData
{
    bool    Inited;
    u64  FrameCounter;

    i64   TicksPerSecond;
    i64   TotalTicksLastFrame;
    double  Time;
    float   DeltaTime;

    float   FramerateSecPerFrameAccum;
    float   FramerateSecPerFrame[60];
    int     FramerateSecPerFrameIdx;
    int     FramerateSecPerFrameCount;
    float   Framerate;
};

static TimeData g_Data;

double Time::Total()
{
    HAX_ASSERT(g_Data.Inited);
    return g_Data.Time;
}

float Time::Delta()
{
    HAX_ASSERT(g_Data.Inited);
    return g_Data.DeltaTime;
}

i64 Time::FrameCount()
{
    HAX_ASSERT(g_Data.Inited);
    return g_Data.Time;
}

float Time::Framerate()
{
    HAX_ASSERT(g_Data.Inited);
    return g_Data.FramerateSecPerFrameCount / g_Data.FramerateSecPerFrameAccum;
}

void Time::Internal::Init()
{
    HAX_ASSERT(!g_Data.Inited);
    g_Data.Inited = true;

    g_Data.FramerateSecPerFrameCount = 1;

    ::QueryPerformanceFrequency((LARGE_INTEGER*)&g_Data.TicksPerSecond);
    ::QueryPerformanceCounter((LARGE_INTEGER*)&g_Data.TotalTicksLastFrame);
}

void Time::Internal::Update()
{
    HAX_ASSERT(g_Data.Inited);

    i64 totalTicksThisFrame = 0;
    ::QueryPerformanceCounter((LARGE_INTEGER*)&totalTicksThisFrame);

    TimeData& time = g_Data;
    time.DeltaTime = (float)(totalTicksThisFrame - time.TotalTicksLastFrame) / time.TicksPerSecond;
    time.Time += time.DeltaTime;
    time.TotalTicksLastFrame = totalTicksThisFrame;

    time.FramerateSecPerFrameAccum += time.DeltaTime - time.FramerateSecPerFrame[time.FramerateSecPerFrameIdx];
    time.FramerateSecPerFrame[time.FramerateSecPerFrameIdx] = time.DeltaTime;
    time.FramerateSecPerFrameCount = Max(time.FramerateSecPerFrameCount, ++time.FramerateSecPerFrameIdx);
    time.FramerateSecPerFrameIdx %= (int)countof(time.FramerateSecPerFrame);
}

void Time::Internal::Shutdown()
{
    HAX_ASSERT(g_Data.Inited);
    g_Data = {};
}