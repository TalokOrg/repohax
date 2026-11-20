#include "../pch.h"

#include "widgets.h"

#ifndef _DEBUG
#include "Icons_Solid_Cut.h"
#else
#include "Icons_Solid.h"
#endif

#include "cursors/horz.h"
#include "cursors/link.h"
#include "cursors/pointer.h"
#include "cursors/unavailable.h"

HFont g_FontSemibold, g_FontBold, g_IconsSolid;

namespace Nui
{
    constexpr i32 kMaxWindows       = 32;
    constexpr i32 kWindowLayer      = 1000;
    constexpr i32 kMaxPopupDepth    = 8;
    constexpr i32 kPopupLayer       = 2500;
    constexpr i32 kPopupLayerStride = 3;
    constexpr i32 kHintLayer        = 2900;
    constexpr i32 kNavLayer         = 3000;

    constexpr usize kHeaderIdSalt = ConstHash(L"$nui_header");
    constexpr usize kCloseIdSalt  = ConstHash(L"$nui_close");
    constexpr usize kMinIdSalt    = ConstHash(L"$nui_min");
    constexpr usize kBodyIdSalt   = ConstHash(L"$nui_body");
    constexpr usize kNavBtnIdSalt = ConstHash(L"$nui_navbtn");
    constexpr usize kAnimIdSalt   = ConstHash(L"$nui_anim");
    constexpr usize kHoverIdSalt  = ConstHash(L"$nui_hover");
    constexpr usize kPopupIdSalt  = ConstHash(L"$nui_popup");
    constexpr usize kHintIdSalt   = ConstHash(L"$nui_hint");

    Theme g_Theme;

    struct ItemFlags
    {
        bool        Disabled;
        WStringView Hint;
    };

    static ItemFlags g_NextItemFlags;

    void SetNextItemEnabled(bool enabled)
    {
        g_NextItemFlags.Disabled = !enabled;
    }

    void SetNextItemHint(WStringView hint)
    {
        g_NextItemFlags.Hint = hint;
    }

    static void ResetNextItemFlags()
    {
        g_NextItemFlags = {};
    }

    struct Win
    {
        usize       Id;
        WStringView Icon;
        Vector2     InitPos;
        f32         Width;
        bool        DefaultOpen;

        bool        Visible;
        bool        Collapsed;
        bool        FirstFrame;
        f32         CollapseAnim;
        f32         ContentH;
        Vector2     Pos;
        Vector2     Size;
    };

    struct DragState
    {
        Vector2 Delta;
    };

    struct ScrubState
    {
        f32  BaseVal;
        f32  BaseX;
        bool Active;
    };

    static Vector<Win>   s_Wins;
    static Vector<usize> s_Order;
    static Vector<usize> s_OpenChain;
    static Vector<Rect>  s_CurRows;
    static Vector<Rect>  s_CurPopups;
    static Vector<Rect>  s_PrevRows;
    static Vector<Rect>  s_PrevPopups;
    static bool          s_WinLayerUsed[kMaxWindows];
    static bool          s_PopupLayerUsed[kMaxPopupDepth];
    static bool          s_NavLayerUsed;
    static bool          s_HintLayerUsed;
    static bool          s_Inited;
    static usize         s_FocusRequest;
    static Win*          s_Current;
    static bool          s_CurrentSkip;
    static i32           s_PopupDepth;
    static usize         s_KeyListener;
    static bool          s_KeyListenerSeen;
    static bool          s_OverlayActive;
    static Rect          s_CurrentFrame;
    static Rect          s_NavRect;
    static bool          s_NavRectValid;

    static Theme MakeDarkTheme()
    {
        Theme t{};

        t.WindowBg          = 0x131314FF;
        t.WindowBorder      = 0x3C3C3CFF;
        t.HeaderBg          = 0xFFFFFF06;
        t.HeaderTitle       = 0xF2F2F3FF;
        t.HeaderIcon        = 0xABABB1FF;
        t.HeaderIconHoverBg = 0x26262AFF;

        t.NavBg             = 0x181818FF;
        t.NavBorder         = 0x3C3C3CFF;
        t.NavSep            = 0x36363AFF;
        t.NavBtnHoverBg     = 0xFFFFFF09;
        t.NavBtnActiveBg    = 0xFFFFFF09;
        t.NavIcon           = 0xABABB1FF;
        t.NavIconActive     = 0xF2F2F3FF;
        t.NavLogo           = 0xFFFFFFFF;
        t.NavTitle          = 0xFFFFFFFF;

        t.Text              = 0xD3D3D3FF;
        t.TextSecond        = 0xABABB1FF;
        t.TextValue         = 0xFFFFFFFF;
        t.TextSection       = 0xABABB1FF;

        t.RowHover          = 0x212121FF;
        t.Line              = 0x36363AFF;
        t.TrackBg           = 0x48484FFF;
        t.TrackFill         = 0xF2F2F3FF;
        t.ToggleCheck       = 0xF2F2F3FF;
        t.RadioBorder       = 0x48484FFF;
        t.RadioActive       = 0xF2F2F3FF;
        t.PopupBg           = 0x1A1A1AFF;
        t.PopupBorder       = 0x3C3C3CFF;
        t.KeyBg             = 0x222226FF;
        t.KeyBorder         = 0x3C3C3CFF;
        t.KeyBgActive       = 0x2C2C31FF;

        t.WindowRounding    = 5_px;
        t.WindowBorderTh    = 1_px;
        t.HeaderH           = 42_px;
        t.HeaderPadX        = 20_px;
        t.HeaderIconSize    = 20_px;
        t.HeaderBtnSize     = 24_px;
        t.HeaderBtnGap      = 4_px;
        t.HeaderBtnPadX     = 12_px;
        t.HeaderFoldScale   = 1.f;
        t.WindowPadBottom   = 10_px;

        t.NavPadX           = 15_px;
        t.NavPadY           = 5_px;
        t.NavGap            = 15_px;
        t.NavItemGap        = 5_px;
        t.NavBtnSize        = 42_px;
        t.NavBtnRounding    = 5_px;
        t.NavLogoW          = 26_px;
        t.NavLogoH          = 15_px;
        t.NavRounding       = 10_px;

        t.RowPadX           = 20_px;
        t.RowPadY           = 10_px;
        t.RowRounding       = 3_px;
        t.RowHoverExtend    = 8_px;
        t.RowIconW          = 20_px;
        t.RowIconSize       = 16_px;
        t.RowIconGap        = 8_px;
        t.HoverAnimSpeed    = 30.f;
        t.CollapseAnimSpeed = 20.f;
        t.PopupRounding     = 5_px;
        t.PopupPadY         = 6_px;
        t.PopupGapX         = 6_px;
        t.PopupScreenMargin = 8_px;
        t.KeyRounding       = 3_px;
        t.KeyPadX           = 8_px;
        t.KeyPadY           = 3_px;

        t.HintMark          = L"(?)";
        t.HintBg            = 0x25292EFF;
        t.HintText          = 0xFFFFFFFF;
        t.HintRounding      = 5_px;
        t.HintPadX          = 8_px;
        t.HintPadY          = 5_px;
        t.HintGapX          = 8_px;
        t.HintGapY          = 2_px;
        t.HintFont          = 12_px;
        t.HintDelay         = 0.3f;

        t.SliderTrackH      = 3_px;
        t.SliderKnobR       = 5_px;

        t.RadioRadius       = 8_px;
        t.RadioDotR         = 3_px;
        t.RadioTh           = 2_px;

        t.FontSmall         = 10_px;
        t.FontNormal        = 13_px;
        t.FontValue         = 13_px;
        t.FontSection       = 10_px;
        t.FontTitle         = 14_px;
        t.FontNavTitle      = 16_px;
        t.FontIcon          = 18_px;
        t.FontKey           = 12_px;

        return t;
    }

