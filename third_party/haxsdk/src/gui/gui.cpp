#include "../../include/haxsdk/gui/gui.h"
#include "../../include/haxsdk/templates/hashmap.h"
#include "../../include/haxsdk/core/input.h"
#include "../../include/haxsdk/core/time.h"
#include "../../include/haxsdk/core/window.h"
#include "../../include/haxsdk/core/input.h"
#include "../graphics/gfx_frame.h"
#include "../graphics/gfx_frame.h"

#include <windows.h>
#include <wchar.h>
#include <algorithm>

namespace Gui
{
    static constexpr usize kInvalidId = -1;

    enum class LayoutType 
    { 
        Root,
        Container,
        Horizontal,
        Vertical
    };
    
    struct Layout
    {
        bool        IsRoot() const          { return Type == LayoutType::Root; }
        bool        IsHorizontal() const    { return Type == LayoutType::Horizontal; }
        bool        IsVertical() const      { return Type == LayoutType::Vertical || Type == LayoutType::Container; }

        Vector2     CursorPos;
        Rect        Bounds;
        Rect        LastItem;
        float       Spacing;
        LayoutType  Type;
    };

    struct Rotation
    {
        float Angle;
        float Sin;
        float Cos;
    };

    enum ContainerFlag
    {
        ContainerFlag_None = 0,
        ContainerFlag_Clip = 1 << 0,
        ContainerFlag_ScrollX = 1 << 1,
        ContainerFlag_ScrollY = 1 << 2,
        ContainerFlag_ScrollVisible = 1 << 3,
        ContainerFlag_FitX = 1 << 4,
        ContainerFlag_FitY = 1 << 5,
    };

    struct Container
    {
        bool        ScrollX() const         { return Flags & ContainerFlag_ScrollX; }
        bool        ScrollY() const         { return Flags & ContainerFlag_ScrollY; }
        bool        ScrollVisible() const   { return Flags & ContainerFlag_ScrollVisible; }

        bool        FitsX() const           { return Flags & ContainerFlag_FitX; }
        bool        FitsY() const           { return Flags & ContainerFlag_FitY; }

        bool        Clipping() const        { return Flags & ContainerFlag_Clip; }
        bool        RequiresState() const   { return Flags > ContainerFlag_Clip; }

        usize      Id;
        Rect        Bounds;
        u32      Flags;
    };

    struct Layer
    {
        usize              Id;
        i32                 ZOrder;
        i32                 SkipCounter;

        Vector<GfxItem>     RenderItems;
        Vector<GfxBatch>    RenderBatches;

        Vector<Rotation>    RotationStack;
        Rotation            CurrentRotation;

        Vector<Rect>        ClipRectStack;
        Rect                CurrentClipRect;

        Vector<Layout>      LayoutStack;
        Layout              CurrentLayout;

        Vector<Container>   ContainerStack;
        Container           CurrentContainer;
        usize              CurrentScrollId;
    };

    struct Interaction
    {
        usize FocusedItemId;
        usize ClickedItemId;
        struct
        {
            struct { usize Id = kInvalidId; i32 ZOrder = INT_MIN; } HoveredItem, HoveredContainer;
            usize ActiveItemId;
        } ThisFrame, NextFrame;
    };

    static struct 
    {
        bool Inited = false;
        
        Interaction         Interaction{};
        u8                  GlobalAlpha = 255;

        Vector<Layer*>      Layers{};
        Vector<Layer*>      LayerStack{};
        Layer*              CurrentLayer{};
        Layer*              DefaultLayer{};

        HashMap<usize, IStatePool*>  StatePools{};
    } g_Context;

    static void ResetLayer(Layer& layer)
    {
        layer.RenderItems.Clear();
        layer.RenderBatches.Clear();
        layer.CurrentLayout.Bounds = Rect();
        layer.CurrentLayout.CursorPos = Vector2();
        layer.CurrentContainer.Bounds = layer.CurrentClipRect = Rect{{}, Window::ClientArea().GetSize()};
        layer.CurrentRotation = Rotation{.Angle = 0.f, .Sin = 0.f, .Cos = 1.f};
    }
    
    namespace Internal
    {
        void Init()
        {
            HAX_ASSERT(!g_Context.Inited);
            g_Context.Inited = true;
            
            CreateLayer(L"Default", 0);
            g_Context.DefaultLayer = g_Context.Layers[0];
        }

        void BeginFrame()
        {
            g_Context.LayerStack.Clear();
            g_Context.CurrentLayer = g_Context.DefaultLayer;
            SetGlobalAlpha(1.f);

            for (Layer* layer : g_Context.Layers)
                ResetLayer(*layer);
        }

        void UpdateInteraction()
        {
            Interaction& inter = g_Context.Interaction;

            inter.ThisFrame.HoveredItem = inter.NextFrame.HoveredItem;
            inter.ThisFrame.HoveredContainer = inter.NextFrame.HoveredContainer;
            inter.ThisFrame.ActiveItemId = inter.NextFrame.ActiveItemId;
            inter.NextFrame.ActiveItemId = kInvalidId;
            inter.ClickedItemId = kInvalidId;

            if (Input::LmbJustPressed())
            {
                inter.ThisFrame.ActiveItemId = inter.ThisFrame.HoveredItem.Id;
                inter.FocusedItemId = inter.ThisFrame.ActiveItemId;
            }

            if (Input::LmbJustReleased())
            {
                if (inter.ThisFrame.ActiveItemId == inter.ThisFrame.HoveredItem.Id)
                    inter.ClickedItemId = inter.ThisFrame.ActiveItemId;
                inter.ThisFrame.ActiveItemId = kInvalidId;
            }

            inter.NextFrame.HoveredItem = {};
            inter.NextFrame.HoveredContainer = {};
        }

