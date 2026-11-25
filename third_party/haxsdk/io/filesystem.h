#pragma once

#include "../types.h"
#include "../templates/string.h"
#include "../templates/vector.h"

struct Path
{    
    constexpr Path() = default;
    Path(WStringView basePath);

    Path& Append(WStringView segment);
    Path& Up();
    void Clear();

    Path Parent() const;
    WStringView Name() const;
    bool Empty() const;

    WStringView CStr() const;
    operator const c16*() const;

private:
    c16 m_Buffer[260] = {};
    usize m_Length = 0;
};

enum class FileMode : u8
{
    Read,
    Write,
    Append,
    ReadWrite
};

struct HFile
{
    constexpr bool Valid() const { return Handle != nullptr; }
    constexpr explicit operator bool() const { return Valid(); }
    constexpr bool operator==(const HFile&) const = default;

    void* Handle = nullptr;
};

namespace FileSystem
{
    Path AppData();
    Path LocalAppData();
    Path ModulePath(void* hModule = nullptr);
    Path ModuleDir(void* hModule = nullptr);

    bool Exists(const Path& path);
    bool Directory(const Path& path);
    bool CreateDir(const Path& path);
    bool RemoveFile(const Path& path);
    bool Move(const Path& from, const Path& to);

    HFile Open(const Path& path, FileMode mode);
    void  Close(HFile& file);
    usize Read(HFile file, void* outBuf, usize size);
    usize Write(HFile file, const void* data, usize size);
    void  Flush(HFile file);
    u64   Size(HFile file);
    void Seek(HFile file, u64 offset);
    void Truncate(HFile file);

    bool ReadAllBytes(const Path& path, Vector<u8>& outData);
    bool WriteAllBytes(const Path& path, const void* data, usize size);
}