    static Theme MakeLightTheme()
    {
        Theme t = MakeDarkTheme();

        t.WindowBg          = 0xFCFCFDFF;
        t.WindowBorder      = 0x00000018;
        t.HeaderBg          = 0x00000007;
        t.HeaderTitle       = 0x5A5F6DFF;
        t.HeaderIcon        = 0x8A909EFF;
        t.HeaderIconHoverBg = 0x0000000D;

        t.NavBg             = 0xF7F8FBFF;
        t.NavBorder         = 0x00000018;
        t.NavSep            = 0x00000012;
        t.NavBtnHoverBg     = 0x0000000A;
        t.NavBtnActiveBg    = 0x00000012;
        t.NavIcon           = 0x8A909EFF;
        t.NavIconActive     = 0x5A5F6DFF;
        t.NavLogo           = 0x5A5F6DFF;
        t.NavTitle          = 0x5A5F6DFF;

        t.Text              = 0x646978FF;
        t.TextSecond        = 0x9197A6FF;
        t.TextValue         = 0x525766FF;
        t.TextSection       = 0x9197A6FF;

        t.RowHover          = 0x00000008;
        t.Line              = 0x00000012;
        t.TrackBg           = 0x0000001A;
        t.TrackFill         = 0x6E7485FF;
        t.ToggleCheck       = 0x6E7485FF;
        t.RadioBorder       = 0x00000033;
        t.RadioActive       = 0x6E7485FF;
        t.PopupBg           = 0xFFFFFFFF;
        t.PopupBorder       = 0x00000018;
        t.KeyBg             = 0x00000008;
        t.KeyBorder         = 0x00000018;
        t.KeyBgActive       = 0x00000014;

        t.HintBg            = 0x646978F2;
        t.HintText          = 0xFFFFFFFF;

        return t;
    }

    static void EnsureWinLayer(i32 index)
    {
        if (index < 0 || index >= kMaxWindows)
            return;
        if (s_WinLayerUsed[index])
            return;

        Gui::CreateLayer(kWindowLayer + index);
        s_WinLayerUsed[index] = true;
    }

    static void EnsureNavLayer()
    {
        if (s_NavLayerUsed)
            return;

        Gui::CreateLayer(L"NuiNav", kNavLayer);
        s_NavLayerUsed = true;
    }

    static void EnsureHintLayer()
    {
        if (s_HintLayerUsed)
            return;

        Gui::CreateLayer(L"NuiHint", kHintLayer);
        s_HintLayerUsed = true;
    }

    static void EnsurePopupLayers(i32 level)
    {
        if (level < 0 || level >= kMaxPopupDepth || s_PopupLayerUsed[level])
            return;

        const i32 fillLayer = kPopupLayer + level * kPopupLayerStride;

        Gui::CreateLayer(fillLayer);
        Gui::CreateLayer(fillLayer + 1);
        Gui::CreateLayer(fillLayer + 2);
        s_PopupLayerUsed[level] = true;
    }

    static Win* FindWin(usize id)
    {
        for (Win& w : s_Wins)
            if (w.Id == id)
                return &w;

        return nullptr;
    }

    static i32 OrderIndex(usize id)
    {
        for (usize i = 0; i < s_Order.Size(); ++i)
            if (s_Order[i] == id)
                return (i32)i;

        return -1;
    }

    static void MoveToFront(usize id)
    {
        i32 idx = OrderIndex(id);
        if (idx < 0 || (usize)idx + 1 == s_Order.Size())
            return;

        for (usize i = (usize)idx; i + 1 < s_Order.Size(); ++i)
            s_Order[i] = s_Order[i + 1];

        s_Order[s_Order.Size() - 1] = id;
    }

    void SetTheme(bool dark)
    {
        g_Theme = dark ? MakeDarkTheme() : MakeLightTheme();
    }

    void Init()
    {
        if (s_Inited)
            return;
        s_Inited = true;

        //g_IconsLight = Font::LoadFromMemory(Icons_Light);
        //g_IconsRegular = Font::LoadFromMemory(Icons_Regular);
        g_IconsSolid = Font::LoadFromMemory(Icons_Solid);
        //g_FontRegular = Font::LoadSystem(L"Segoe UI");
        //g_FontExtraBold = Gui::LoadSystemFont(L"Segoe UI", Gui::FontWeight::ExtraBold);
        g_FontSemibold = Font::LoadSystem(L"Segoe UI", Font::Weight::SemiBold);
        g_FontBold = Font::LoadSystem(L"Segoe UI", Font::Weight::Bold);

        Cursor::SetIcon(CursorType::Arrow, Cursor::LoadIcon(pointer_cur));
        Cursor::SetIcon(CursorType::Hand, Cursor::LoadIcon(link_cur));
        Cursor::SetIcon(CursorType::ResizeEW, Cursor::LoadIcon(horz_cur));
        Cursor::SetIcon(CursorType::NotAllowed, Cursor::LoadIcon(unavailable_cur));

        g_Theme = MakeDarkTheme();

        for (i32 i = 0; i < kMaxWindows; ++i)
            EnsureWinLayer(i);

        for (i32 i = 0; i < kMaxPopupDepth; ++i)
            EnsurePopupLayers(i);

        EnsureNavLayer();
        EnsureHintLayer();
    }

    void RegisterWindow(usize id, WStringView icon, Vector2 initPos, f32 width, bool open)
    {
        HAX_ASSERT(FindWin(id) == nullptr);

        Win w{};
        w.Id           = id;
        w.Icon         = icon;
        w.InitPos      = initPos;
        w.Width        = width;
        w.DefaultOpen  = open;
        w.Visible      = open;
        w.Collapsed    = false;
        w.FirstFrame   = true;
        w.CollapseAnim = 1.f;
        w.ContentH     = 0.f;
        w.Pos          = initPos;
        w.Size         = {};

        s_Wins.PushBack(w);
        s_Order.PushBack(id);
    }

    bool WindowOpen(usize id)
    {
        Win* w = FindWin(id);
        return w != nullptr && w->Visible;
    }

