#include "ini.h"
#include "templates/string.h"

#include <Windows.h>
#include <wchar.h>

namespace Ini
{
    struct Entry
    {
        String      Name;
        usize       Hash;
        void*       Data;
        FileWriteFn WriteFn;
        FileReadFn  ReadFn;
    };

    struct Section
    {
        const c16*    Name;
        usize         Hash;
        Vector<Entry> Entries;
    };

    static Vector<Section*> s_Sections;
    static usize            s_OsFile;

    void Init(const c16* path)
    {
        if (s_OsFile)
            return;

        HANDLE hFile = ::CreateFileW(path, GENERIC_WRITE | GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (hFile == INVALID_HANDLE_VALUE)
            return;

        s_OsFile = (usize)hFile;
    }

    void Shutdown()
    {
        if (s_OsFile)
        {
            ::CloseHandle((HANDLE)s_OsFile);
            s_OsFile = 0;
        }

        for (Section* section : s_Sections)
            delete section;

        s_Sections.Clear();
    }

    void Save()
    {
        if (!s_OsFile)
            return;

        ::SetFilePointer((HANDLE)s_OsFile, 0, nullptr, FILE_BEGIN);

        WStringBuilder sb{};
        DWORD written = 0;

        for (const Section* section : s_Sections)
        {
            if (section->Entries.Empty())
                continue;

            sb.Clear();
            sb.AppendF(L"[%s]\r\n", section->Name);
            ::WriteFile((HANDLE)s_OsFile, sb.CStr(), (DWORD)sb.SizeInBytes(), &written, nullptr);

            for (const Entry& entry : section->Entries)
            {
                sb.Clear();
                sb.AppendF(L"%s=", entry.Name.CStr());
                entry.WriteFn(entry.Data, sb);
                sb.Append(L"\r\n");
                ::WriteFile((HANDLE)s_OsFile, sb.CStr(), (DWORD)sb.SizeInBytes(), &written, nullptr);
            }
        }

        ::SetEndOfFile((HANDLE)s_OsFile);
    }

    void Load()
    {
        if (!s_OsFile)
            return;

        HANDLE hFile = (HANDLE)s_OsFile;
        ::SetFilePointer(hFile, 0, nullptr, FILE_BEGIN);

        DWORD size = ::GetFileSize(hFile, nullptr);
        if (size == 0 || size == INVALID_FILE_SIZE)
            return;

        Vector<c16> buffer;
        buffer.Resize((usize)size / sizeof(c16) + 1);

        DWORD read = 0;
        ::ReadFile(hFile, buffer.Data(), size, &read, nullptr);

        usize charCount = (usize)read / sizeof(c16);
        buffer[charCount] = L'\0';

        const c16* fileEnd = &buffer[charCount];
        c16* line = buffer.begin();

        Section* activeSection = nullptr;
        while (line < fileEnd)
        {
            c16* lineEnd = line + 1;
            while (lineEnd < fileEnd && *lineEnd != L'\n' && *lineEnd != L'\r')
                ++lineEnd;
            *lineEnd = L'\0';

            if (*line == L'[' && *(lineEnd - 1) == L']')
            {
                usize hash = Hash(line + 1, (usize)(lineEnd - line - 2));
                for (Section* section : s_Sections)
                {
                    if (section->Hash == hash)
                    {
                        activeSection = section;
                        break;
                    }
                }
            }

            c16* sep = wcschr(line, L'=');
            if (sep && activeSection != nullptr)
            {
                *sep = L'\0';
                usize hash = Hash(line, (usize)(sep - line));
                for (Entry& entry : activeSection->Entries)
                {
                    if (entry.Hash == hash && entry.ReadFn)
                    {
                        entry.ReadFn(entry.Data, sep + 1);
                        break;
                    }
                }
            }

            line = lineEnd + 1;
            while (line < fileEnd && (*line == L'\n' || *line == L'\r'))
                ++line;
        }
    }

    void AddEntry(const c16* section, const c16* name, void* data, FileWriteFn writeFn, FileReadFn readFn)
    {
        usize sectionHash = Hash((void*)section, wcslen(section));

        Entry newEntry{name, Hash((void*)name, wcslen(name)), data, writeFn, readFn};

        for (Section* existing : s_Sections)
        {
            if (existing->Hash != sectionHash)
                continue;

            for (const Entry& entry : existing->Entries)
            {
                if (entry.Hash == newEntry.Hash)
                    return;
            }

            existing->Entries.PushBack(newEntry);
            return;
        }

        Section* newSection = new Section();
        newSection->Name = section;
        newSection->Hash = sectionHash;
        newSection->Entries.PushBack(newEntry);

        s_Sections.PushBack(newSection);
    }

    void RemoveEntry(const c16* section, const c16* name)
    {
        const usize nameHash = Hash(name);
        const usize sectionHash = Hash(section);

        for (Section* existing : s_Sections)
        {
            if (existing->Hash != sectionHash)
                continue;

            Vector<Entry>& entries = existing->Entries;
            for (usize i = 0; i < entries.Size(); ++i)
            {
                if (entries[i].Hash == nameHash)
                {
                    entries.Erase(i);
                    return;
                }
            }
        }
    }
}
