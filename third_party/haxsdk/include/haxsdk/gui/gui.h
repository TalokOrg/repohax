#pragma once

#include "../math.h"
#include "../core/color.h"
#include "../core/window.h"
#include "../core/font.h"
#include "../core/texture.h"
#include "../templates/map.h"

namespace Gui
{
    namespace Internal
    {
        void Init();
        void BeginFrame();
        void UpdateInteraction();
        void EndFrame();
        void Shutdown();
    }

    // #region Canvas

    struct RectParams
    {
        Color BorderColor = Color::Transparent;
        f32 BorderTh = 0.f;
        Color FillColor;
        Vector4 Rounding;
    };

    struct EllipseParams
    {
        Color BorderColor;
        f32 BorderTh;
        Color FillColor;
    };

    struct TriangleParams
    {
        Color BorderColor;
        f32 BorderTh;
        Color FillColor;
    };

    struct LineParams
    {
        Color FillColor = Color::Black;
        f32 Th = 1_px;
    };

    struct ImageParams
    {
        Color BgColor = Color::White;
        f32 R = 0.f;
        Vector2 UVmin = {};
        Vector2 UVmax = { 1.f, 1.f };
    };

    struct GlyphParams
    {
        Color Color = Color::Black;
        f32 Spacing = 1.f;
    };

    using CircleParams = EllipseParams;
    using TextParams = GlyphParams;

    void SetGlobalAlpha(f32 v);
    void DrawRect(Vector2 a, Vector2 b, const RectParams& params = {});
    inline void DrawRect(const Rect& rect, const RectParams& params = {}) { DrawRect(rect.Min, rect.Max, params); }
    void DrawEllipse(Vector2 c, Vector2 r, const EllipseParams& params = {});
    void DrawCircle(Vector2 c, f32 r, const CircleParams& params = {});
    void DrawTriangle(Vector2 a, Vector2 b, Vector2 c, const TriangleParams& params = {});
    void DrawLine(Vector2 a, Vector2 b, const LineParams& params = {});
    void DrawTexture(HTexture tex, Vector2 a, Vector2 b, const ImageParams& params = {});
    //void DrawTexture(void* view, Vector2 a, Vector2 b, const ImageParams& params = {});
    Vector2 DrawString(HFont font, WStringView text, Vector2 pos, f32 size, const TextParams& params = {});
    void DrawLogo(Vector2 a, Vector2 b, Color col);
    inline void DrawLogo(const Rect& ab, Color col) { DrawLogo(ab.Min, ab.Max, col); }

    // #endregion

    // #region Container
    struct ScrollStyle
    {
        f32           TrackWidth      = 20_px;
        f32           ThumbPadding    = 5_px;
        Color           TrackCol        = 0x404040FF;
        Color           ThumbCol        = 0xECECECFF;
        Color           ThumbHovCol     = 0x696969FF;
        Color           ThumbActiveCol  = 0x828282FF;
    };

    struct ContainerParams
    {
        f32           W = 0.f;
        f32           H = 0.f;

        bool            Clip            : 1 = false;
        bool            ScrollX         : 1 = false;
        bool            ScrollY         : 1 = false;
        bool            ScrollVisible   : 1 = true;
        bool            FitX            : 1 = false;
        bool            FitY            : 1 = false;

        ScrollStyle     Style = {};
    };

    void                BeginContainer(usize id = 0, const ContainerParams& params = {});
    void                EndContainer();
    Rect                GetContainerBounds();

    Vector2             GetContentRegionAvail();
    void                ScrollYTo(f32 posY);
    // #endregion

    // #region Items
    struct InterRes
    {
        bool            Active;
        bool            Clicked;
        bool            Focused;
        bool            Hovered;
        bool            Pressed;
    };

    InterRes            Interact(usize id, const Rect& bounds);
    bool                IsItemHovered(usize id);
    bool                IsItemFocused(usize id);
    bool                IsItemActive(usize id);
    bool                IsItemClicked(usize id);
    bool                IsItemPressed(usize id);
    bool                IsItemPressedRepeat(usize id, f32 delay = 0.5f, f32 interval = 0.033f);
    bool                IsItemVisible(const Rect& bounds);
    int                 GetHoveredItemZOrder();
    usize              GetHoveredItemId();
    // #endregion

    // #region Layout
    void                BeginVertical(f32 spacing = 0.f);
    void                EndVertical();
    void                BeginHorizontal(f32 spacing = 0.f);
    void                EndHorizontal();
    void                PlaceItem(const Vector2& size);
    void                Space(f32 pixels);
    inline void         Dummy(const Vector2& size) { PlaceItem(size); }
    Vector2             GetCursorPos();
    Rect                GetLastPlacedItem();
    void                SetCursorPos(const Vector2& pos);
    void                VerticalLine(f32 th, const Color& color, f32 size = 0.f);
    void                HorizontalLine(f32 th, const Color& color, f32 size = 0.f);
    Rect                GetLayoutBounds();
    f32               GetLayoutSpacing();
    void                ResetCursor();
    // #endregion

    // #region Layer
    void                CreateLayer(WStringView name, int zOrder);
    void                CreateLayer(int zOrder);
    void                SwitchLayer(WStringView name);
    void                SwitchLayer(int zOrder);
    void                RestoreLayer();
    int                 GetCurLayerZOrder();
    void                PushSkipDrawing();
    void                PopSkipDrawing(u32 count = 1);
    bool                IsDrawingSkipped();
    void                BeginRotation(f32 angleRad);
    void                EndRotation();
    void                PushClipRect(const Rect& clipRect);
    void                PopClipRect();
    // #endregion

    // #region State
    struct IStatePool
    {
        virtual         ~IStatePool() = default;
    };

    template <TriCo T>
    struct StatePool : IStatePool
    {
        Map<usize, T>  m_Map;
    };

    IStatePool**        GetStatePool(usize typeId);
    void                AddStatePool(usize typeId, IStatePool* pool);

    template <typename T>
    inline T& GetState(usize id) 
    {
        constexpr usize typeId = GetTypeId<T>();

        StatePool<T>* pool = nullptr;

        if (IStatePool** ppPool = GetStatePool(typeId))
            pool = (StatePool<T>*)*ppPool;
        else
        {
            pool = new StatePool<T>();
            AddStatePool(typeId, pool);
        }

        return pool->m_Map.FindOrAdd(id);
    }
    // #endregion

    struct StringEditParams 
    { 
        Color           CaretColor      = Color::Black; 
        WStringView     Hint            = {}; 
        Color           HintColor       = 0x969fafff; 
        Color           TextColor       = Color::Black; 
    };

    bool StringEdit(usize id, HFont font, wchar_t* buf, usize bufSize, f32 textSize, const Rect& bounds, const StringEditParams& params = {});
}