    void SetWindowOpen(usize id, bool open)
    {
        Win* w = FindWin(id);
        if (w == nullptr)
            return;

        w->Visible = open;
        if (open)
            s_FocusRequest = id;
    }

    bool WindowCollapsed(usize id)
    {
        Win* w = FindWin(id);
        return w != nullptr && w->Collapsed;
    }

    void SetWindowCollapsed(usize id, bool collapsed)
    {
        Win* w = FindWin(id);
        if (w == nullptr)
            return;

        w->Collapsed = collapsed;
    }

    void FocusWindow(usize id)
    {
        s_FocusRequest = id;
    }

    void AddWindowsToIni()
    {
        WStringBuilder sb{};
        for (Win& win : s_Wins)
        {
            sb.Clear();
            sb.AppendF(L"%zu_pos", win.Id);
            Ini::AddEntry(L"Windows", sb.CStr(), &win.Pos, Ini::FileWrite_Vector2, Ini::FileRead_Vector2);

            sb.Clear();
            sb.AppendF(L"%zu_visible", win.Id);
            Ini::AddEntry(L"Windows", sb.CStr(), &win.Visible, Ini::FileWrite_Bool, Ini::FileRead_Bool);

            sb.Clear();
            sb.AppendF(L"%zu_collapsed", win.Id);
            Ini::AddEntry(L"Windows", sb.CStr(), &win.Collapsed, Ini::FileWrite_Bool, Ini::FileRead_Bool);
        }
    }

    static bool AnyContains(const Vector<Rect>& rects, const Vector2& p)
    {
        for (const Rect& r : rects)
        {
            if (r.Contains(p))
                return true;
        }

        return false;
    }

    void BeginOverlay()
    {
        HAX_ASSERT(s_Inited);

        if (s_OverlayActive)
        {
            s_KeyListener = 0;
            s_OpenChain.Clear();
        }

        s_OverlayActive = true;
        s_KeyListenerSeen = false;

        for (usize i = 0; i < s_Wins.Size(); ++i)
            EnsureWinLayer((i32)i);

        if (Input::LmbJustPressed())
        {
            const Vector2 mouse = Input::MousePos();

            if (!AnyContains(s_PrevRows, mouse) && !AnyContains(s_PrevPopups, mouse))
                s_OpenChain.Clear();
        }

        if (s_FocusRequest != 0)
        {
            MoveToFront(s_FocusRequest);
            s_FocusRequest = 0;
        }

        if (!Input::LmbJustPressed())
            return;

        Vector2 mouse = Input::MousePos();

        if (s_NavRectValid && s_NavRect.Contains(mouse))
            return;

        for (usize i = s_Order.Size(); i > 0; --i)
        {
            Win* w = FindWin(s_Order[i - 1]);
            if (w == nullptr || !w->Visible || w->FirstFrame)
                continue;

            if (Rect::FromPosSize(w->Pos, w->Size).Contains(mouse))
            {
                MoveToFront(w->Id);
                return;
            }
        }
    }

    void EndOverlay()
    {
        if (!s_KeyListenerSeen)
            s_KeyListener = 0;

        s_OverlayActive = false;

        s_PrevRows = s_CurRows;
        s_PrevPopups = s_CurPopups;
        s_CurRows.Clear();
        s_CurPopups.Clear();
    }

    static f32 RowHoverAnim(usize id, bool hovered)
    {
        f32& anim = Gui::GetState<f32>(id ^ kHoverIdSalt);
        anim += ((hovered ? 1.f : 0.f) - anim) * Clamp(Time::Delta() * g_Theme.HoverAnimSpeed, 0.f, 1.f);
        return anim;
    }

    void NavBar()
    {
        HAX_ASSERT(s_Inited);

        EnsureNavLayer();
        Gui::SwitchLayer(kNavLayer);

        const Theme& t = g_Theme;

        const Vector2 clientSize = Window::ClientArea().GetSize();

        const f32 titleH  = Font::GetLineHeight(g_FontBold, t.FontNavTitle);
        const f32 titleW  = Font::CalcTextSize(g_FontBold, L"TALOK", t.FontNavTitle).X;
        const f32 logoGrpW = t.NavLogoW + t.NavGap + titleW;

        const f32 btnCount = (f32)s_Wins.Size();
        const f32 buttonsW = btnCount > 0.f ? btnCount * t.NavBtnSize + (btnCount - 1.f) * t.NavItemGap : 0.f;

        const f32 sepW = 1_px;

        const f32 barH = t.NavBtnSize + t.NavPadY * 2.f;
        const f32 barW = t.NavPadX * 2.f + logoGrpW + t.NavGap + sepW + t.NavGap + buttonsW;

        Rect bar = Rect::FromPosSize({Round((clientSize.X - barW) * 0.5f), 10_px}, {barW, barH});
        s_NavRect = bar;
        s_NavRectValid = true;

        if (Gui::IsItemVisible(bar))
            Gui::DrawRect(bar, {.BorderColor = t.NavBorder, .BorderTh = 1_px, .FillColor = t.NavBg, .Rounding = t.NavRounding});

        const f32 midY     = bar.GetCenter().Y;
        const f32 contentH = Max(t.NavBtnSize, titleH);

        f32 cursorX = bar.Min.X + t.NavPadX;

        Rect logo = Rect::FromPosSize({cursorX, midY - t.NavLogoH * 0.5f}, {t.NavLogoW, t.NavLogoH});
        if (Gui::IsItemVisible(logo))
            Gui::DrawLogo(logo, t.NavLogo);

        cursorX += t.NavLogoW + t.NavGap;

        if (Gui::IsItemVisible(bar))
            Gui::DrawString(g_FontBold, L"TALOK", {cursorX, midY - titleH * 0.5f}, t.FontNavTitle, {.Color = t.NavTitle});

        cursorX += titleW + t.NavGap;

        const f32 sepPad = (barH - contentH) * 0.5f + 4_px;
        Rect sep = Rect::FromPosSize({cursorX, bar.Min.Y + sepPad}, {sepW, barH - sepPad * 2.f});
        if (Gui::IsItemVisible(sep))
            Gui::DrawRect(sep, {.FillColor = t.NavSep});

        cursorX += sepW + t.NavGap;

        for (Win& w : s_Wins)
        {
            Rect b = Rect::FromPosSize({cursorX, bar.Min.Y + t.NavPadY}, {t.NavBtnSize, t.NavBtnSize});
            usize btnId = w.Id ^ kNavBtnIdSalt;
            auto res = Gui::Interact(btnId, b);

            if (res.Hovered)
                Cursor::SetType(CursorType::Hand);

            if (res.Clicked)
                SetWindowOpen(w.Id, !w.Visible);

            f32 hoverAnim = RowHoverAnim(btnId, res.Hovered);

            if (Gui::IsItemVisible(b))
            {
                if (w.Visible)
                    Gui::DrawRect(b, {.FillColor = t.NavBtnActiveBg, .Rounding = t.NavBtnRounding});
                else if (hoverAnim > 0.002f)
                {
                    Color hoverCol = t.NavBtnHoverBg;
                    hoverCol.A = (u8)(0.5f + (f32)hoverCol.A * hoverAnim);
                    Gui::DrawRect(b, {.FillColor = hoverCol, .Rounding = t.NavBtnRounding});
                }

                Vector2 iconSize = Font::CalcTextSize(g_IconsSolid, w.Icon, t.FontIcon);
                Gui::DrawString(g_IconsSolid, w.Icon, b.GetCenter() - iconSize * 0.5f, t.FontIcon, {.Color = w.Visible ? t.NavIconActive : t.NavIcon});
            }

            cursorX += t.NavBtnSize + t.NavItemGap;
        }

        Gui::RestoreLayer();
    }

