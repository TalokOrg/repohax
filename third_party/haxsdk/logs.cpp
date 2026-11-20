#include "log.h"

#include <Windows.h>
#include <strsafe.h>
#include <stdlib.h>

#include "assert.h"

static HANDLE g_hFile = INVALID_HANDLE_VALUE;
static c16 g_Buffer[4096];
static usize g_BufferPos = 0;

void Core::InitLogger(const c16* fileName)
{
    HAX_ASSERT(g_hFile == INVALID_HANDLE_VALUE);
    HAX_ASSERT(fileName != nullptr);

    // 1. Правильно формируем имя для предыдущего лога, даже если передан путь с папками
    c16 prevName[MAX_PATH];
    const c16* lastSlash = ::wcsrchr(fileName, L'\\');
    const c16* lastFwdSlash = ::wcsrchr(fileName, L'/');
    if (lastFwdSlash > lastSlash)
        lastSlash = lastFwdSlash;

    if (lastSlash)
    {
        // Копируем путь до имени файла и добавляем "prev_" перед самим именем
        usize dirLen = (usize)(lastSlash - fileName + 1);
        ::StringCchPrintfW(prevName, MAX_PATH, L"%.*lsprev_%ls", (int)dirLen, fileName, lastSlash + 1);
    }
    else
    {
        ::StringCchPrintfW(prevName, MAX_PATH, L"prev_%ls", fileName);
    }

    // 2. Переименовываем старый лог (MOVEFILE_REPLACE_EXISTING сам заменит существующий prev_)
    ::MoveFileExW(fileName, prevName, MOVEFILE_REPLACE_EXISTING);

    // 3. Открываем новый файл
    g_BufferPos = 0;
    g_hFile = ::CreateFileW(
        fileName,
        GENERIC_WRITE,
        FILE_SHARE_READ, // Позволяет открывать лог в Блокноте во время работы игры
        nullptr,
        CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        nullptr
    );

    if (g_hFile != INVALID_HANDLE_VALUE)
    {
        u16 bom = 0xFEFF;
        DWORD written = 0;
        ::WriteFile(g_hFile, &bom, sizeof(bom), &written, nullptr);
    }
}

// void CloseLogFile(LogFile& logFile)
// {
//     //!
// }

void Core::FlushLog()
{
    if (g_hFile == INVALID_HANDLE_VALUE || !g_hFile || g_BufferPos == 0)
        return;

    DWORD written = 0;
    ::WriteFile(g_hFile, g_Buffer, (DWORD)(g_BufferPos * sizeof(c16)), &written, nullptr);
    g_BufferPos = 0;
}

static void LogV(const c16* tag, const c16* fmt, va_list args)
{
    if (g_hFile == INVALID_HANDLE_VALUE || !g_hFile)
        return;

    c16 msgBuf[512];
    ::StringCchVPrintfW(msgBuf, _countof(msgBuf), fmt, args);

    c16 finalLine[768];
    c16* endPtr = nullptr;

    HRESULT hr = ::StringCchPrintfExW(
        finalLine,
        _countof(finalLine),
        &endPtr,
        nullptr,
        STRSAFE_IGNORE_NULLS,
        L"[%-7ls:   HAXSDK] %ls\r\n",
        tag ? tag : L"INFO",
        msgBuf
    );

    if (FAILED(hr) && hr != STRSAFE_E_INSUFFICIENT_BUFFER)
        return;

    // Вычисляем длину в символах без лишнего вызова wcslen
    usize lineLen = endPtr ? (usize)(endPtr - finalLine) : ::wcslen(finalLine);
    if (lineLen == 0)
        return;

    // Если новая строка не влезает в оставшееся место — сбрасываем текущий буфер на диск
    if (g_BufferPos + lineLen > _countof(g_Buffer))
        Core::FlushLog();

    // Копируем сформированную строку в общий буфер
    ::memcpy(g_Buffer + g_BufferPos, finalLine, lineLen * sizeof(c16));
    g_BufferPos += lineLen;

    // Если это ошибка или фатальный сбой — сразу сбрасываем на диск, чтобы не потерять при краше
    if (tag && (::wcscmp(tag, L"ERROR") == 0 || ::wcscmp(tag, L"FATAL") == 0))
    {
        Core::FlushLog();
    }
}

void Core::Log(const c16* fmt, ...)
{
    va_list args; va_start(args, fmt);
    LogV(L"INFO", fmt, args);
    va_end(args);
}

void Core::LogDebug(const c16* fmt, ...)
{
    va_list args; va_start(args, fmt);
    LogV(L"DEBUG", fmt, args);
    va_end(args);
}

void Core::LogWarning(const c16* fmt, ...)
{
    va_list args; va_start(args, fmt);
    LogV(L"WARNING", fmt, args);
    va_end(args);
}

void Core::LogError(const c16* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    LogV(L"ERROR", fmt, args);
    va_end(args);
}