        void EndFrame()
        {
            for (Layer* layer : g_Context.Layers)
            {
                HAX_ASSERT(layer->ContainerStack.Empty() && "Begin / End container mismatch!");
                HAX_ASSERT(layer->ClipRectStack.Empty() && "Push / Pop cliprect mismatch!");
                HAX_ASSERT(layer->RotationStack.Empty() && "Begin / End rotation mismatch!");
                HAX_ASSERT(layer->LayoutStack.Empty() && "Begin / End layout mismatch!");
            }

            std::sort(g_Context.Layers.begin(), g_Context.Layers.end(), [](Layer* l1, Layer* l2) { return l1->ZOrder < l2->ZOrder; });

            {
                usize totalItems = 0;
                for (Layer* layer : g_Context.Layers)
                    totalItems += layer->RenderItems.Size();

                auto& frame = GfxFrame::GetBack();
                frame.Items.Resize(totalItems);

                usize offset = 0;
                for (Layer* layer : g_Context.Layers)
                {
                    memcpy((u8*)frame.Items.begin() + offset, layer->RenderItems.Data(), layer->RenderItems.Size() * sizeof(GfxItem));
                    offset += layer->RenderItems.Size() * sizeof(GfxItem);
                }
            }

            {
                usize totalItems = 0;
                for (Layer* layer : g_Context.Layers)
                    totalItems += layer->RenderBatches.Size();

                auto& frame = GfxFrame::GetBack();
                frame.Batches.Resize(totalItems);

                usize offset = 0;
                for (Layer* layer : g_Context.Layers)
                {
                    CopyMemory((u8*)frame.Batches.begin() + offset, layer->RenderBatches.Data(), layer->RenderBatches.Size() * sizeof(GfxBatch));
                    offset += layer->RenderBatches.Size() * sizeof(GfxBatch);
                }
            }

            //g_FramesData.GetBack().AtlasUpdFrame = g_Context.AtlasUpdFrame;
            //g_FramesData.GetBack().FrameNum = g_Context.TotalFrames;
            GfxFrame::GetBack().ClientSize = Window::ClientArea().GetSize();
            GfxFrame::RefreshSpare();
        }

        void Shutdown()
        {
            for (auto& p : g_Context.StatePools)                   { delete p.Value; }
            for (Layer* layer : g_Context.Layers)                  { delete layer; }

            g_Context = {};
            GfxFrame::GetBack() = {};
        }
    }

    static void AddRenderItemToLayer(Layer& layer, GfxItem& item, HTexture tex = HTexture::Invalid)
    {
        layer.RenderItems.PushBack(item);

        GfxBatch newBatch{};

        if (!layer.RenderBatches.Empty())
        {
            const GfxBatch& prevBatch = layer.RenderBatches.Last();

            newBatch = prevBatch;
            newBatch.ActionMask = GfxBatch::Action_None;
            newBatch.InstancesNum = 0;
        }

        if (tex != HTexture::Invalid && tex != newBatch.Texture)
        {
            newBatch.Texture = tex;
            newBatch.ActionMask |= GfxBatch::Action_SetTexture;
        }

        if (newBatch.ClipRect != layer.CurrentClipRect)
        {
            newBatch.ClipRect = layer.CurrentClipRect;
            newBatch.ActionMask |= GfxBatch::Action_SetClipRect;
        }

        if (newBatch.ActionMask != GfxBatch::Action_None)
            layer.RenderBatches.PushBack(newBatch);

        layer.RenderBatches.Last().InstancesNum++;
    }

    static Layer& GetCurrentLayer()
    {
        return *g_Context.CurrentLayer;
    }

    static u8 ApplyGlobalAlpha(u8 val)
    {
        u32 t = u32(g_Context.GlobalAlpha) * val + 128;
        return u8((t + (t >> 8)) >> 8);
    }

    void SetGlobalAlpha(f32 v)
    {
        v = Clamp(v, 0.0f, 1.0f);
        g_Context.GlobalAlpha = u8(v * 255.0f + 0.5f);
    }

    void DrawRect(Vector2 a, Vector2 b, const RectParams& params)
    {
        Color fill = params.FillColor; fill.A = ApplyGlobalAlpha(fill.A);
        Color border = params.BorderColor; border.A = ApplyGlobalAlpha(border.A);

        Layer& currentLayer = GetCurrentLayer();

        const bool colorsTransparent = fill.IsTransparent() && border.IsTransparent();
        if (colorsTransparent || IsDrawingSkipped())
            return;

        Vector4 r = params.Rounding; 
        Vector2 size = { b.X - a.X, b.Y - a.Y };

        float scale = 1.0f;
        auto checkSide = [&](float r1, float r2, float sideLen) { if (sideLen > 0.001f && (r1 + r2) > sideLen) scale = Min(scale, sideLen / (r1 + r2)); };
        checkSide(r.X, r.Y, size.X);
        checkSide(r.W, r.Z, size.X);
        checkSide(r.X, r.W, size.Y);
        checkSide(r.Y, r.Z, size.Y);
        if (scale < 1.0f)
            r.X *= scale; r.Y *= scale; r.Z *= scale; r.W *= scale;

        GfxItem item{};
        item.Color1 = fill;
        item.Color2 = border;
        item.Type = GfxItem::Type::Rect;
        item.Sin = currentLayer.CurrentRotation.Sin;
        item.Cos = currentLayer.CurrentRotation.Cos;
        item.Rect.Min = a;
        item.Rect.Max = b;
        item.Rect.R = r;
        item.Rect.BorderTh = params.BorderTh;

        AddRenderItemToLayer(currentLayer, item);
    }

    void DrawEllipse(Vector2 c, Vector2 r, const EllipseParams& params)
    {
        Color fill = params.FillColor; fill.A = ApplyGlobalAlpha(fill.A);
        Color border = params.BorderColor; border.A = ApplyGlobalAlpha(border.A);

        Layer& currentLayer = GetCurrentLayer();

        const bool colorsTransparent = params.FillColor.IsTransparent() && params.BorderColor.IsTransparent();
        if (colorsTransparent || IsDrawingSkipped())
            return;

        GfxItem item{};
        item.Type = GfxItem::Type::Ellipse;
        item.Color1 = fill;
        item.Color2 = border;
        item.Sin = currentLayer.CurrentRotation.Sin;
        item.Cos = currentLayer.CurrentRotation.Cos;
        item.Ellipse.Center = c;
        item.Ellipse.R = r;
        item.Ellipse.BorderTh = params.BorderTh;

        AddRenderItemToLayer(currentLayer, item);
    }

