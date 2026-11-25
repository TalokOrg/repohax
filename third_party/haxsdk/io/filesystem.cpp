#include "filesystem.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

static constexpr usize kMaxPathLen = 259;

static bool IsSlash(c16 ch)
{
    return ch == L'\\' || ch == L'/';
}

Path::Path(WStringView basePath)
{
    Append(basePath);
}

Path& Path::Append(WStringView segment)
{
    if (segment.Empty())
        return *this;

    if (m_Length > 0)
    {
        while (!segment.Empty() && IsSlash(segment.First()))
            segment.RemovePrefix(1);

        if (segment.Empty())
            return *this;

        if (!IsSlash(m_Buffer[m_Length - 1]))
        {
            HAX_PANIC(m_Length + 1 <= kMaxPathLen, L"Path buffer overflow");
            m_Buffer[m_Length++] = L'\\';
        }
    }

    HAX_PANIC(m_Length + segment.Length() <= kMaxPathLen, L"Path buffer overflow");

    for (usize i = 0; i < segment.Length(); ++i)
    {
        c16 ch = segment[i];
        m_Buffer[m_Length++] = (ch == L'/') ? L'\\' : ch;
    }

    while (m_Length > 1 && IsSlash(m_Buffer[m_Length - 1]))
    {
        if (m_Length == 3 && m_Buffer[1] == L':')
            break;
        --m_Length;
    }

    m_Buffer[m_Length] = 0;
    return *this;
}

Path& Path::Up()
{
    if (m_Length == 0)
        return *this;

    if (m_Length == 3 && m_Buffer[1] == L':' && IsSlash(m_Buffer[2]))
        return *this;

    while (m_Length > 0 && IsSlash(m_Buffer[m_Length - 1]))
        --m_Length;

    while (m_Length > 0 && !IsSlash(m_Buffer[m_Length - 1]))
        --m_Length;

    if (m_Length == 3 && m_Buffer[1] == L':' && IsSlash(m_Buffer[2]))
    {
        m_Buffer[m_Length] = 0;
        return *this;
    }

    while (m_Length > 1 && IsSlash(m_Buffer[m_Length - 1]))
    {
        if (m_Length == 3 && m_Buffer[1] == L':')
            break;
        --m_Length;
    }

    m_Buffer[m_Length] = 0;
    return *this;
}

void Path::Clear()
{
    m_Length = 0;
    m_Buffer[0] = 0;
}

Path Path::Parent() const
{
    Path copy = *this;
    copy.Up();
    return copy;
}

WStringView Path::Name() const
{
    if (m_Length == 0)
        return {};

    usize end = m_Length;
    while (end > 0 && IsSlash(m_Buffer[end - 1]))
        --end;

    if (end == 0)
        return {};

    usize start = end;
    while (start > 0 && !IsSlash(m_Buffer[start - 1]))
        --start;

    return WStringView(m_Buffer + start, end - start);
}

bool Path::Empty() const
{
    return m_Length == 0;
}

WStringView Path::CStr() const
{
    return WStringView(m_Buffer, m_Length);
}

Path::operator const c16*() const
{
    return m_Buffer;
}

namespace FileSystem
{
    Path AppData()
    {
        c16 envBuf[260] = {};
        DWORD len = ::GetEnvironmentVariableW(L"APPDATA", envBuf, 260);
        HAX_PANIC(len > 0 && len < 260, L"Failed to get APPDATA path (err: %lu)", ::GetLastError());
        return Path(WStringView(envBuf, len));
    }

    Path LocalAppData()
    {
        c16 envBuf[260] = {};
        DWORD len = ::GetEnvironmentVariableW(L"LOCALAPPDATA", envBuf, 260);
        HAX_PANIC(len > 0 && len < 260, L"Failed to get LOCALAPPDATA path (err: %lu)", ::GetLastError());
        return Path(WStringView(envBuf, len));
    }

    Path ModulePath(void* hModule)
    {
        c16 modBuf[260] = {};
        DWORD len = ::GetModuleFileNameW(static_cast<HMODULE>(hModule), modBuf, 260);
        HAX_PANIC(len > 0 && len < 260, L"GetModuleFileNameW failed (err: %lu)", ::GetLastError());
        return Path(WStringView(modBuf, len));
    }

    Path ModuleDir(void* hModule)
    {
        return ModulePath(hModule).Parent();
    }