    static Rect PlaceRow(f32 height)
    {
        Rect b = Rect::FromPosSize(Gui::GetCursorPos(), {Gui::GetContentRegionAvail().X, height});
        Gui::PlaceItem(b.GetSize());
        return b;
    }

    static void DrawRowHover(const Rect& content, f32 anim)
    {
        if (anim <= 0.002f)
            return;

        const Theme& t = g_Theme;

        Rect bg = content;
        bg.Min.Y += 3_px;
        bg.Max.Y -= 2_px;
        bg.Min.X -= t.RowHoverExtend;
        bg.Max.X += t.RowHoverExtend;

        Color col = t.RowHover;
        col.A = (u8)(0.5f + (f32)col.A * anim);

        Gui::DrawRect(bg, {.FillColor = col, .Rounding = t.RowRounding});
    }

    static void DrawIcon(HFont font, WStringView icon, f32 iconH, const Vector2& inkCenter, Color col)
    {
        const Font::Glyph& glyph = Font::Internal::GetGlyph(font, (u32)icon[0], (u32)iconH);
        const Vector2 ink = {(f32)glyph.W, (f32)glyph.H};
        const Vector2 off = {glyph.OffX, glyph.OffY};

        Gui::DrawString(font, icon, Round(inkCenter - off - ink * 0.5f), iconH, {.Color = col});
    }

    static void PlaceHint(usize id, const Vector2& markPos, WStringView hint)
    {
        const Theme& t = g_Theme;

        const Vector2 markSize = Font::CalcTextSize(g_FontSemibold, t.HintMark, t.FontNormal);
        const Rect mark = Rect::FromPosSize(markPos, markSize);

        if (Gui::IsItemVisible(mark))
            Gui::DrawString(g_FontSemibold, t.HintMark, markPos, t.FontNormal, {.Color = t.TextSecond});

        f32& hold = Gui::GetState<f32>(id ^ kHintIdSalt);

        const bool overMark = mark.Contains(Input::MousePos()) && Gui::GetHoveredItemZOrder() <= Gui::GetCurLayerZOrder();

        if (!overMark)
        {
            hold = 0.f;
            return;
        }

        if (hold >= t.HintDelay)
        {
            EnsureHintLayer();
            Gui::SwitchLayer(kHintLayer);

            const Vector2 pad = {t.HintPadX, t.HintPadY};
            const Vector2 textSize = Font::CalcTextSize(g_FontSemibold, hint, t.HintFont) + pad * 2.f;
            const Vector2 pos = {mark.GetCenter().X - textSize.X * 0.5f, mark.Min.Y - textSize.Y - t.HintGapY};

            Gui::DrawRect(Rect::FromPosSize(pos, textSize), {.FillColor = t.HintBg, .Rounding = t.HintRounding});
            Gui::DrawString(g_FontSemibold, hint, pos + pad, t.HintFont, {.Color = t.HintText});

            Gui::RestoreLayer();
        }

        hold += Time::Delta();
    }

    static bool IsPopupOpen(usize id, i32 level)
    {
        return level >= 0 && level < (i32)s_OpenChain.Size() && s_OpenChain[(usize)level] == id;
    }

    static void TogglePopup(usize id, i32 level)
    {
        const bool wasOpen = IsPopupOpen(id, level);

        while ((i32)s_OpenChain.Size() > level)
            s_OpenChain.PopBack();

        if (!wasOpen)
            s_OpenChain.PushBack(id);
    }

    static void DrawPopup(usize id, const Vector2& pos, f32 width, void(*submenu)())
    {
        const Theme& t = g_Theme;

        const i32 level = s_PopupDepth;
        if (level >= kMaxPopupDepth)
            return;

        EnsurePopupLayers(level);

        const i32 fillLayer    = kPopupLayer + level * kPopupLayerStride;
        const i32 contentLayer = fillLayer + 1;
        const i32 borderLayer  = fillLayer + 2;

        Gui::SwitchLayer(contentLayer);
        s_PopupDepth = level + 1;

        Gui::SetCursorPos(pos);
        Gui::BeginContainer(id, {.W = width, .Clip = true, .FitY = true});
        Gui::BeginVertical(0.f);
        Gui::Dummy({0.f, t.PopupPadY});

        submenu();

        Gui::Dummy({0.f, t.PopupPadY});

        Rect bounds = Gui::GetLayoutBounds();
        bounds.Max.X = Max(bounds.Max.X, bounds.Min.X + width);
        Gui::GetState<Vector2>(id) = bounds.GetSize();

        Gui::EndVertical();
        Gui::EndContainer();

        s_PopupDepth = level;
        Gui::RestoreLayer();

        Gui::SwitchLayer(fillLayer);
        Gui::DrawRect(bounds, {.FillColor = t.PopupBg, .Rounding = t.PopupRounding});
        Gui::RestoreLayer();

        Gui::SwitchLayer(borderLayer);
        Gui::DrawRect(bounds, {.BorderColor = t.PopupBorder, .BorderTh = t.WindowBorderTh, .FillColor = Color::Transparent, .Rounding = t.PopupRounding});
        Gui::RestoreLayer();

        s_CurPopups.PushBack(bounds);
    }

    static f32 FitIconSize(HFont font, WStringView icon, const Vector2& targetInk, f32 baseSize, f32 scale)
    {
        const Font::Glyph& glyph = Font::Internal::GetGlyph(font, (u32)icon[0], (u32)baseSize);

        const f32 glyphMax = (f32)Max(glyph.W, glyph.H);
        const f32 targetMax = Max(targetInk.X, targetInk.Y);

        if (glyphMax <= 0.f || targetMax <= 0.f)
            return baseSize;

        return Max(Round(baseSize * targetMax / glyphMax * scale), 1.f);
    }