    void DrawCircle(Vector2 c, float r, const CircleParams& params)
    {
        DrawEllipse(c, Vector2(r, r), params);
    }

    void DrawTriangle(Vector2 a, Vector2 b, Vector2 c, const TriangleParams& params)
    {
        Color fill = params.FillColor; fill.A = ApplyGlobalAlpha(fill.A);
        Color border = params.BorderColor; border.A = ApplyGlobalAlpha(border.A);

        Layer& currentLayer = GetCurrentLayer();

        const bool colorsTransparent = fill.IsTransparent() && border.IsTransparent();
        if (colorsTransparent || IsDrawingSkipped())
            return;

        GfxItem item{};
        item.Type = GfxItem::Type::Triangle;
        item.Color1 = fill;
        item.Color2 = border;
        item.Sin = currentLayer.CurrentRotation.Sin;
        item.Cos = currentLayer.CurrentRotation.Cos;
        item.Triangle.A = a;
        item.Triangle.B = b;
        item.Triangle.C = c;
        item.Triangle.BorderTh = params.BorderTh;

        AddRenderItemToLayer(currentLayer, item);
    }

    void DrawLine(Vector2 a, Vector2 b, const LineParams& params)
    {
        Color fill = params.FillColor; fill.A = ApplyGlobalAlpha(fill.A);

        Layer& currentLayer = GetCurrentLayer();

        if (params.Th <= 0.f || fill.IsTransparent() || IsDrawingSkipped())
            return;

        a.X = Floor(a.X) + 0.5f;
        a.Y = Floor(a.Y) + 0.5f;
        b.X = Floor(b.X) + 0.5f;
        b.Y = Floor(b.Y) + 0.5f;

        GfxItem item{};
        item.Type = GfxItem::Type::Line;
        item.Color1 = fill;
        item.Sin = currentLayer.CurrentRotation.Sin;
        item.Cos = currentLayer.CurrentRotation.Cos;
        item.Line.A = a;
        item.Line.B = b;
        item.Line.Th = params.Th;

        AddRenderItemToLayer(currentLayer, item);
    }

    void DrawTexture(HTexture hImage, Vector2 a, Vector2 b, const ImageParams& params)
    {
        if (hImage == HTexture::Invalid)
            return;

        Color bg = params.BgColor; bg.A = ApplyGlobalAlpha(bg.A);

        Layer& currentLayer = GetCurrentLayer();

        if (a.X >= b.X || a.Y >= b.Y || bg.IsTransparent() || IsDrawingSkipped())
            return;

        GfxItem item{};
        item.Type = GfxItem::Type::Image;
        item.Sin = currentLayer.CurrentRotation.Sin;
        item.Cos = currentLayer.CurrentRotation.Cos;
        item.Color1 = bg;
        item.Image.A = a;
        item.Image.B = b;
        item.Image.UVmin = params.UVmin;
        item.Image.UVmax = params.UVmax;
        item.Image.R = params.R;

        AddRenderItemToLayer(currentLayer, item, hImage);
    }

    static Vector2 AddGlyphToLayer(Layer& layer, const Font::Glyph& glyph, Vector2 pos, float size, const GlyphParams& params)
    {
        Vector2 tl; tl.X = pos.X + glyph.OffX;
                    tl.Y = pos.Y + glyph.OffY;
        Vector2 br; br.X = tl.X + (float)glyph.W;
                    br.Y = tl.Y + (float)glyph.H;

        GfxItem item{};
        item.Type = GfxItem::Type::Glyph;
        item.Sin = layer.CurrentRotation.Sin;
        item.Cos = layer.CurrentRotation.Cos;
        item.Color1 = params.Color;
        item.Glyph.A = Round(tl);
        item.Glyph.B = Round(br);
        item.Glyph.UVmin = glyph.UV0;
        item.Glyph.UVmax = glyph.UV1;

        AddRenderItemToLayer(layer, item);

        Vector2 resultPos = pos;
        resultPos.X += Round(glyph.Advance * params.Spacing);
        return resultPos;
    }

    Vector2 DrawString(HFont hFont, WStringView text, Vector2 pos, float size, const TextParams& params)
    {
        TextParams finalParams = params;
        finalParams.Color.A = ApplyGlobalAlpha(finalParams.Color.A);

        Layer& currentLayer = GetCurrentLayer();

        if (size < 1.f || finalParams.Color.IsTransparent() || IsDrawingSkipped())
            return pos;

        Vector2 glyphPos = Round(pos);
        usize len = text.Length();

        for (usize i = 0; i < len; ++i)
        {
            u32 codePoint = (u32)text[i];

            if (codePoint == '\n')
            {
                glyphPos = Round(Vector2(pos.X, glyphPos.Y + Font::GetLineHeight(hFont, size)));
                continue;
            }

            if (i + 1 < len && IS_SURROGATE_PAIR(text[i], text[i + 1])) 
            {
                u32 low = (u32)text[i + 1];
                if (IS_LOW_SURROGATE(low)) 
                {
                    wchar_t high = text[i];
                    wchar_t low = text[i + 1];
                    codePoint = 0x10000 + ((high - 0xD800) << 10) + (low - 0xDC00);
                    i++;
                }
            }

            const Font::Glyph& glyph = Font::Internal::GetGlyph(hFont, codePoint, (u32)size);
            glyphPos = AddGlyphToLayer(currentLayer, glyph, glyphPos, size, finalParams);

            /*if (i + 1 < len)
            {
            u32 nextCodePoint = (u32)text[i + 1];
            glyphPos.X += GetKerning(font, codePoint, nextCodePoint) * size;
            }*/
        }

        return glyphPos;
    }