    bool Exists(const Path& path)
    {
        if (path.Empty())
            return false;

        DWORD attrs = ::GetFileAttributesW(path);
        return attrs != INVALID_FILE_ATTRIBUTES;
    }

    bool Directory(const Path& path)
    {
        if (path.Empty())
            return false;

        DWORD attrs = ::GetFileAttributesW(path);
        return (attrs != INVALID_FILE_ATTRIBUTES) && ((attrs & FILE_ATTRIBUTE_DIRECTORY) != 0);
    }

    bool CreateDir(const Path& path)
    {
        if (path.Empty())
            return false;

        if (Directory(path))
            return true;

        c16 temp[260] = {};
        WStringView view = path.CStr();
        ::memcpy(temp, view.Data(), view.Length() * sizeof(c16));
        temp[view.Length()] = 0;

        for (usize i = 0; i < view.Length(); ++i)
        {
            if (IsSlash(temp[i]))
            {
                if (i == 2 && temp[1] == L':')
                    continue;
                if (i == 0)
                    continue;

                temp[i] = 0;
                DWORD attrs = ::GetFileAttributesW(temp);
                if (attrs == INVALID_FILE_ATTRIBUTES)
                {
                    if (!::CreateDirectoryW(temp, nullptr))
                    {
                        DWORD err = ::GetLastError();
                        HAX_PANIC(err == ERROR_ALREADY_EXISTS, L"CreateDirectoryW failed for '%ls' (err: %lu)", temp, err);
                    }
                }
                temp[i] = L'\\';
            }
        }

        if (!::CreateDirectoryW(temp, nullptr))
        {
            DWORD err = ::GetLastError();
            HAX_PANIC(err == ERROR_ALREADY_EXISTS, L"CreateDirectoryW failed for '%ls' (err: %lu)", temp, err);
        }

        return true;
    }

    bool RemoveFile(const Path& path)
    {
        if (path.Empty())
            return false;

        if (!::DeleteFileW(path))
        {
            DWORD err = ::GetLastError();
            if (err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND)
                return false;
            HAX_PANIC(false, L"DeleteFileW failed for '%ls' (err: %lu)", static_cast<const c16*>(path), err);
        }

        return true;
    }

    bool Move(const Path& from, const Path& to)
    {
        if (from.Empty() || to.Empty())
            return false;

        if (!::MoveFileExW(from, to, MOVEFILE_REPLACE_EXISTING))
        {
            DWORD err = ::GetLastError();
            if (err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND)
                return false;
            HAX_PANIC(false, L"MoveFileExW failed from '%ls' to '%ls' (err: %lu)", static_cast<const c16*>(from), static_cast<const c16*>(to), err);
        }

        return true;
    }

    HFile Open(const Path& path, FileMode mode)
    {
        HAX_PANIC(!path.Empty(), L"Cannot open file with empty path");

        DWORD access = 0;
        DWORD share = FILE_SHARE_READ;
        DWORD creation = 0;

        switch (mode)
        {
        case FileMode::Read:
            access = GENERIC_READ;
            creation = OPEN_EXISTING;
            break;
        case FileMode::Write:
            access = GENERIC_WRITE;
            creation = CREATE_ALWAYS;
            break;
        case FileMode::Append:
            access = FILE_APPEND_DATA;
            creation = OPEN_ALWAYS;
            break;
        case FileMode::ReadWrite:
            access = GENERIC_READ | GENERIC_WRITE;
            creation = OPEN_ALWAYS;
            break;
        }

        HANDLE handle = ::CreateFileW(
            path,
            access,
            share,
            nullptr,
            creation,
            FILE_ATTRIBUTE_NORMAL,
            nullptr
        );

        HAX_PANIC(handle != INVALID_HANDLE_VALUE, L"CreateFileW failed for '%ls' (err: %lu)", static_cast<const c16*>(path), ::GetLastError());

        if (mode == FileMode::Append)
        {
            DWORD pos = ::SetFilePointer(handle, 0, nullptr, FILE_END);
            HAX_PANIC(pos != INVALID_SET_FILE_POINTER || ::GetLastError() == NO_ERROR, L"SetFilePointer failed (err: %lu)", ::GetLastError());
        }

        return HFile{ handle };
    }

    void Close(HFile& file)
    {
        if (!file.Valid())
            return;

        BOOL ok = ::CloseHandle(file.Handle);
        HAX_PANIC(ok != FALSE, L"CloseHandle failed (err: %lu)", ::GetLastError());
        file.Handle = nullptr;
    }