    static bool HeaderButton(usize id, HFont font, WStringView icon, f32 iconH, const Vector2& center)
    {
        const Theme& t = g_Theme;

        const Font::Glyph& glyph = Font::Internal::GetGlyph(font, (u32)icon[0], (u32)iconH);
        const Vector2 ink = {(f32)glyph.W, (f32)glyph.H};
        const Vector2 off = {glyph.OffX, glyph.OffY};

        const Vector2 iconPos = Round(center - off - ink * 0.5f);
        const Vector2 btnCenter = iconPos + off + ink * 0.5f;

        const Vector2 btnSize = {t.HeaderBtnSize, t.HeaderBtnSize};
        Rect bounds = Rect::FromPosSize(btnCenter - btnSize * 0.5f, btnSize);

        auto res = Gui::Interact(id, bounds);

        if (res.Hovered)
            Cursor::SetType(CursorType::Hand);

        if (Gui::IsItemVisible(bounds))
        {
            f32 hoverAnim = RowHoverAnim(id, res.Hovered);
            if (hoverAnim > 0.002f)
            {
                Color hoverCol = t.HeaderIconHoverBg;
                hoverCol.A = (u8)(0.5f + (f32)hoverCol.A * hoverAnim);

                Gui::DrawRect(bounds, {.FillColor = hoverCol, .Rounding = t.RowRounding});
            }

            Gui::DrawString(font, icon, iconPos, iconH, {.Color = t.HeaderIcon});
        }

        return res.Clicked;
    }

    void BeginWindow(usize id, f32 width, WStringView title)
    {
        Win* w = FindWin(id);
        HAX_ASSERT(w != nullptr);
        HAX_ASSERT(s_Current == nullptr);

        i32 index = OrderIndex(id);
        HAX_ASSERT(index >= 0 && index < kMaxWindows);

        Gui::SwitchLayer(kWindowLayer + index);

        const Theme& t = g_Theme;
        const usize headerId = id ^ kHeaderIdSalt;
        const usize closeId  = id ^ kCloseIdSalt;
        const usize minId    = id ^ kMinIdSalt;
        const usize bodyId   = id ^ kBodyIdSalt;

        w->Size.X = width;
        const Vector2 winPos = w->Pos; // Фиксируем позицию окна на весь текущий кадр

        s_CurrentSkip = w->FirstFrame || w->Size.Y <= 0.f;

        if (s_CurrentSkip)
            Gui::PushSkipDrawing();
        else
        {
            Rect bounds = Rect::FromPosSize(winPos, w->Size);
            s_CurrentFrame = bounds;

            Gui::DrawRect(bounds, {.FillColor = t.WindowBg, .Rounding = t.WindowRounding + 1_px});
            Gui::Interact(bodyId, bounds);

            const f32 bodyH = Max(w->Size.Y - t.HeaderH, 0.f);
            const f32 headerBottomR = Max(t.WindowRounding - bodyH, 0.f);

            Rect header = Rect::FromPosSize(winPos, {width, t.HeaderH});
            Gui::DrawRect(header, {.FillColor = t.HeaderBg, .Rounding = {t.WindowRounding, t.WindowRounding, headerBottomR, headerBottomR}});

            const f32 titleLine = Font::GetLineHeight(g_FontBold, t.FontTitle);
            Gui::DrawString(g_FontBold, title, {header.Min.X + t.HeaderPadX, header.GetCenter().Y - titleLine * 0.5f}, t.FontTitle, {.Color = t.HeaderTitle});

            auto& drag = Gui::GetState<DragState>(headerId);
            auto headRes = Gui::Interact(headerId, header);

            const f32 btnMidY = header.GetCenter().Y;
            const f32 btnMidX = header.Max.X - t.HeaderBtnPadX - t.HeaderBtnSize * 0.5f;
            const f32 btnStep = t.HeaderBtnSize + t.HeaderBtnGap;
            const f32 iconH   = Round(t.HeaderIconSize);

            const Font::Glyph& crossGlyph = Font::Internal::GetGlyph(g_FontSemibold, (u32)L'\u00D7', (u32)iconH);
            const Vector2 crossInk = {(f32)crossGlyph.W, (f32)crossGlyph.H};
            const WStringView foldIcon = w->Collapsed ? L"\uf078" : L"\uf077";
            const f32 foldH = FitIconSize(g_IconsSolid, foldIcon, crossInk, iconH, t.HeaderFoldScale);

            const bool closeClicked = HeaderButton(closeId, g_FontSemibold, L"\u00D7", iconH, {btnMidX, btnMidY});
            const bool minClicked   = HeaderButton(minId, g_IconsSolid, foldIcon, foldH, {btnMidX - btnStep, btnMidY});

            if (headRes.Active)
            {
                if (Input::LmbJustPressed())
                    drag.Delta = winPos - Input::MousePos();
                else
                    w->Pos = Input::MousePos() + drag.Delta; // Обновляем w->Pos для следующего кадра
            }

            if (closeClicked)
                w->Visible = false;

            if (minClicked)
                w->Collapsed = !w->Collapsed;
        }

        // Используем зафиксированную winPos, чтобы layout совпал с отрисовкой фона
        Gui::SetCursorPos(winPos);
        Gui::BeginContainer(id, {.W = width, .Clip = true, .FitY = true});
        Gui::PushClipRect(Rect::FromPosSize(winPos, {width, Max(w->Size.Y, t.HeaderH)}));
        Gui::BeginVertical(0.f);
        Gui::Dummy({0.f, t.HeaderH});

        s_Current = w;
    }

    void EndWindow()
    {
        HAX_ASSERT(s_Current != nullptr);

        Win* w = s_Current;
        s_Current = nullptr;

        const Theme& t = g_Theme;

        const f32 collapseTarget = w->Collapsed ? 0.f : 1.f;
        w->CollapseAnim += (collapseTarget - w->CollapseAnim) * Clamp(Time::Delta() * t.CollapseAnimSpeed, 0.f, 1.f);

        if (Abs(w->CollapseAnim - collapseTarget) < 0.001f)
            w->CollapseAnim = collapseTarget;

        Gui::Dummy({0.f, t.WindowPadBottom});

        Rect bounds = Gui::GetContainerBounds();
        //w->Pos = bounds.Min;

        if (bounds.GetSize().Y > 0.f)
            w->ContentH = bounds.GetSize().Y;

        const f32 visibleH = w->ContentH > 0.f ? Lerp(t.HeaderH, Max(w->ContentH, t.HeaderH), w->CollapseAnim) : 0.f;
        w->Size = {bounds.GetWidth(), visibleH};

        Gui::PopClipRect();
        Gui::EndVertical();
        Gui::EndContainer();

        if (!s_CurrentSkip)
            Gui::DrawRect(s_CurrentFrame, {.BorderColor = g_Theme.WindowBorder, .BorderTh = g_Theme.WindowBorderTh, .FillColor = Color::Transparent, .Rounding = g_Theme.WindowRounding});

        if (s_CurrentSkip)
            Gui::PopSkipDrawing();

        w->FirstFrame = false;

        Gui::RestoreLayer();
    }

    void SectionLabel(WStringView text)
    {
        const Theme& t = g_Theme;
        const f32 top = 15_px;
        const f32 bottom = 8_px;
        const f32 lineH = Font::GetLineHeight(g_FontSemibold, t.FontSection);

        Rect b = PlaceRow(top + lineH + bottom);
        if (!Gui::IsItemVisible(b))
            return;

        Gui::DrawString(g_FontSemibold, text, {b.Min.X + t.RowPadX, b.Min.Y + top}, t.FontSection, {.Color = t.TextSection});
    }