    void DrawLogo(Vector2 a, Vector2 b, Color col)
    {
        col.A = ApplyGlobalAlpha(col.A);

        Layer& currentLayer = GetCurrentLayer();

        if (col.IsTransparent() || IsDrawingSkipped())
            return;

        GfxItem item{};
        item.Type = GfxItem::Type::Logo;
        item.Color1 = col;
        item.Sin = currentLayer.CurrentRotation.Sin;
        item.Cos = currentLayer.CurrentRotation.Cos;
        item.Logo.A = a;
        item.Logo.B = b;

        AddRenderItemToLayer(currentLayer, item);
    }

    IStatePool** GetStatePool(usize typeId)
    {
        return g_Context.StatePools.Get(typeId);
    }

    void AddStatePool(usize typeId, IStatePool* pool)
    {
        g_Context.StatePools.Insert(typeId, pool);
    }

    struct StringEditState { usize CursorPos; float BlinkAnim; float LastTime; };

    bool StringEdit(usize id, HFont hFont, wchar_t* buf, usize bufSize, float fontH, const Rect& bounds, const StringEditParams& params)
    {
        if (fontH < 1.f)
            return false;

        fontH = Round(fontH);
        u32 size = (u32)fontH;

        usize len = wcslen(buf);
        const Vector2 textSize = Font::CalcTextSize(hFont, WStringView(buf, len), fontH);

        Rect area;
        area.Min = bounds.Min;
        area.Max = area.Min + Max(bounds.GetSize(), textSize);
        
        StringEditState& state = GetState<StringEditState>(id);

        auto res = Interact(id, area);
        bool clicked = res.Pressed;
        bool focused = res.Focused;

        Vector2 textPos;
        textPos.X = Round(bounds.Min.X);
        textPos.Y = Round(bounds.Min.Y + (area.GetHeight() - textSize.Y) / 2.f);

        if (buf[0] == '\0' && !params.Hint.Empty())
            DrawString(hFont, params.Hint, textPos, fontH, {.Color = params.HintColor});

        state.CursorPos = Min(state.CursorPos, len);
        const Vector2 mousePos = Input::MousePos();
        if (clicked)
            state.CursorPos = (mousePos.X <= textPos.X) ? 0 : len;

        float caretVisualX = textPos.X;
        bool changed = false;

        if (focused)
        {
            float totalTime = (float)Time::Total();

            state.BlinkAnim += Time::Delta();

            if (Input::KeyDownRepeat(KeyCode::Delete) && state.CursorPos < len)
            {
                wmemmove(&buf[state.CursorPos], &buf[state.CursorPos + 1], len - state.CursorPos);
                state.BlinkAnim = 0;
                --len;
                changed = true;
            }

            if (Input::KeyDownRepeat(KeyCode::BackSpace) && state.CursorPos > 0)
            {
                wmemmove(&buf[state.CursorPos - 1], &buf[state.CursorPos], len - state.CursorPos + 1);
                state.CursorPos--;
                state.BlinkAnim = 0;
                --len;
                changed = true;
            }

            if (Input::KeyDownRepeat(KeyCode::LeftArrow) && state.CursorPos > 0)
            {
                state.CursorPos--;
                state.BlinkAnim = 0;
                changed = true;
            }

            if (Input::KeyDownRepeat(KeyCode::RightArrow) && state.CursorPos < len)
            {
                state.BlinkAnim = 0;
                state.CursorPos++;
                changed = true;
            }

            usize extraSpace = bufSize - len - 1;
            for (usize i = 0; i < Input::JustEnteredChars().Size() && i < extraSpace; ++i)
            {
                wmemmove(&buf[state.CursorPos + 1], &buf[state.CursorPos], len - state.CursorPos + 1);
                buf[state.CursorPos++] = Input::JustEnteredChars()[i];
                state.BlinkAnim = 0;
                len++;
                changed = true;
            }

            if (changed)
                state.LastTime = totalTime;
        }

        for (usize i = 0; i <= len; ++i)
        {
            if (i == state.CursorPos)
                caretVisualX = textPos.X;

            if (i < len)
            {
                c16 sym = buf[i];
                const Font::Glyph& glyph = Font::Internal::GetGlyph(hFont, sym, fontH);
                float charWidth = glyph.Advance;

                if (clicked && mousePos.X >= textPos.X && mousePos.X < (textPos.X + charWidth))
                {
                    state.CursorPos = i + 1;
                    state.BlinkAnim = 0;

                    if (mousePos.X < (textPos.X + charWidth * 0.5f))
                    {
                        state.CursorPos = i;
                        caretVisualX = textPos.X;
                    }
                }

                textPos = AddGlyphToLayer(GetCurrentLayer(), glyph, textPos, fontH, {.Color = params.TextColor});
            }
        }

        if (focused)
        {
            if (bool cursorVisible = Mod(state.BlinkAnim, 1.20f) <= 0.80f)
            {
                Vector2 a{caretVisualX, textPos.Y};
                Vector2 b{caretVisualX, textPos.Y + textSize.Y};

                DrawLine(a, b, {.FillColor = params.CaretColor});
            }
        }

        return changed;
    }

    struct ContainerState
    {
        Rect Bounds;
        struct
        {
            Vector2     Offset = { -1.f, -1.f };
            float       TargetOffsetY = -1.f;
            float       LastTimeHeldX, LastTimeHeldY;
            ScrollStyle Style;
        } Scroll;
    };

