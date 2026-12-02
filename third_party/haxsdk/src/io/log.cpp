#include "../../include/haxsdk/io/log.h"
#include "../../include/haxsdk/io/filesystem.h"
#include "../../include/haxsdk/assert.h"
#include "../../include/haxsdk//io/console.h"

#include <strsafe.h>
#include <cstdarg>

static HFile g_File;
static c16 g_Buffer[4096];
static usize g_BufferPos = 0;

void Log::Init(const Path& path)
{
    HAX_ASSERT(!g_File.Valid());
    HAX_ASSERT(!path.Empty());

    WStringBuilder<260> prevFileName;
    prevFileName.Append(L"prev_");
    prevFileName.Append(path.Name());

    Path prevPath = path.Parent().Append(prevFileName.View());
    if (FileSystem::Exists(path))
        FileSystem::Move(path, prevPath);

    FileSystem::CreateDir(path.Parent());

    g_BufferPos = 0;
    g_File = FileSystem::Open(path, FileMode::Write);

    if (g_File.Valid())
    {
        u16 bom = 0xFEFF;
        FileSystem::Write(g_File, &bom, sizeof(bom));
    }
}

void Log::Close()
{
    if (Inited())
    {
        Log::Flush();
        FileSystem::Close(g_File);
    }
}

bool Log::Inited()
{
    return (bool)g_File;
}

void Log::Flush()
{
    if (!g_File || g_BufferPos == 0)
        return;

    FileSystem::Write(g_File, g_Buffer, g_BufferPos * sizeof(c16));
    FileSystem::Flush(g_File);
    g_BufferPos = 0;
}

static void LogV(ConsoleColor color, const c16* tag, const c16* fmt, va_list args)
{
    c16 msgBuf[512];
    int msgLen = _vsnwprintf_s(msgBuf, _countof(msgBuf), _TRUNCATE, fmt, args);
    if (msgLen < 0)
        msgLen = static_cast<int>(::wcslen(msgBuf));

    WStringBuilder<768> finalLine;
    finalLine.AppendF(L"[%-7ls:   HAXSDK] ", tag ? tag : L"INFO");
    finalLine.Append(WStringView(msgBuf, static_cast<usize>(msgLen)));
    finalLine.Append(L"\r\n");

    Console::PrintColored(color, L"%ls", finalLine.CStr());

    if (!Log::Inited() || !g_File.Valid())
        return;

    usize lineLen = finalLine.Length();
    if (lineLen == 0)
        return;

    if (g_BufferPos + lineLen > _countof(g_Buffer))
        Log::Flush();

    ::memcpy(g_Buffer + g_BufferPos, finalLine.CStr(), lineLen * sizeof(c16));
    g_BufferPos += lineLen;

    if (tag && (::wcscmp(tag, L"ERROR") == 0))
    {
        Log::Flush();
    }
}

void Log::Info(const c16* fmt, ...)
{
    va_list args; va_start(args, fmt);
    LogV(ConsoleColor::Default, L"INFO", fmt, args);
    va_end(args);
}

void Log::Debug(const c16* fmt, ...)
{
    va_list args; va_start(args, fmt);
    LogV(ConsoleColor::Cyan, L"DEBUG", fmt, args);
    va_end(args);
}

void Log::Warn(const c16* fmt, ...)
{
    va_list args; va_start(args, fmt);
    LogV(ConsoleColor::Yellow, L"WARNING", fmt, args);
    va_end(args);
}

void Log::Error(const c16* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    LogV(ConsoleColor::Red, L"ERROR", fmt, args);
    va_end(args);
}