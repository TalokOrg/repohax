#pragma once

#include "../types.h"
#include "../templates/span.h"
#include "../templates/optional.h"

enum class HIcon : usize { Invalid = 0 };

enum class CursorType
{
    Inherited = -2,
    None = -1,
    Arrow = 0,
    TextInput,
    ResizeAll,
    ResizeNS,
    ResizeEW,
    ResizeNESW,
    ResizeNWSE,
    Hand,
    Wait,
    Progress,
    NotAllowed,
    COUNT
};

namespace Cursor
{
    void SetType(CursorType cursor);
    void SetIcon(CursorType type, HIcon icon);
    
    HIcon LoadIcon(Span<u8> bytes);
    void UnloadIcon(HIcon icon);

    Optional<void*> OsHandle();

    //

    namespace Internal
    {
        void Init();
        void Shutdown();
        void Update();
        void EndFrame();
        void ReloadIcons();
    }
}