    void Separator()
    {
        const Theme& t = g_Theme;
        const f32 top = 10_px;
        const f32 bottom = 2_px;

        Rect b = PlaceRow(top + 1_px + bottom);
        if (!Gui::IsItemVisible(b))
            return;

        Rect line = Rect::FromPosSize({b.Min.X + t.RowPadX, b.Min.Y + top}, {b.GetWidth() - t.RowPadX * 2.f, 1_px});
        Gui::DrawRect(line, {.FillColor = t.Line});
    }

    bool Toggle(usize id, WStringView text, bool& value)
    {
        const bool disabled = g_NextItemFlags.Disabled;
        const WStringView hint = g_NextItemFlags.Hint;
        ResetNextItemFlags();

        const Theme& t = g_Theme;
        const f32 lineH = Font::GetLineHeight(g_FontSemibold, t.FontNormal);

        Rect b = PlaceRow(t.RowPadY + lineH + t.RowPadY + 1_px);
        if (!Gui::IsItemVisible(b))
            return false;

        Rect inner = b;
        inner.Min.X += t.RowPadX;
        inner.Max.X -= t.RowPadX;

        auto res = Gui::Interact(id, inner);

        if (res.Hovered)
            Cursor::SetType(disabled ? CursorType::NotAllowed : CursorType::Hand);

        if (res.Clicked && !disabled)
            value = !value;

        DrawRowHover(inner, RowHoverAnim(id, res.Hovered && !disabled));

        Vector2 hintPos = Gui::DrawString(g_FontSemibold, text, {inner.Min.X, inner.GetCenter().Y - lineH * 0.5f}, t.FontNormal, {.Color = t.Text});
        hintPos.X += t.HintGapX;

        if (!hint.Empty())
            PlaceHint(id, hintPos, hint);

        f32& anim = Gui::GetState<f32>(id ^ kAnimIdSalt);
        anim += ((value ? 1.f : 0.f) - anim) * Clamp(Time::Delta() * 32.f, 0.f, 1.f);

        if (anim > 0.002f)
        {
            const f32 iconH = lineH;
            const Vector2 iconSize = Font::CalcTextSize(g_IconsSolid, L"\uf00c", iconH);

            Color col = t.ToggleCheck;
            col.A = (u8)(0.5f + (f32)col.A * anim);

            Vector2 iconPos = { inner.Max.X - iconSize.X, inner.GetCenter().Y - iconSize.Y * 0.5f + 1_px };
            Gui::DrawString(g_IconsSolid, L"\uf00c", iconPos, iconH, {.Color = col});
        }

        return res.Clicked && !disabled;
    }

    bool Hotkey(usize id, WStringView text, KeyCode& key)
    {
        const bool disabled = g_NextItemFlags.Disabled;
        const WStringView hint = g_NextItemFlags.Hint;
        ResetNextItemFlags();

        const Theme& t = g_Theme;
        const f32 lineH = Font::GetLineHeight(g_FontSemibold, t.FontNormal);

        Rect b = PlaceRow(t.RowPadY + lineH + t.RowPadY + 1_px);
        if (!Gui::IsItemVisible(b))
            return false;

        Rect inner = b;
        inner.Min.X += t.RowPadX;
        inner.Max.X -= t.RowPadX;

        auto res = Gui::Interact(id, inner);

        if (res.Hovered)
            Cursor::SetType(disabled ? CursorType::NotAllowed : CursorType::Hand);

        if (res.Clicked && !disabled)
            s_KeyListener = s_KeyListener == id ? 0 : id;

        if (disabled && s_KeyListener == id)
            s_KeyListener = 0;

        if (s_KeyListener == id)
            s_KeyListenerSeen = true;

        bool changed = false;

        if (s_KeyListener == id)
        {
            const Vector<KeyCode>& pressedKeys = Input::JustPressedKeys();

            if (pressedKeys.Size() > 0)
            {
                const KeyCode pressed = pressedKeys.Last();
                key = pressed == KeyCode::Escape ? KeyCode::None : pressed;

                s_KeyListener = 0;
                changed = true;
            }
        }

        const bool listening = s_KeyListener == id;

        DrawRowHover(inner, RowHoverAnim(id, res.Hovered || listening));

        Vector2 hintPos = Gui::DrawString(g_FontSemibold, text, {inner.Min.X, inner.GetCenter().Y - lineH * 0.5f}, t.FontNormal, {.Color = t.Text});
        hintPos.X += t.HintGapX;

        if (!hint.Empty())
            PlaceHint(id, hintPos, hint);

        const WStringView keyName = listening ? WStringView(L"...") : (key == KeyCode::None ? WStringView(L"\u2014") : Input::KeyName(key));
        const Vector2 textSize = Font::CalcTextSize(g_FontSemibold, keyName, t.FontKey);
        const Vector2 keySize = textSize + Vector2(t.KeyPadX, t.KeyPadY) * 2.f;
        Rect keyB = Rect::FromPosSize({inner.Max.X - keySize.X, inner.GetCenter().Y - keySize.Y * 0.5f}, keySize);

        Gui::DrawRect(keyB, {.BorderColor = t.KeyBorder, .BorderTh = t.WindowBorderTh, .FillColor = listening ? t.KeyBgActive : t.KeyBg, .Rounding = t.KeyRounding});
        Gui::DrawString(g_FontSemibold, keyName, {keyB.GetCenter().X - textSize.X * 0.5f, keyB.GetCenter().Y - textSize.Y * 0.5f}, t.FontKey, {.Color = listening ? t.Text : t.TextSecond});

        return changed;
    }

    bool IsKeyJustDown(usize id, KeyCode key)
    {
        return key != KeyCode::None && (s_KeyListener == 0 || s_KeyListener == id) && Input::KeyJustDown(key);
    }

