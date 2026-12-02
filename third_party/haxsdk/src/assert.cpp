#include "../include/haxsdk/assert.h"
#include "../include/haxsdk/io/log.h"
#include "../include/haxsdk/types.h"

#include <windows.h>
#include <strsafe.h>
#include <stdlib.h>

[[noreturn]] void Panic(SourceFile file, i32 line, const c16* fmt, ...)
{
    c16 msgBuf[512];
    va_list args;
    va_start(args, fmt);
    ::StringCchVPrintfW(msgBuf, _countof(msgBuf), fmt, args);
    va_end(args);

    Log::Error(L"PANIC (%hs:%d): %ls", file.Name, line, msgBuf);

    if (::IsDebuggerPresent())
        __debugbreak();

    c16 finalBuffer[1024];
    ::StringCchPrintfW(finalBuffer, _countof(finalBuffer),
        L"Critical error!\n\n"
        L"Message: %ls\n"
        L"Location: %hs:%d\n\n"
        L"Application will be closed!",
        msgBuf, file, line);

    ::MessageBoxW(NULL, finalBuffer, L"HAXSDK - Assertion Failed",
        MB_OK | MB_ICONERROR | MB_SETFOREGROUND | MB_SYSTEMMODAL);

    ::ExitProcess(1);
}