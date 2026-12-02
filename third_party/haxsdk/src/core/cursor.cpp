#include "../../include/haxsdk/core/cursor.h"
#include "../../include/haxsdk/core/window.h"
#include "../../include/haxsdk/templates/vector.h"

#include <windows.h>
#undef LoadIcon

struct CursorIcon
{
    Span<u8> FileBytes;
    HCURSOR OsHandle;
};

struct CursorManager
{
    bool Inited = false;

    CursorType PrevCursorType = CursorType::Inherited;
    CursorType CursorType = CursorType::Inherited;

    Vector<CursorIcon> LoadedIcons{};
    HIcon IconsMap[(usize)CursorType::COUNT]{};
};

static CursorManager g_Manager;

void Cursor::SetType(CursorType cursor)
{
    HAX_ASSERT(g_Manager.Inited);
    g_Manager.CursorType = cursor;
}

void Cursor::SetIcon(CursorType CursorType, HIcon icon)
{
    HAX_ASSERT(g_Manager.Inited);
    g_Manager.IconsMap[(size_t)CursorType] = icon;
}

#pragma pack(push, 1)
struct CurDirHeader
{
    u16 Reserved; // Всегда 0
    u16 CursorType;     // 2 для курсора (.cur), 1 для иконки (.ico)
    u16 Count;    // Количество изображений в файле
};

struct CurDirEntry
{
    u8  Width;
    u8  Height;
    u8  ColorCount;
    u8  Reserved;
    u16 HotspotX;     // Координата X точки клика
    u16 HotspotY;     // Координата Y точки клика
    u32 BytesInRes;   // Размер данных изображения
    u32 ImageOffset;  // Смещение от начала файла до данных изображения
};
#pragma pack(pop)

static HCURSOR CreateIcon(Span<u8> bytes)
{
    const u8* data = bytes.begin();
    const size_t size = bytes.Size();

    if (size < sizeof(CurDirHeader))
        return NULL;

    const auto* header = reinterpret_cast<const CurDirHeader*>(data);
    if (header->CursorType != 2 || header->Count == 0)
        return NULL;

    const size_t entriesEnd = sizeof(CurDirHeader) + header->Count * sizeof(CurDirEntry);
    if (size < entriesEnd)
        return NULL;

    u32 currentDpi = Window::Dpi();
    int targetWidth  = ::GetSystemMetricsForDpi(SM_CXCURSOR, currentDpi);
    int targetHeight = ::GetSystemMetricsForDpi(SM_CYCURSOR, currentDpi);

    // 1. Ищем наиболее подходящий по размеру кадр из доступных в .cur
    const auto* entries = reinterpret_cast<const CurDirEntry*>(data + sizeof(CurDirHeader));
    const CurDirEntry* bestEntry = &entries[0];
    int bestDiff = INT_MAX;

    for (u16 i = 0; i < header->Count; ++i)
    {
        int w = (entries[i].Width == 0) ? 256 : entries[i].Width;
        int diff = std::abs(w - targetWidth);
        if (diff < bestDiff)
        {
            bestDiff = diff;
            bestEntry = &entries[i];
        }
    }

    if (bestEntry->ImageOffset + bestEntry->BytesInRes > size)
        return NULL;

    // 2. Формируем буфер формата RT_CURSOR: [HotspotX (2B)] + [HotspotY (2B)] + [ImageData]
    Vector<u8> resourceBuffer;
    resourceBuffer.Resize(4 + bestEntry->BytesInRes);

    std::memcpy(resourceBuffer.Data(), &bestEntry->HotspotX, 2);
    std::memcpy(resourceBuffer.Data() + 2, &bestEntry->HotspotY, 2);
    std::memcpy(resourceBuffer.Data() + 4, data + bestEntry->ImageOffset, bestEntry->BytesInRes);

    // 3. Создаем HCURSOR
    return ::CreateIconFromResourceEx(
        resourceBuffer.Data(),
        static_cast<DWORD>(resourceBuffer.Size()),
        FALSE,      // FALSE = курсор, TRUE = иконка
        0x00030000, // Версия формата
        targetWidth,
        targetHeight,
        LR_DEFAULTCOLOR
    );
}

