#pragma once

namespace Nui
{
    struct Theme
    {
        Color WindowBg;
        Color WindowBorder;
        Color HeaderBg;
        Color HeaderTitle;
        Color HeaderIcon;
        Color HeaderIconHoverBg;

        Color NavBg;
        Color NavBorder;
        Color NavSep;
        Color NavBtnHoverBg;
        Color NavBtnActiveBg;
        Color NavIcon;
        Color NavIconActive;
        Color NavLogo;
        Color NavTitle;

        Color Text;
        Color TextSecond;
        Color TextValue;
        Color TextSection;

        Color RowHover;
        Color Line;
        Color TrackBg;
        Color TrackFill;
        Color ToggleCheck;
        Color RadioBorder;
        Color RadioActive;
        Color PopupBg;
        Color PopupBorder;
        Color KeyBg;
        Color KeyBorder;
        Color KeyBgActive;

        f32 WindowRounding;
        f32 WindowBorderTh;
        f32 HeaderH;
        f32 HeaderPadX;
        f32 HeaderIconSize;
        f32 HeaderBtnSize;
        f32 HeaderBtnGap;
        f32 HeaderBtnPadX;
        f32 HeaderFoldScale;
        f32 WindowPadBottom;

        f32 NavPadX;
        f32 NavPadY;
        f32 NavGap;
        f32 NavItemGap;
        f32 NavBtnSize;
        f32 NavBtnRounding;
        f32 NavLogoW;
        f32 NavLogoH;
        f32 NavRounding;

        f32 RowPadX;
        f32 RowPadY;
        f32 RowRounding;
        f32 RowHoverExtend;
        f32 RowIconW;
        f32 RowIconSize;
        f32 RowIconGap;
        f32 HoverAnimSpeed;
        f32 CollapseAnimSpeed;
        f32 PopupRounding;
        f32 PopupPadY;
        f32 PopupGapX;
        f32 PopupScreenMargin;
        f32 KeyRounding;
        f32 KeyPadX;
        f32 KeyPadY;

        WStringView HintMark;
        Color HintBg;
        Color HintText;
        f32 HintRounding;
        f32 HintPadX;
        f32 HintPadY;
        f32 HintGapX;
        f32 HintGapY;
        f32 HintFont;
        f32 HintDelay;

        f32 SliderTrackH;
        f32 SliderKnobR;

        f32 RadioRadius;
        f32 RadioDotR;
        f32 RadioTh;

        f32 FontSmall;
        f32 FontNormal;
        f32 FontValue;
        f32 FontSection;
        f32 FontTitle;
        f32 FontNavTitle;
        f32 FontIcon;
        f32 FontKey;
    };

    extern Theme g_Theme;

    void SetNextItemEnabled(bool enabled);
    void SetNextItemHint(WStringView hint);

    void Init();
    void BeginOverlay();
    void EndOverlay();
    void SetTheme(bool dark);

    void RegisterWindow(usize id, WStringView icon, Vector2 initPos, f32 width, bool open = true);
    bool WindowOpen(usize id);
    void SetWindowOpen(usize id, bool open);
    bool WindowCollapsed(usize id);
    void SetWindowCollapsed(usize id, bool collapsed);
    void FocusWindow(usize id);
    void AddWindowsToIni();

    void NavBar();

    void BeginWindow(usize id, f32 width, WStringView title);
    void EndWindow();

    void SectionLabel(WStringView text);
    void Separator();
    bool Toggle(usize id, WStringView text, bool& value);
    bool Hotkey(usize id, WStringView text, KeyCode& key);
    bool IsKeyJustDown(usize id, KeyCode key);
    bool ExpandButton(usize id, WStringView text, f32 subWidth, void(*submenu)());
    void Scrubber(usize id, WStringView label, WStringView value, f32& val, f32 lo, f32 hi, f32 sens = 0.05f);
    void Slider(usize id, WStringView label, WStringView value, f32& val, f32 min, f32 max);
    bool Selectable(usize id, WStringView text, WStringView rightText);
    bool Button2(usize id, WStringView icon, WStringView text, WStringView rightText);
    bool Button(usize id, WStringView text);
    bool RadioButton(usize id, WStringView icon, WStringView text, bool selected);
}

void DrawMenu();
