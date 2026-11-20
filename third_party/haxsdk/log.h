#pragma once

#include "types.h"

namespace Core
{
    void InitLogger(const c16* path);
    void Log(const c16* fmt, ...);
    void LogDebug(const c16* fmt, ...);
    void LogWarning(const c16* fmt, ...);
    void LogError(const c16* fmt, ...);
    void FlushLog();
}