    bool ExpandButton(usize id, WStringView text, f32 subWidth, void(*submenu)())
    {
        HAX_ASSERT(submenu != nullptr);

        const bool disabled = g_NextItemFlags.Disabled;
        const WStringView hint = g_NextItemFlags.Hint;
        ResetNextItemFlags();

        const Theme& t = g_Theme;
        const f32 lineH = Font::GetLineHeight(g_FontSemibold, t.FontNormal);

        Rect b = PlaceRow(t.RowPadY + lineH + t.RowPadY + 1_px);
        if (!Gui::IsItemVisible(b))
            return false;

        Rect inner = b;
        inner.Min.X += t.RowPadX;
        inner.Max.X -= t.RowPadX;

        auto res = Gui::Interact(id, inner);

        if (res.Hovered)
            Cursor::SetType(disabled ? CursorType::NotAllowed : CursorType::Hand);

        const i32 level = s_PopupDepth;

        if (res.Clicked && !disabled)
            TogglePopup(id, level);

        const bool open = !disabled && IsPopupOpen(id, level);

        s_CurRows.PushBack(inner);

        DrawRowHover(inner, RowHoverAnim(id, (res.Hovered || open) && !disabled));

        Vector2 hintPos = Gui::DrawString(g_FontSemibold, text, {inner.Min.X, inner.GetCenter().Y - lineH * 0.5f}, t.FontNormal, {.Color = t.Text});
        hintPos.X += t.HintGapX;

        if (!hint.Empty())
            PlaceHint(id, hintPos, hint);

        const f32 arrowH = 12_px;
        const Vector2 arrowSize = Font::GetGlyphSize(g_IconsSolid, L'\uf054', arrowH);
        DrawIcon(g_IconsSolid, L"\uf054", arrowH, {inner.Max.X - arrowSize.X * 0.5f, inner.GetCenter().Y}, t.TextSecond);

        if (open)
        {
            const usize popupId = id ^ kPopupIdSalt;

            const Vector2 clientSize = Window::ClientArea().GetSize();
            const Vector2 popupSize = Gui::GetState<Vector2>(popupId);
            const f32 margin = t.PopupScreenMargin;

            const f32 minX = margin;
            const f32 maxX = Max(minX, clientSize.X - margin - subWidth);

            f32 popupX = inner.Max.X + t.PopupGapX;
            if (popupX > maxX)
                popupX = inner.Min.X - t.PopupGapX - subWidth;

            const f32 minY = margin;
            const f32 maxY = Max(minY, clientSize.Y - margin - popupSize.Y);

            const f32 popupY = Clamp(inner.Min.Y - t.PopupPadY, minY, maxY);

            DrawPopup(popupId, {Clamp(popupX, minX, maxX), popupY}, subWidth, submenu);
        }

        return open;
    }

    void Scrubber(usize id, WStringView label, WStringView value, f32& val, f32 lo, f32 hi, f32 sens)
    {
        const bool disabled = g_NextItemFlags.Disabled;
        const WStringView hint = g_NextItemFlags.Hint;
        ResetNextItemFlags();

        const Theme& t = g_Theme;
        const f32 lineH = Font::GetLineHeight(g_FontSemibold, t.FontNormal);

        Rect b = PlaceRow(t.RowPadY + lineH + t.RowPadY + 1_px);
        if (!Gui::IsItemVisible(b))
            return;

        Rect inner = b;
        inner.Min.X += t.RowPadX;
        inner.Max.X -= t.RowPadX;

        auto& st = Gui::GetState<ScrubState>(id);
        auto res = Gui::Interact(id, inner);

        if (res.Hovered)
            Cursor::SetType(disabled ? CursorType::NotAllowed : CursorType::ResizeEW);

        DrawRowHover(inner, RowHoverAnim(id, res.Hovered && !disabled));

        if (res.Active && !disabled)
        {
            Cursor::SetType(CursorType::ResizeEW);

            if (!st.Active)
            {
                st.Active = true;
                st.BaseVal = val;
                st.BaseX = Input::MousePos().X;
            }

            val = Clamp(st.BaseVal + (Input::MousePos().X - st.BaseX) * sens, lo, hi);
        }
        else
            st.Active = false;

        Vector2 hintPos = Gui::DrawString(g_FontSemibold, label, {inner.Min.X, inner.GetCenter().Y - lineH * 0.5f}, t.FontNormal, {.Color = t.Text});
        hintPos.X += t.HintGapX;

        if (!hint.Empty())
            PlaceHint(id, hintPos, hint);

        Vector2 valueSize = Font::CalcTextSize(g_FontSemibold, value, t.FontValue);
        Gui::DrawString(g_FontSemibold, value, {inner.Max.X - valueSize.X, inner.GetCenter().Y - valueSize.Y * 0.5f}, t.FontValue, {.Color = t.TextValue});
    }

    void Slider(usize id, WStringView label, WStringView value, f32& val, f32 min, f32 max)
    {
        const bool disabled = g_NextItemFlags.Disabled;
        const WStringView hint = g_NextItemFlags.Hint;
        ResetNextItemFlags();

        const Theme& t = g_Theme;
        const f32 lineH = Font::GetLineHeight(g_FontSemibold, t.FontNormal);
        const f32 headerH = Max(lineH, t.FontValue);
        const f32 top = t.RowPadY;
        const f32 gap = 10_px;
        const f32 bottom = 15_px;

        Rect b = PlaceRow(top + headerH + gap + t.SliderKnobR * 2.f + bottom);
        if (!Gui::IsItemVisible(b))
            return;

        Rect header = Rect::FromPosSize({b.Min.X + t.RowPadX, b.Min.Y + top}, {b.GetWidth() - t.RowPadX * 2.f, headerH});

        Vector2 hintPos = Gui::DrawString(g_FontSemibold, label, header.Min, t.FontNormal, {.Color = t.Text});
        hintPos.X += t.HintGapX;

        Vector2 valueSize = Font::CalcTextSize(g_FontSemibold, value, t.FontValue);
        Gui::DrawString(g_FontSemibold, value, {header.Max.X - valueSize.X, header.GetCenter().Y - valueSize.Y * 0.5f}, t.FontValue, {.Color = t.TextValue});

        Rect trackArea = Rect::FromPosSize({b.Min.X + t.RowPadX, header.Max.Y + gap + t.SliderKnobR - t.SliderTrackH / 2.f}, {b.GetWidth() - t.RowPadX * 2.f, t.SliderTrackH});
        Rect track = Rect::FromPosSize({trackArea.Min.X, trackArea.GetCenter().Y - t.SliderTrackH * 0.5f}, {trackArea.GetWidth(), t.SliderTrackH});
        Rect hitArea = Rect::FromMinMax({track.Min.X - 3_px, track.Min.Y - 6_px}, {track.Max.X + 3_px, track.Max.Y + 6_px});

        auto res = Gui::Interact(id, hitArea);
        if (res.Hovered)
            Cursor::SetType(disabled ? CursorType::NotAllowed : CursorType::Hand);

        if (res.Active && !disabled)
        {
            Cursor::SetType(CursorType::ResizeEW);
            f32 ratio = Clamp((Input::MousePos().X - track.Min.X) / Max(track.GetWidth(), 1.f), 0.f, 1.f);
            val = Lerp(min, max, ratio);
        }

        if (!hint.Empty())
            PlaceHint(id, hintPos, hint);

        Gui::DrawRect(track, {.FillColor = t.TrackBg, .Rounding = t.SliderTrackH * 0.5f});

        f32 ratio = Clamp((val - min) / Max(max - min, 0.0001f), 0.f, 1.f);
        f32 fillW = track.GetWidth() * ratio;

        if (fillW > 0.f)
            Gui::DrawRect(Rect::FromPosSize(track.Min, {fillW, track.GetHeight()}), {.FillColor = t.TrackFill, .Rounding = t.SliderTrackH * 0.5f});

        Vector2 knobC = { Clamp(track.Min.X + fillW, track.Min.X, track.Max.X), track.GetCenter().Y };
        Gui::DrawCircle(knobC, t.SliderKnobR, {.FillColor = t.TrackFill});
    }

