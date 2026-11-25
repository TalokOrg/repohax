#pragma once

#include "../templates/string.h"
#include "../types.h"
#include "filesystem.h"
#include "math.h"

namespace Ini
{
    using StringBuilder = WStringBuilder<128>;
    using FileWriteFn = void(*)(void*, StringBuilder&);
    using FileReadFn = void(*)(void*, const c16*);

    inline void FileWrite_Int(void* data, StringBuilder& sb)     { sb.AppendF(L"%d", *(i32*)data); }
    inline void FileWrite_Float(void* data, StringBuilder& sb)   { sb.AppendF(L"%.3f", *(f32*)data); }
    inline void FileWrite_Bool(void* data, StringBuilder& sb)    { sb.AppendF(L"%d", *(bool*)data); }
    inline void FileWrite_Vector2(void* data, StringBuilder& sb) { Vector2* vec = (Vector2*)data; sb.AppendF(L"%.3f,%.3f", vec->X, vec->Y); }

    inline void FileRead_Int(void* data, const c16* str)        { swscanf_s(str, L"%d", (i32*)data); }
    inline void FileRead_Float(void* data, const c16* str)      { swscanf_s(str, L"%f", (f32*)data); }
    inline void FileRead_Bool(void* data, const c16* str)       { i32 v; swscanf_s(str, L"%d", &v); *(bool*)data = v; }
    inline void FileRead_Vector2(void* data, const c16* str)    { Vector2* vec = (Vector2*)data; swscanf_s(str, L"%f,%f", &vec->X, &vec->Y); }

    void Init(const Path& path);
    void Shutdown();
    void Save();
    void Load();
    void AddEntry(const c16* section, const c16* name, void* data, FileWriteFn writeFn, FileReadFn readFn);
    void RemoveEntry(const c16* section, const c16* name);
}
