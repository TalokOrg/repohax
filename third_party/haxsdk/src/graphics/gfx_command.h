#pragma once

#include "../../include/haxsdk/types.h"
#include "../../include/haxsdk/templates/ref.h"
#include "../../include/haxsdk/templates/vector.h"
#include "../../include/haxsdk/core/texture.h"

#include <variant>

struct GfxCreateTexture1
{
    HTexture Id;
    Ref<u8[]> Pixels;
    Ref<Texture::Internal::SharedData> SharedData;
};

struct GfxCreateTexture2
{
    HTexture Id;
    void* Texture;
    Ref<Texture::Internal::SharedData> SharedData;
};

struct GfxUpdateTexture
{
    HTexture Id;
    URect Rect;
    Ref<u8[]> Src;
};

struct GfxDestroyTexture
{
    HTexture Id;
};

using GfxCommand = std::variant<GfxCreateTexture1, GfxCreateTexture2, GfxUpdateTexture, GfxDestroyTexture>;

void PushCommand(GfxCommand cmd);
Vector<GfxCommand>& SwapAndGetCommands();