    void BeginContainer(usize id, const ContainerParams& params)
    {
        Layer& currentLayer = GetCurrentLayer();
        Container& currentContainer = currentLayer.CurrentContainer;

        // Calculate bounds
        Vector2 cursorPos = GetCursorPos();
        Vector2 spaceLeft = currentContainer.Bounds.Max - cursorPos;

        Vector2 size{params.W, params.H};
        if (size.X <= 0.f) size.X = spaceLeft.X + size.X;
        if (size.Y <= 0.f) size.Y = spaceLeft.Y + size.Y;

        u32 flags = ContainerFlag_None;
        if (params.Clip)            { flags |= ContainerFlag_Clip; }
        if (params.ScrollX)         { flags |= ContainerFlag_ScrollX; }
        if (params.ScrollY)         { flags |= ContainerFlag_ScrollY; }
        if (params.ScrollVisible)   { flags |= ContainerFlag_ScrollVisible; }
        if (params.FitX)            { flags |= ContainerFlag_FitX; flags &= ~ContainerFlag_ScrollX; }
        if (params.FitY)            { flags |= ContainerFlag_FitY; flags &= ~ContainerFlag_ScrollY; }

        Rect bounds = Rect(cursorPos, cursorPos + size);

        Vector2 layoutPos = cursorPos;

        if (flags > ContainerFlag_Clip)
        {
            HAX_ASSERT(id > 0);
            auto& state = GetState<ContainerState>(id);
            state.Scroll.Style = params.Style;

            if (flags & ContainerFlag_FitX)
                bounds.Max.X = bounds.Min.X + state.Bounds.GetSize().X;
            if (flags & ContainerFlag_FitY)
                bounds.Max.Y = bounds.Min.Y + state.Bounds.GetSize().Y;

            auto& scroll = state.Scroll;
            if ((flags & ContainerFlag_ScrollY) != 0 && scroll.Offset.Y >= 0.f)
            {
                currentLayer.CurrentScrollId = id; 

                Vector2 mousePos = Input::MousePos();
                if (currentLayer.CurrentClipRect.Contains(mousePos) && bounds.Contains(mousePos))
                {
                    auto& hoveredCont = g_Context.Interaction.NextFrame.HoveredContainer;

                    if (currentLayer.ZOrder >= hoveredCont.ZOrder)
                    {
                        hoveredCont.Id = id;
                        hoveredCont.ZOrder = currentLayer.ZOrder;
                    }
                }

                bounds.Max.X -= params.Style.TrackWidth * Window::Scaler();
                layoutPos.Y -= Floor(scroll.Offset.Y);
            }

            if ((flags & ContainerFlag_ScrollX) != 0 && scroll.Offset.X >= 0.f)
            {
                currentLayer.CurrentScrollId = id; 

                bounds.Max.Y -= params.Style.TrackWidth * Window::Scaler();
                layoutPos.X -= Floor(scroll.Offset.X);
                flags |= ContainerFlag_ScrollX;
            }
        }

        currentLayer.LayoutStack.PushBack(currentLayer.CurrentLayout);

        Layout& currentLayout = currentLayer.CurrentLayout;
        currentLayout.CursorPos = layoutPos;
        currentLayout.Bounds = Rect(layoutPos, layoutPos);
        currentLayout.Type = LayoutType::Container;

        currentLayer.ContainerStack.PushBack(currentContainer);
        currentContainer.Bounds = bounds;
        currentContainer.Id = id;
        currentContainer.Flags = flags;

        if ((flags & ContainerFlag_Clip))
            PushClipRect(bounds);
    }

    Vector2 GetContentRegionAvail()
    {
        Layer& layer = *g_Context.CurrentLayer;
        return layer.CurrentContainer.Bounds.Max - layer.CurrentLayout.CursorPos;
    }

    void ScrollYTo(float posY)
    {
        usize id = g_Context.CurrentLayer->CurrentScrollId;
        if (id == kInvalidId)
            return;

        ContainerState& state = GetState<ContainerState>(id);

        float minY = state.Bounds.Min.Y;
        float maxY = state.Bounds.Max.Y;

        if (posY > minY && posY < maxY)
            state.Scroll.TargetOffsetY = posY - minY;
    }

    InterRes Interact(usize id, const Rect& bounds)
    {
        auto& ctx = g_Context;

        if (id == kInvalidId)
            return InterRes();

        if (id == ctx.Interaction.ThisFrame.ActiveItemId)
            ctx.Interaction.NextFrame.ActiveItemId = id;

        bool isOtherItemActive = ctx.Interaction.ThisFrame.ActiveItemId != kInvalidId && ctx.Interaction.ThisFrame.ActiveItemId != id;
        bool isBoundsHovered = bounds.Contains(Input::MousePos()) && ctx.CurrentLayer->CurrentClipRect.Contains(Input::MousePos());
        if (!isOtherItemActive && isBoundsHovered)
        {
            auto& hoveredItem = ctx.Interaction.NextFrame.HoveredItem;

            if (ctx.CurrentLayer->ZOrder >= hoveredItem.ZOrder)
            {
                hoveredItem.Id = id;
                hoveredItem.ZOrder = ctx.CurrentLayer->ZOrder;
            }
        }

        InterRes res{};
        res.Active = ctx.Interaction.ThisFrame.ActiveItemId == id;
        res.Focused = ctx.Interaction.FocusedItemId == id;
        res.Hovered = ctx.Interaction.ThisFrame.HoveredItem.Id == id;
        res.Pressed = res.Active && res.Hovered;
        res.Clicked = ctx.Interaction.ClickedItemId == id;
        return res;
    }

    bool IsItemHovered(usize id)
    {
        return g_Context.Interaction.ThisFrame.HoveredItem.Id;
    }

    bool IsItemFocused(usize id)
    {
        return g_Context.Interaction.FocusedItemId;
    }

    bool IsItemActive(usize id)
    {
        return g_Context.Interaction.ThisFrame.ActiveItemId;
    }

    bool IsItemClicked(usize id)
    {
        return g_Context.Interaction.ClickedItemId;
    }

    bool IsItemPressed(usize id)
    {
        return IsItemActive(id) && IsItemHovered(id);
    }

    i32 GetHoveredItemZOrder()
    {
        return g_Context.Interaction.ThisFrame.HoveredItem.ZOrder;
    }

    usize GetHoveredItemId()
    {
        return g_Context.Interaction.ThisFrame.HoveredItem.Id;
    }