    bool Selectable(usize id, WStringView text, WStringView rightText)
    {
        const bool disabled = g_NextItemFlags.Disabled;
        const WStringView hint = g_NextItemFlags.Hint;
        ResetNextItemFlags();

        const Theme& t = g_Theme;
        const f32 lineH = Font::GetLineHeight(g_FontSemibold, t.FontNormal);

        Rect b = PlaceRow(t.RowPadY + lineH + t.RowPadY + 1_px);
        if (!Gui::IsItemVisible(b))
            return false;

        Rect inner = b;
        inner.Min.X += t.RowPadX;
        inner.Max.X -= t.RowPadX;

        auto res = Gui::Interact(id, inner);

        if (res.Hovered)
            Cursor::SetType(disabled ? CursorType::NotAllowed : CursorType::Hand);

        DrawRowHover(inner, RowHoverAnim(id, res.Hovered && !disabled));

        Vector2 hintPos = Gui::DrawString(g_FontSemibold, text, {inner.Min.X, inner.GetCenter().Y - lineH * 0.5f}, t.FontNormal, {.Color = t.TextValue});
        hintPos.X += t.HintGapX;

        if (!hint.Empty())
            PlaceHint(id, hintPos, hint);

        Vector2 rightSize = Font::CalcTextSize(g_FontSemibold, rightText, t.FontValue);
        Gui::DrawString(g_FontSemibold, rightText, {inner.Max.X - rightSize.X, inner.GetCenter().Y - rightSize.Y * 0.5f}, t.FontValue, {.Color = t.TextValue});

        return res.Clicked && !disabled;
    }

    bool Button2(usize id, WStringView icon, WStringView text, WStringView rightText)
    {
        const bool disabled = g_NextItemFlags.Disabled;
        const WStringView hint = g_NextItemFlags.Hint;
        ResetNextItemFlags();

        const Theme& t = g_Theme;
        const f32 lineH = Font::GetLineHeight(g_FontSemibold, t.FontNormal);

        Rect b = PlaceRow(t.RowPadY + lineH + t.RowPadY + 1_px);
        if (!Gui::IsItemVisible(b))
            return false;

        Rect inner = b;
        inner.Min.X += t.RowPadX;
        inner.Max.X -= t.RowPadX;

        auto res = Gui::Interact(id, inner);

        if (res.Hovered)
            Cursor::SetType(disabled ? CursorType::NotAllowed : CursorType::Hand);

        DrawRowHover(inner, RowHoverAnim(id, res.Hovered && !disabled));

        f32 textX = inner.Min.X;

        if (!icon.Empty())
        {
            DrawIcon(g_IconsSolid, icon, t.RowIconSize, {textX + t.RowIconW * 0.5f, inner.GetCenter().Y}, t.TextSecond);
            textX += t.RowIconW + t.RowIconGap;
        }

        Vector2 hintPos = Gui::DrawString(g_FontSemibold, text, {textX, inner.GetCenter().Y - lineH * 0.5f}, t.FontNormal, {.Color = t.Text});
        hintPos.X += t.HintGapX;

        if (!hint.Empty())
            PlaceHint(id, hintPos, hint);

        Vector2 rightSize = Font::CalcTextSize(g_FontSemibold, rightText, t.FontValue);
        Gui::DrawString(g_FontSemibold, rightText, {inner.Max.X - rightSize.X, inner.GetCenter().Y - rightSize.Y * 0.5f}, t.FontValue, {.Color = t.TextSecond});

        return res.Clicked && !disabled;
    }

    bool Button(usize id, WStringView text)
    {
        const bool disabled = g_NextItemFlags.Disabled;
        const WStringView hint = g_NextItemFlags.Hint;
        ResetNextItemFlags();

        const Theme& t = g_Theme;
        const f32 lineH = Font::GetLineHeight(g_FontSemibold, t.FontNormal);

        Rect b = PlaceRow(t.RowPadY + lineH + t.RowPadY + 1_px);
        if (!Gui::IsItemVisible(b))
            return false;

        Rect inner = b;
        inner.Min.X += t.RowPadX;
        inner.Max.X -= t.RowPadX;

        auto res = Gui::Interact(id, inner);

        if (res.Hovered)
            Cursor::SetType(disabled ? CursorType::NotAllowed : CursorType::Hand);

        DrawRowHover(inner, RowHoverAnim(id, res.Hovered && !disabled));

        Vector2 hintPos = Gui::DrawString(g_FontSemibold, text, {inner.Min.X, inner.GetCenter().Y - lineH * 0.5f}, t.FontNormal, {.Color = t.Text});
        hintPos.X += t.HintGapX;

        if (!hint.Empty())
            PlaceHint(id, hintPos, hint);

        return res.Clicked && !disabled;
    }

    bool RadioButton(usize id, WStringView icon, WStringView text, bool selected)
    {
        const bool disabled = g_NextItemFlags.Disabled;
        const WStringView hint = g_NextItemFlags.Hint;
        ResetNextItemFlags();

        const Theme& t = g_Theme;
        const f32 lineH = Font::GetLineHeight(g_FontSemibold, t.FontNormal);

        Rect b = PlaceRow(t.RowPadY + lineH + t.RowPadY + 1_px);
        if (!Gui::IsItemVisible(b))
            return false;

        Rect inner = b;
        inner.Min.X += t.RowPadX;
        inner.Max.X -= t.RowPadX;

        auto res = Gui::Interact(id, inner);

        if (res.Hovered)
            Cursor::SetType(disabled ? CursorType::NotAllowed : CursorType::Hand);

        DrawRowHover(inner, RowHoverAnim(id, res.Hovered && !disabled));

        f32 textX = inner.Min.X;

        if (!icon.Empty())
        {
            DrawIcon(g_IconsSolid, icon, t.RowIconSize, {textX + t.RowIconW * 0.5f, inner.GetCenter().Y}, t.TextSecond);
            textX += t.RowIconW + t.RowIconGap;
        }

        Vector2 hintPos = Gui::DrawString(g_FontSemibold, text, {textX, inner.GetCenter().Y - lineH * 0.5f}, t.FontNormal, {.Color = t.Text});
        hintPos.X += t.HintGapX;

        if (!hint.Empty())
            PlaceHint(id, hintPos, hint);

        const Vector2 markCenter = {inner.Max.X - t.RadioRadius, inner.GetCenter().Y};

        Gui::DrawCircle(markCenter, t.RadioRadius, {.BorderColor = selected ? t.RadioActive : t.RadioBorder, .BorderTh = t.RadioTh, .FillColor = Color::Transparent});

        if (selected)
            Gui::DrawCircle(markCenter, t.RadioDotR, {.FillColor = t.RadioActive});

        return res.Clicked && !disabled;
    }
}
