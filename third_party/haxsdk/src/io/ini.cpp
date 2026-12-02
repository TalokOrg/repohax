#include "../../include/haxsdk/io/ini.h"

//#include <windows.h>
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
    static HFile            g_File;

    void Init(const Path& path)
    {
        if (g_File)
            return;

        FileSystem::CreateDir(path.Parent());
        g_File = FileSystem::Open(path, FileMode::ReadWrite);
    }

    void Shutdown()
    {
        FileSystem::Close(g_File);

        for (Section* section : s_Sections)
            delete section;

        s_Sections.Clear();
    }

    void Save()
    {
        if (!g_File)
            return;

        FileSystem::Seek(g_File, 0);

        WStringBuilder sb{};

        for (const Section* section : s_Sections)
        {
            if (section->Entries.Empty())
                continue;

            sb.Clear();
            sb.AppendF(L"[%ls]\r\n", section->Name);
            FileSystem::Write(g_File, sb.CStr(), sb.SizeInBytes());

            for (const Entry& entry : section->Entries)
            {
                sb.Clear();
                sb.AppendF(L"%ls=", entry.Name.CStr());
                entry.WriteFn(entry.Data, sb);
                sb.Append(L"\r\n");
                FileSystem::Write(g_File, sb.CStr(), sb.SizeInBytes());
            }
        }

        FileSystem::Truncate(g_File);
    }

    void Load()
    {
        if (!g_File)
            return;

        FileSystem::Seek(g_File, 0);

        u64 size = FileSystem::Size(g_File);
        if (size == 0)
            return;

        Vector<c16> buffer;
        buffer.Resize(static_cast<usize>(size) / sizeof(c16) + 1);

        usize read = FileSystem::Read(g_File, buffer.Data(), static_cast<usize>(size));
        usize charCount = read / sizeof(c16);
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
                usize hash = Hash(line + 1, static_cast<usize>(lineEnd - line - 2));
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
                usize hash = Hash(line, static_cast<usize>(sep - line));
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