    bool IsItemPressedRepeat(usize id, float delay, float interval)
    {
        if (!IsItemPressed(id))
            return false;

        float downDur = Input::MouseDownDuration();

        if (downDur == 0.f)
            return true;

        if (downDur <= delay)
            return false;

        float currentRel = downDur - delay;
        float prevRel = Input::MousePrevDownDuration() - delay;

        i32 currentStep = (i32)(currentRel / interval);
        i32 prevStep = (i32)(prevRel / interval);

        return currentStep > prevStep;
    }

    static void BeginLayout(float spacing, LayoutType type)
    {
        Layer& layer = GetCurrentLayer();
        Layout& currentLayout = layer.CurrentLayout;

        layer.LayoutStack.PushBack(currentLayout);
        currentLayout.Bounds = Rect(currentLayout.CursorPos, currentLayout.CursorPos);
        currentLayout.Type = type;
        currentLayout.Spacing = spacing;
    }

    static void EndLayout(LayoutType type)
    {
        Layer& currentLayer = GetCurrentLayer();
        Layout& currentLayout = currentLayer.CurrentLayout;

        HAX_ASSERT(currentLayout.Type == type);
        HAX_ASSERT(!currentLayer.LayoutStack.Empty() && "Begin / End layout mismatch!");

        const Vector2 size = currentLayout.Bounds.GetSize();

        currentLayout = currentLayer.LayoutStack.Last();
        PlaceItem(size);
        currentLayer.LayoutStack.PopBack();
    }

    void BeginVertical(float spacing)
    {
        BeginLayout(spacing, LayoutType::Vertical);
    }

    void EndVertical()
    {
        EndLayout(LayoutType::Vertical);
    }

    void BeginHorizontal(float spacing)
    {
        BeginLayout(spacing, LayoutType::Horizontal);
    }

    void EndHorizontal()
    {
        EndLayout(LayoutType::Horizontal);
    }

    void PlaceItem(const Vector2& size)
    {
        Layout& currentLayout = GetCurrentLayer().CurrentLayout;

        Rect itemBounds;
        itemBounds.Min = currentLayout.CursorPos;
        itemBounds.Max = itemBounds.Min + size;
        currentLayout.Bounds.Add(itemBounds);
        currentLayout.LastItem = itemBounds;

        Space(currentLayout.Spacing + (currentLayout.IsHorizontal() ? size.X : size.Y));
    }

    void Space(float pixels)
    {
        Layout& currentLayout = GetCurrentLayer().CurrentLayout;
        if (currentLayout.IsHorizontal()) { currentLayout.CursorPos.X += pixels; }
        if (currentLayout.IsVertical())   { currentLayout.CursorPos.Y += pixels; }
    }

    Vector2 GetCursorPos()
    {
        return GetCurrentLayer().CurrentLayout.CursorPos;
    }

    Rect GetLastPlacedItem()
    {
        return GetCurrentLayer().CurrentLayout.LastItem;
    }

    void SetCursorPos(const Vector2& pos)
    {
        Layout& layout = GetCurrentLayer().CurrentLayout;
        HAX_ASSERT(layout.IsRoot() && "SetCursorPos must be used in root layers");
        layout.CursorPos = pos;
    }

    void VerticalLine(float th, const Color& color, float size)
    {
        if (size <= 0.f) 
            size = GetContentRegionAvail().Y + size;

        Rect bounds;
        bounds.Min = GetCursorPos();
        bounds.Max = bounds.Min + Vector2(th, size);

        PlaceItem(bounds.GetSize());
        if (IsItemVisible(bounds))
            DrawRect(bounds.Min, bounds.Max, {.FillColor = color});
    }

    void HorizontalLine(float th, const Color& color, float size)
    {
        if (size <= 0.f) 
            size = GetContentRegionAvail().X + size;

        Rect bounds;
        bounds.Min = GetCursorPos();
        bounds.Max = bounds.Min + Vector2(size, th);

        PlaceItem(bounds.GetSize());
        if (IsItemVisible(bounds))
            DrawRect(bounds.Min, bounds.Max, { .FillColor = color });
    }

    Rect GetLayoutBounds()
    {
        return g_Context.CurrentLayer->CurrentLayout.Bounds;
    }

    float GetLayoutSpacing()
    {
        return g_Context.CurrentLayer->CurrentLayout.Spacing;
    }

    void ResetCursor()
    {
        Layout& currentLayout = GetCurrentLayer().CurrentLayout;
        currentLayout.CursorPos = currentLayout.Bounds.Min;
    }

    bool IsItemVisible(const Rect& bounds)
    {
        Layer& currentLayer = GetCurrentLayer();
        return !IsDrawingSkipped() && currentLayer.CurrentClipRect.Intersects(bounds);
    }

    static void UpdateWheelScroll(usize id, ContainerState& state, float maxHeight, float maxOffset)
    {
        auto& ctx = g_Context;

        auto& scroll = state.Scroll;

        if (ctx.Interaction.ThisFrame.HoveredContainer.Id == id && Input::MouseDeltaWheel().Y != 0.f)
        {
            scroll.TargetOffsetY -= Input::MouseDeltaWheel().Y * maxHeight * 0.2f;
            scroll.TargetOffsetY = Max(scroll.TargetOffsetY, 0.f);
            scroll.TargetOffsetY = Min(scroll.TargetOffsetY, maxOffset);
        }

        const float stiffness = 15.0f; 

        float delta = scroll.TargetOffsetY - scroll.Offset.Y;

        if (Abs(delta) < 0.1f)
        {
            scroll.Offset.Y = scroll.TargetOffsetY;
            return;
        }

        scroll.Offset.Y += delta * (1.0f - expf(-stiffness * Time::Delta()));
    }