HIcon Cursor::LoadIcon(Span<u8> bytes)
{
    HAX_ASSERT(g_Manager.Inited);

    HIcon handle = (HIcon)g_Manager.LoadedIcons.Size();

    HCURSOR osHandle = CreateIcon(bytes);
    g_Manager.LoadedIcons.PushBack({bytes, osHandle});

    return handle;
}

void Cursor::UnloadIcon(HIcon hIcon)
{
    HAX_ASSERT(g_Manager.Inited);

    CursorIcon& icon = g_Manager.LoadedIcons[(usize)hIcon];
    if (!icon.OsHandle)
        return;

    ::DestroyIcon((HICON)icon.OsHandle);
    icon.OsHandle = nullptr;
    icon.FileBytes = {};
}

Optional<void*> Cursor::OsHandle()
{
    if (!g_Manager.Inited)
        return {};

    CursorType type = g_Manager.PrevCursorType;

    if (type == CursorType::Inherited)
        return {};

    if (type == CursorType::None)
        return nullptr;

    HIcon hIcon = g_Manager.IconsMap[(size_t)type];
    if (hIcon != HIcon::Invalid)
    {
        HCURSOR hCustomCursor = (HCURSOR)g_Manager.LoadedIcons[(usize)hIcon].OsHandle;
        if (hCustomCursor)
            return hCustomCursor;
    }

    LPTSTR winIcon = IDC_ARROW;
    switch (type)
    {
        case CursorType::Arrow:        winIcon = IDC_ARROW; break;
        case CursorType::TextInput:    winIcon = IDC_IBEAM; break;
        case CursorType::ResizeAll:    winIcon = IDC_SIZEALL; break;
        case CursorType::ResizeEW:     winIcon = IDC_SIZEWE; break;
        case CursorType::ResizeNS:     winIcon = IDC_SIZENS; break;
        case CursorType::ResizeNESW:   winIcon = IDC_SIZENESW; break;
        case CursorType::ResizeNWSE:   winIcon = IDC_SIZENWSE; break;
        case CursorType::Hand:         winIcon = IDC_HAND; break;
        case CursorType::Wait:         winIcon = IDC_WAIT; break;
        case CursorType::Progress:     winIcon = IDC_APPSTARTING; break;
        case CursorType::NotAllowed:   winIcon = IDC_NO; break;
    }

    return ::LoadCursorW(0, winIcon);
}

void Cursor::Internal::Init()
{
    HAX_ASSERT(!g_Manager.Inited);
    g_Manager.Inited = true;

    g_Manager.LoadedIcons.Resize(1);
}

void Cursor::Internal::Shutdown()
{
    HAX_ASSERT(g_Manager.Inited);

    for (usize i = 1; i < g_Manager.LoadedIcons.Size(); ++i)
        UnloadIcon((HIcon)i);

    g_Manager = {};
}

void Cursor::Internal::Update()
{
    HAX_ASSERT(g_Manager.Inited);

    bool update = g_Manager.PrevCursorType != g_Manager.CursorType;
    
    g_Manager.PrevCursorType = g_Manager.CursorType;
    g_Manager.CursorType = CursorType::Inherited;

    if (update)
        if (auto opt = OsHandle())
            ::SetCursor((HCURSOR)*opt);
}

void Cursor::Internal::EndFrame()
{
    // HAX_ASSERT(g_Manager.Inited);
    // if (g_Manager.CursorType != g_Manager.PrevCursorType)
    //     ::PostMessageW((HWND)Window::Handle(), WM_SETCURSOR, (WPARAM)Window::Handle(), MAKELPARAM(HTCLIENT, WM_MOUSEMOVE));
}

void Cursor::Internal::ReloadIcons()
{
    HAX_ASSERT(g_Manager.Inited);

    for (CursorIcon& icon : g_Manager.LoadedIcons)
    {
        if (!icon.OsHandle)
            continue;

        ::DestroyIcon(icon.OsHandle);
        icon.OsHandle = CreateIcon(icon.FileBytes);
    }
}