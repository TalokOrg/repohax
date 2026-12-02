#pragma once

#include "../types.h"
#include "filesystem.h"

namespace Log
{
    void Init(const Path& path);
    void Close();
    bool Inited();
    void Flush();
    void Info(const c16* fmt, ...);
    void Debug(const c16* fmt, ...);
    void Warn(const c16* fmt, ...);
    void Error(const c16* fmt, ...);
}