    void EndContainer()
    {
        Layer& currentLayer = GetCurrentLayer();
        Layout& currentLayout = currentLayer.CurrentLayout;
        Container& currentContainer = currentLayer.CurrentContainer;

        HAX_ASSERT(currentLayout.Type == LayoutType::Container);

        ContainerState* state = nullptr;
        if (currentContainer.RequiresState())
            state = &GetState<ContainerState>(currentContainer.Id);

        if (state)
            state->Bounds = currentLayout.Bounds;

        Rect contentBounds = currentLayout.Bounds;
        float maxHeight = currentContainer.Bounds.GetSize().Y;
        float maxWidth = currentContainer.Bounds.GetSize().X;
        float height = contentBounds.GetSize().Y;
        float width = contentBounds.GetSize().X;
        bool yScrollVisible = (height > maxHeight && currentContainer.ScrollY());
        bool xScrollVisible = (width > maxWidth && currentContainer.ScrollX());
        Vector2 realSize = currentContainer.Bounds.GetSize();
        if (yScrollVisible)
            realSize.X += state->Scroll.Style.TrackWidth;
        if (xScrollVisible)
            realSize.Y += state->Scroll.Style.TrackWidth;

        currentLayout = currentLayer.LayoutStack.Last();
        currentLayer.LayoutStack.PopBack();
        PlaceItem(realSize);

        if ((currentContainer.Flags & ContainerFlag_Clip))
            PopClipRect();

        // Scroll
        if (currentContainer.ScrollX() || currentContainer.ScrollY())
        {
            auto& scroll = state->Scroll;

            usize internalId = (usize)&scroll;

            float trackWidth = Max(3.f, state->Scroll.Style.TrackWidth * Window::Scaler());
            float padding = Max(0.f, Min(state->Scroll.Style.ThumbPadding * Window::Scaler(), (trackWidth - 1) / 2.f));
            float thumbWidth = trackWidth - padding * 2.f;

            // ScrollY
            if (currentLayer.CurrentContainer.ScrollY())
            {
                if (yScrollVisible)
                {
                    height = Max(height, maxHeight);

                    bool firstFrameVisible = scroll.Offset.Y < 0.f;
                    scroll.Offset.Y = Max(0.f, Min(scroll.Offset.Y, height - maxHeight));

                    if (currentContainer.ScrollVisible())
                    {
                        Rect trackBounds;
                        trackBounds.Min = currentLayer.CurrentContainer.Bounds.GetTR();
                        trackBounds.Max = currentLayer.CurrentContainer.Bounds.GetBR() + Vector2(trackWidth, 0.f);

                        Rect thumbBounds;
                        thumbBounds.Min = trackBounds.Min + Vector2(padding, scroll.Offset.Y / height * trackBounds.GetSize().Y + padding);
                        thumbBounds.Max = thumbBounds.Min + Vector2(thumbWidth, maxHeight / height * trackBounds.GetSize().Y - padding * 2.f);

                        InterRes trackHitTest = Interact(internalId, trackBounds);
                        InterRes thumbHitTest = Interact(internalId + 1, thumbBounds);

                        if (!firstFrameVisible)
                        {
                            Color trackColor = state->Scroll.Style.TrackCol;
                            DrawRect(trackBounds.Min, trackBounds.Max, { .BorderColor = trackColor, .FillColor = trackColor });

                            Color thumbColorHeld = state->Scroll.Style.ThumbActiveCol;
                            Color thumbColorHovered = state->Scroll.Style.ThumbHovCol;
                            Color thumbColor = thumbHitTest.Active ? thumbColorHeld : thumbHitTest.Hovered ? thumbColorHovered : state->Scroll.Style.ThumbCol;
                            DrawRect(thumbBounds.Min, thumbBounds.Max, { .FillColor = thumbColor, .Rounding = 5_px });
                        }

                        UpdateWheelScroll(currentContainer.Id, *state, maxHeight, height - maxHeight);

                        if (trackHitTest.Pressed && (float)Time::Total() - scroll.LastTimeHeldY > 0.2f)
                        {
                            scroll.LastTimeHeldY = (float)Time::Total();

                            float delta = 0.f;
                            if (Input::MousePos().Y < thumbBounds.Min.Y) delta = -maxHeight;
                            if (Input::MousePos().Y > thumbBounds.Max.Y) delta = maxHeight;

                            scroll.Offset.Y += delta;
                            scroll.TargetOffsetY += delta;
                        }

                        if (thumbHitTest.Active)
                        {
                            float delta = Input::MouseDeltaPos().Y / trackBounds.GetSize().Y * height;
                            scroll.Offset.Y += delta;
                            scroll.TargetOffsetY += delta;
                        }
                    }
                    else
                        UpdateWheelScroll(currentContainer.Id, *state, maxHeight, height - maxHeight);

                    scroll.Offset.Y = Min(scroll.Offset.Y, height - maxHeight);
                    scroll.Offset.Y = Max(scroll.Offset.Y, 0.f);

                    scroll.TargetOffsetY = Max(scroll.TargetOffsetY, 0.f);
                    scroll.TargetOffsetY = Min(scroll.TargetOffsetY, height - maxHeight);
                }
                else
                {
                    scroll.Offset.Y = -1;
                    scroll.TargetOffsetY = -1;
                }
            }

            // ScrollX
            if (currentContainer.ScrollX())
            {
                if (xScrollVisible)
                {
                    width = Max(width, maxWidth);

                    bool firstFrameVisible = scroll.Offset.X < 0.f;
                    scroll.Offset.X = Max(0.f, Min(scroll.Offset.X, width - maxWidth));

                    Rect trackBounds;
                    trackBounds.Min = currentContainer.Bounds.GetBL();
                    trackBounds.Max = currentContainer.Bounds.GetBR() + Vector2(0.f, trackWidth);

                    Rect thumbBounds;
                    thumbBounds.Min = trackBounds.Min + Vector2(scroll.Offset.X / width * trackBounds.GetSize().X + padding, padding);
                    thumbBounds.Max = thumbBounds.Min + Vector2(maxWidth / width * trackBounds.GetSize().X - padding * 2.f, thumbWidth);

                    InterRes trackHitTest = Interact(internalId + 2, trackBounds);
                    InterRes thumbHitTest = Interact(internalId + 3, thumbBounds);

                    if (!firstFrameVisible)
                    {
                        Color trackColor = state->Scroll.Style.TrackCol;
                        DrawRect(trackBounds.Min, trackBounds.Max, {.FillColor = trackColor});

                        Color thumbColorHeld = state->Scroll.Style.ThumbActiveCol;
                        Color thumbColorHovered = state->Scroll.Style.ThumbHovCol;
                        Color thumbColor = thumbHitTest.Active ? thumbColorHeld : thumbHitTest.Hovered ? thumbColorHovered : state->Scroll.Style.ThumbCol;
                        DrawRect(thumbBounds.Min, thumbBounds.Max, {.FillColor = thumbColor, .Rounding = 5_px});
                    }

                    if (trackHitTest.Pressed && (float)Time::Total() - scroll.LastTimeHeldX > 0.2f)
                    {
                        scroll.LastTimeHeldX = (float)Time::Total();

                        if (Input::MousePos().X < thumbBounds.Min.X) scroll.Offset.X -= maxWidth;
                        if (Input::MousePos().X > thumbBounds.Max.X) scroll.Offset.X += maxWidth;
                    }

                    if (thumbHitTest.Active)
                        scroll.Offset.X += Input::MouseDeltaPos().X / trackBounds.GetSize().X * width;

                    scroll.Offset.X = Max(scroll.Offset.X, 0.f);
                    scroll.Offset.X = Min(scroll.Offset.X, width - maxWidth);
                }
                else
                    scroll.Offset.X = -1;
            }
        }

        currentContainer = currentLayer.ContainerStack.Last();
        currentLayer.ContainerStack.PopBack();
    }