    usize Read(HFile file, void* outBuf, usize size)
    {
        HAX_PANIC(file.Valid(), L"Invalid file handle in Read");
        if (size == 0)
            return 0;

        HAX_PANIC(outBuf != nullptr, L"Null buffer in Read");

        usize totalRead = 0;
        u8* dst = static_cast<u8*>(outBuf);

        while (totalRead < size)
        {
            usize remaining = size - totalRead;
            DWORD toRead = (remaining > 0xFFFFFFFFull) ? 0xFFFFFFFFul : static_cast<DWORD>(remaining);
            DWORD bytesRead = 0;

            BOOL ok = ::ReadFile(file.Handle, dst + totalRead, toRead, &bytesRead, nullptr);
            HAX_PANIC(ok != FALSE, L"ReadFile failed (err: %lu)", ::GetLastError());

            if (bytesRead == 0)
                break;

            totalRead += bytesRead;
        }

        return totalRead;
    }

    usize Write(HFile file, const void* data, usize size)
    {
        HAX_PANIC(file.Valid(), L"Invalid file handle in Write");
        if (size == 0)
            return 0;

        HAX_PANIC(data != nullptr, L"Null data in Write");

        usize totalWritten = 0;
        const u8* src = static_cast<const u8*>(data);

        while (totalWritten < size)
        {
            usize remaining = size - totalWritten;
            DWORD toWrite = (remaining > 0xFFFFFFFFull) ? 0xFFFFFFFFul : static_cast<DWORD>(remaining);
            DWORD bytesWritten = 0;

            BOOL ok = ::WriteFile(file.Handle, src + totalWritten, toWrite, &bytesWritten, nullptr);
            HAX_PANIC(ok != FALSE, L"WriteFile failed (err: %lu)", ::GetLastError());

            if (bytesWritten == 0)
                break;

            totalWritten += bytesWritten;
        }

        return totalWritten;
    }

    void Flush(HFile file)
    {
        HAX_PANIC(file.Valid(), L"Invalid file handle in Flush");
        BOOL ok = ::FlushFileBuffers(file.Handle);
        HAX_PANIC(ok != FALSE, L"FlushFileBuffers failed (err: %lu)", ::GetLastError());
    }

    u64 Size(HFile file)
    {
        HAX_PANIC(file.Valid(), L"Invalid file handle in Size");
        LARGE_INTEGER fileSize{};
        BOOL ok = ::GetFileSizeEx(file.Handle, &fileSize);
        HAX_PANIC(ok != FALSE, L"GetFileSizeEx failed (err: %lu)", ::GetLastError());
        return static_cast<u64>(fileSize.QuadPart);
    }

    void Seek(HFile file, u64 offset)
    {
        HAX_PANIC(file.Valid(), L"Invalid file handle in Seek");
        LARGE_INTEGER pos{};
        pos.QuadPart = static_cast<LONGLONG>(offset);
        BOOL ok = ::SetFilePointerEx(file.Handle, pos, nullptr, FILE_BEGIN);
        HAX_PANIC(ok != FALSE, L"SetFilePointerEx failed (err: %lu)", ::GetLastError());
    }

    void Truncate(HFile file)
    {
        HAX_PANIC(file.Valid(), L"Invalid file handle in Truncate");
        BOOL ok = ::SetEndOfFile(file.Handle);
        HAX_PANIC(ok != FALSE, L"SetEndOfFile failed (err: %lu)", ::GetLastError());
    }

    bool ReadAllBytes(const Path& path, Vector<u8>& outData)
    {
        HFile file = Open(path, FileMode::Read);
        u64 fileSize = Size(file);
        HAX_PANIC(fileSize <= static_cast<u64>(static_cast<usize>(-1)), L"File too large to read into memory");

        usize size = static_cast<usize>(fileSize);
        outData.Resize(size);

        if (size > 0)
        {
            usize readBytes = Read(file, outData.Data(), size);
            HAX_PANIC(readBytes == size, L"Incomplete file read");
        }

        Close(file);
        return true;
    }

    bool WriteAllBytes(const Path& path, const void* data, usize size)
    {
        HFile file = Open(path, FileMode::Write);
        if (size > 0)
        {
            usize writtenBytes = Write(file, data, size);
            HAX_PANIC(writtenBytes == size, L"Incomplete file write");
        }
        
        Close(file);
        return true;
    }
}