    Rect GetContainerBounds()
    {
        return g_Context.CurrentLayer->CurrentContainer.Bounds;
    }

    void CreateLayer(WStringView name, i32 zOrder)
    {
        HAX_ASSERT(g_Context.Inited);

        usize id = Hash(name);

        for (Layer* layer : g_Context.Layers)
        {
            HAX_ASSERT(layer->Id != id && "Layer name already occupied");
            HAX_ASSERT(layer->ZOrder != zOrder && "Layer zorder already occupied");
        }

        Layer* newLayer = new Layer();
        newLayer->Id = id;
        newLayer->ZOrder = zOrder;
        ResetLayer(*newLayer);

        g_Context.Layers.PushBack(newLayer);

        if (g_Context.CurrentLayer == nullptr)
            g_Context.CurrentLayer = newLayer;
    }

    void CreateLayer(i32 zOrder)
    {
        wchar_t name[20]{};
        swprintf_s(name, _countof(name), L"Layer_%d", zOrder);

        CreateLayer(name, zOrder);
    }

    static Layer* FindLayerById(usize id)
    {
        for (Layer* layer : g_Context.Layers)
            if (layer->Id == id)
                return layer;

        return nullptr;
    }

    void SwitchLayer(WStringView name)
    {
        HAX_ASSERT(g_Context.Inited);

        usize id = Hash(name);
        Layer* layer = FindLayerById(id);

        HAX_ASSERT(layer != nullptr && "Layer not found");

        g_Context.LayerStack.PushBack(g_Context.CurrentLayer);
        g_Context.CurrentLayer = layer;
    }

    void SwitchLayer(i32 zOrder)
    {
        Layer* target = nullptr;
        for (Layer* layer : g_Context.Layers)
            if (layer->ZOrder == zOrder)
                target = layer;

        HAX_ASSERT(target != nullptr && "Layer not found");

        g_Context.LayerStack.PushBack(g_Context.CurrentLayer);
        g_Context.CurrentLayer = target;
    }

    void RestoreLayer()
    {
        HAX_ASSERT(!g_Context.LayerStack.Empty() && "Layer stack empty");

        g_Context.CurrentLayer = g_Context.LayerStack.Last();
        g_Context.LayerStack.PopBack();
    }

    i32 GetCurLayerZOrder()
    {
        return GetCurrentLayer().ZOrder;
    }

    void PushSkipDrawing()
    {
        HAX_ASSERT(g_Context.Inited);
        g_Context.CurrentLayer->SkipCounter++;
    }

    void PopSkipDrawing(u32 count)
    {
        HAX_ASSERT(g_Context.Inited);
        i32& counter = g_Context.CurrentLayer->SkipCounter;
        HAX_ASSERT(counter > 0 && "Begin / End skip mismatch");
        counter--;
    }

    bool IsDrawingSkipped()
    {
        Layer& currentLayer = GetCurrentLayer();
        return currentLayer.SkipCounter > 0 || currentLayer.CurrentClipRect.IsInverted();
    }

    void BeginRotation(float angleRad)
    {
        Layer& currentLayer = GetCurrentLayer();
        Rotation& currentRotation = currentLayer.CurrentRotation;

        currentLayer.RotationStack.PushBack(currentRotation);

        currentRotation.Angle += angleRad;
        currentRotation.Sin = Sin(currentRotation.Angle);
        currentRotation.Cos = Cos(currentRotation.Angle);
    }

    void EndRotation()
    {
        Layer& currentLayer = GetCurrentLayer();

        HAX_ASSERT(!currentLayer.RotationStack.Empty() && "Begin / End rotation mismatch!");
        currentLayer.CurrentRotation = currentLayer.RotationStack.Last();
        currentLayer.RotationStack.PopBack();
    }

    void PushClipRect(const Rect& clipRect)
    {
        Layer& currentLayer = GetCurrentLayer();

        currentLayer.ClipRectStack.PushBack(currentLayer.CurrentClipRect); 
        currentLayer.CurrentClipRect = currentLayer.CurrentClipRect.Intersect(clipRect); 
    }

    void PopClipRect()
    {
        Layer& currentLayer = GetCurrentLayer();

        HAX_ASSERT(!currentLayer.ClipRectStack.Empty()); 
        currentLayer.CurrentClipRect = currentLayer.ClipRectStack.Last(); 
        currentLayer.ClipRectStack.PopBack();
    }
}