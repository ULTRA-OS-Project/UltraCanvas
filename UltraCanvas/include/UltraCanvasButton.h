// include/UltraCanvasButton.h
// Interactive button component with styling options
// Version: 2.19.0 - SetIconScale: the icon larger for the moment, without a new layout
// Version: 2.18.1 - PrimaryStyle / DangerStyle / SuccessStyle under a dark theme: a disabled button is the
//                  panel with faint ink, not a near-white block louder than the active one
// Version: 2.18.0 - SetFocusOnClick: a button the Tab key still reaches, but that a click leaves the
//                  keyboard where it was (a file manager's toolbar, whose list keeps Ctrl+V)
// Version: 2.17.0 - SetToggleOnRelease: a toggle that changes when the press ends over it, not
//                  when it begins (a taskbar button, which a drag must not switch)
// Version: 2.16.0 - PrimaryStyle / SecondaryStyle: the theme's accent, not the fixed blue
// Version: 2.15.0 - a one-character label ("+", a check mark) is centred on its ink (DrawTextCentredOnInk)
// Version: 2.14.0 - the two- and one-colour SetColors / SetTextColors derive the other states for the look
//                  (a dark theme's disabled button sinks toward the ground, not to light grey); a font
//                  size or family set by hand (SetFontSize, SetFont) survives a theme change
// Version: 2.13.1 - a width grown while a layout pass measured the button asks for one more pass,
//                  so a row sized to its content takes the grown width too
// Version: 2.13.0 - FromTheme sets the interface font at the body size; a SetStyle by hand stops the following;
//                  a new button that follows by default takes the theme in its constructor
// Version: 2.12.0 - ButtonStyle::wrap / SetWrap: the text on several lines (a tile's name under its icon)
// Version: 2.11.0 - GetIconImage: the icon the button shows, for a menu entry standing in for it
// Version: 2.10.2 - that layout is an UltraCanvasTextLayoutCache, the label's pattern too
// Version: 2.10.1 - the shortened text's layout is kept from draw to draw and rebuilt when its inputs change
// Version: 2.10.0 - ButtonStyle::ellipsize / SetEllipsize: a text that does not fit shortened in the middle or at the start
// Version: 2.9.0 - ButtonVariant (Standard, Ghost, Primary, Selected): FromTheme maps the
//                 theme onto a button's part; SetThemeVariant on the element
// Version: 2.8.0 - ButtonStyle::FromTheme, ApplyTheme
// Version: 2.7.1 - GetIconWidth / GetIconHeight
// Version: 2.7.0 - onDoubleClick
// Version: 2.6.0
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasUIElement.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasTextLayoutCache.h"
#include "UltraCanvasEvent.h"
#include <string>
#include <functional>
#include <memory>
#include <vector>

namespace UltraCanvas {

// ===== FORWARD DECLARATIONS =====
    class UltraCanvasButton;

// ===== ICON POSITION =====
    enum class ButtonIconPosition {
        Left,       // Icon on the left of text
        Right,      // Icon on the right of text
        Top,        // Icon above text
        Bottom,     // Icon below text
        Center      // Icon only (no text displayed when Center)
    };

// ===== SECONDARY ICON POSITION =====
    enum class ButtonSecondaryIconPosition {
        Left,       // Icon on the left of secondary text
        Right       // Icon on the right of secondary text
    };

// ===== SPLIT BUTTON STYLE =====
    // A button's part in the window, which FromTheme maps the theme onto:
    // Standard - the raised surface with the control border (a text button);
    // Ghost - no fill at rest, the hover and pressed fills (an icon button in
    // a bar); Primary - the accent fill with text on it (the one main
    // action); Selected - a ghost button in its on state (the active tool, a
    // toggle that is on): the soft accent fill with the accent for its ink
    enum class ButtonVariant { Standard, Ghost, Primary, Selected };

    struct SplitButtonStyle {
        // Enable split button mode
        bool enabled = false;

        // Split orientation (true = horizontal, false = vertical)
        bool horizontal = true;

        // Section proportions (0.0 to 1.0)
        double primaryRatio = 0.75f;

        // Secondary section text
        std::string secondaryText;

        // Secondary section icon (new feature)
        std::shared_ptr<UCImage> secondaryIcon;
        ButtonSecondaryIconPosition secondaryIconPosition = ButtonSecondaryIconPosition::Left;
        int secondaryIconWidth = 16;
        int secondaryIconHeight = 16;
        int secondaryIconSpacing = 4;  // Space between secondary icon and text

        // Colors for secondary section
        Color secondaryBackgroundColor = Color(240, 240, 240, 255);
        Color secondaryTextColor = Color(128, 128, 128, 255);
        Color secondaryHoverColor = Color(230, 230, 230, 255);
        Color secondaryPressedColor = Color(200, 200, 200, 255);

        // Icon colors for secondary section
        Color secondaryNormalIconColor = Colors::White;  // White = no tinting
        Color secondaryHoverIconColor = Colors::White;
        Color secondaryPressedIconColor = Colors::White;
        Color secondaryDisabledIconColor = Color(255, 255, 255, 128);

        // Separator styling
        bool showSeparator = true;
        Color separatorColor = Color(200, 200, 200, 255);
        float separatorWidth = 1.0f;
    };

// ===== BUTTON STYLE =====
    struct ButtonStyle {
        // Colors for different states
        Color normalColor = Colors::ButtonFace;
        Color hoverColor = Colors::SelectionHover;
        Color pressedColor = Color(204, 228, 247, 255);
        Color disabledColor = Colors::ControlDisabled;
        Color focusedColor = Color(80, 80, 80, 255);

        Color normalTextColor = Colors::TextDefault;
        Color hoverTextColor = Colors::TextDefault;
        Color pressedTextColor = Colors::TextDefault;
        Color disabledTextColor = Colors::TextDisabled;

        Color borderColor = Colors::ButtonShadow;
        float borderWidth = 1.0f;

        // Text styling
        FontStyle fontStyle;

        std::string fontFamily;
        float fontSize = 12.0f;
        FontWeight fontWeight = FontWeight::Normal;
        TextAlignment textAlign = TextAlignment::Center;
        // How a text that does not fit is shortened: from the right (the
        // default), from the left, or in the middle - a path's first and
        // last parts stay readable then.
        EllipsizeMode ellipsize = EllipsizeMode::EllipsizeEnd;
        // Word wrap: the text breaks onto as many lines as its area holds,
        // from the area's top, and the last line that fits ends in "…" when
        // more is left (an application's name under its icon on a tile).
        // WrapNone (the default) keeps it on one line.
        TextWrap wrap = TextWrap::WrapNone;

        int iconSpacing = 4;  // Space between icon and text
        float cornerRadius = 3.0f;

        bool useIconAsMask = false;
        // Explicit tint applied when the icon is drawn as a mask. Transparent
        // (the default) means "follow the current text color" so the icon tracks
        // the button state; set an opaque color to override that.
        Color iconMaskColor = Colors::Transparent;

        // Optional vertical background gradient, drawn over the state background
        // (top = stop position 0.0, bottom = stop position 1.0). Used for state
        // indicators such as the "unsaved" marker on a save button. Leave empty
        // to disable.
        std::vector<GradientStop> backgroundGradient;

        // Effects
        bool hasShadow = false;
        Color shadowColor = Color(0, 0, 0, 64);
        Point2Df shadowOffset = Point2Di(0, 0);

        // The theme's roles, by the button's variant - Standard: the raised
        // surface at rest, the hover and pressed fills, ink, the control
        // border, the focus ring; Ghost: no fill at rest, the hover and
        // pressed fills ("button.ghost-hover", "button.ghost-pressed" where
        // a theme names them), ink; Primary: the accent, its hover, text on
        // it ("button.primary", "button.primary-hover", "button.on-primary");
        // Selected: the soft accent fill, the accent for the ink
        // ("button.selected", "button.on-selected") - over a base's own
        // shape (sizes, fonts, flags), or a default one
        static ButtonStyle FromTheme(const UltraCanvasTheme& theme, const ButtonStyle& base,
                                     ButtonVariant variant = ButtonVariant::Standard);
        static ButtonStyle FromTheme(const UltraCanvasTheme& theme) { return FromTheme(theme, ButtonStyle()); }
        static ButtonStyle FromTheme() { return FromTheme(UltraCanvasTheme::Current()); }
        // Split button style
        SplitButtonStyle splitStyle;
    };

// ===== MAIN BUTTON CLASS =====
    class UltraCanvasButton : public UltraCanvasUIElement {
    private:
        std::string text;
        // Byte offset in `text` of the underlined mnemonic character, -1 = none.
        int mnemonicIndex = -1;
        std::shared_ptr<UCImage> icon;
        ButtonStyle style;
        ButtonVariant themeVariant = ButtonVariant::Standard;
        // A size / family set by SetFontSize or SetFont: ApplyTheme keeps them
        bool fontSizeByHand = false;
        bool fontFamilyByHand = false;
        ButtonIconPosition iconPosition = ButtonIconPosition::Left;

        // Icon properties
        int iconWidth = 24;
        float iconScale = 1.0f;          // SetIconScale
        float iconScaleLargest = 1.0f;
        int iconHeight = 24;

        // State
        bool canToggled = false;
        bool toggleOnRelease = false;
        bool toggleArmed = false;   // pressed, toggling when the release comes over it
        bool pressedByKey = false;  // Space or Return went down on it: its release clicks
        bool canAcceptFocus = true;
        bool focusOnClick = true;   // a press takes the keyboard (SetFocusOnClick)
        // Grow-to-fit: the width the caller gave the button, and the width
        // it was grown to (or -1 when it is at its given width).
        bool growToFitText = true;
        float declaredWidth = -1.f;
        float grownWidth = -1.f;
        float fitMinWidth = -1.f;   // the min-width the fit set, -1 when none
        float relayoutForMinWidth = -1.f;   // the minimum a relayout was last asked for
        // The width grew while a layout pass measured the button - after
        // its parent had read the width it was given - so the next frame asks
        // for one more pass, which reads the grown width from the start.
        bool grewDuringLayout = false;

        // Cached layout calculations
        Rect2Df iconRect;
        Rect2Df textRect;
        // The text layout a middle- or start-shortened text is drawn with,
        // kept from draw to draw and rebuilt only when what it was built
        // from changes (UltraCanvasTextLayoutCache, as the label keeps its
        // own). Built on the first draw that needs it; a button shortened at
        // the end has none.
        UltraCanvasTextLayoutCache shortenedLayout;   // also the one-character label's (centred on its ink)
        Rect2Df secondaryTextRect;  // For split button secondary section
        Rect2Df secondaryIconRect;  // For split button secondary icon (new)
        Rect2Df primarySectionRect;  // Primary section bounds
        Rect2Df secondarySectionRect;  // Secondary section bounds

    public:
        // ===== CONSTRUCTOR =====
        // The label defaults to none. It used to be "Button", which an
        // icon-only button left out of its arguments then carried: laid out
        // as icon + text, its icon sat at the left padding instead of in the
        // middle.
        UltraCanvasButton(const std::string& identifier,
                          float x, float y, float w, float h,
                          const std::string& buttonText = "");

        UltraCanvasButton(const std::string& identifier,
                          float w, float h,
                          const std::string& buttonText = "")
            : UltraCanvasButton(identifier, -1, -1, w, h, buttonText) {};

        UltraCanvasButton(const std::string& identifier, const std::string& buttonText)
            : UltraCanvasButton(identifier, -1, -1, -1, -1, buttonText) {};

        void SetCanToggled(bool tgl) {
            canToggled = tgl;
        }
        // Whether a press latches (a toggle button) rather than clicking on
        // release. A host that interrupts a press - a toolbar starting a drag
        // to reorder its items - resets the pressed look of a plain button and
        // leaves a toggle's state alone.
        bool CanToggle() const { return canToggled; }
        // A toggle that changes - and calls onToggle - when the press ends
        // over it, as a plain button clicks, instead of as it begins. What a
        // taskbar's window button wants: the window it brings up comes after
        // the release, which stays with the bar, and a press that becomes a
        // drag (a toolbar reordering its items takes the release) or ends
        // off the button changes nothing.
        void SetToggleOnRelease(bool onRelease) {
            toggleOnRelease = onRelease;
            toggleArmed = false;
        }
        bool TogglesOnRelease() const { return toggleOnRelease; }
        // ===== SPLIT BUTTON METHODS =====
        void SetSplitEnabled(bool enabled);
        void SetSplitRatio(float primaryRatio = 0.75f);
        void SetSplitHorizontal(bool horizontal);
        void SetSplitSecondaryText(const std::string& secondaryText);

        // New methods for secondary icon support
        void SetSplitSecondaryIcon(const std::string& iconPath,
                                   ButtonSecondaryIconPosition position = ButtonSecondaryIconPosition::Left);
        void SetSplitSecondaryIconSize(int width, int height);
        void SetSplitSecondaryIconSpacing(int spacing);
        void SetSplitSecondaryIconPosition(ButtonSecondaryIconPosition position);
        void SetSplitSecondaryIconColors(const Color& normal, const Color& hover,
                                         const Color& pressed, const Color& disabled);

        void SetSplitColors(const Color& secBg, const Color& secText,
                            const Color& secHover, const Color& secPressed);
        void SetSplitSeparator(bool show, const Color& color, float width);
        SplitButtonStyle& GetSplitStyle() { return style.splitStyle; }
        bool IsSplitButton() const { return style.splitStyle.enabled; }

        // Check if secondary icon exists
        bool HasSecondaryIcon() const {
            return style.splitStyle.enabled && style.splitStyle.secondaryIcon != nullptr;
        }
        // ===== TEXT & ICON METHODS =====
        void SetText(const std::string& buttonText);
        std::string GetText() const { return text; }

        // A button with text never comes out narrower than its text: a fixed
        // width given in the constructor or SetSize() is the least it takes,
        // and it grows when the text (a translation, a larger font) needs
        // more. On by default; turn it off for a button that must keep its
        // width and may cut its text. Buttons without text are not affected.
        void SetGrowToFitText(bool grow);
        bool GetGrowToFitText() const { return growToFitText; }

        // ===== ACCESSIBILITY =====
        // A push button, or a toggle button with its pressed state. Named by
        // SetAccessibleName(), else its text, else - an icon button - its
        // tooltip. A screen reader's "press" clicks it as a mouse would.
        AccessibleRole GetAccessibleRole() const override { return AccessibleRole::Button; }
        std::string GetAccessibleName() const override;
        std::string GetAccessibleDescription() const override;
        AccessibleToggleState GetAccessibleToggleState() const override;
        std::string GetAccessibleActionName() const override { return canToggled ? "toggle" : "press"; }
        bool DoAccessibleAction() override;

        // ===== MNEMONIC (ACCELERATOR) SUPPORT =====
        // A mnemonic marks one character of the label as the key that activates
        // the button; it is drawn underlined so the shortcut is visible. The
        // button itself does not listen for the key — the owner (a dialog, a
        // menu) matches GetMnemonicChar() and calls the click handler.
        // SetText() clears any mnemonic, so set the text first.
        void SetMnemonicIndex(int index);          // byte index into the text, -1 = none
        int GetMnemonicIndex() const { return mnemonicIndex; }
        // Underline the first occurrence of `letter` (case-insensitive).
        // Returns false and leaves the button unchanged when it is not present.
        bool SetMnemonicChar(char letter);
        // Uppercased mnemonic letter, or 0 when the button has none.
        char GetMnemonicChar() const;
        bool HasMnemonic() const;
        void SetIcon(const std::string& iconPath);
        // Set the icon from an already-decoded, in-memory image (e.g. built with
        // UCImage::LoadFromMemory) instead of loading it from a file path.
        void SetIcon(std::shared_ptr<UCImage> image);
        void SetIconPosition(ButtonIconPosition position);
        void SetIconSize(int width, int height);
        // Draws the icon `scale` times its size (SetIconSize), which stays
        // what the layout goes by: for an icon that grows and shrinks in an
        // animation - a dock's, under the pointer - many times a second. In
        // between, the icon is one picture made for `largest` and drawn
        // smaller, rather than one made for every size on the way; at 1 it
        // is the icon made for its own size, as sharp as ever.
        void SetIconScale(float scale, float largest = 1.0f);
        float GetIconScale() const { return iconScale; }
        int GetIconWidth() const { return iconWidth; }
        int GetIconHeight() const { return iconHeight; }
        void SetUseIconAsMask(bool useAsMask);
        void SetIconMaskColor(const Color& c);
        bool HasIcon() const { return icon != nullptr; }
        // The icon the button shows, null without one: a toolbar's overflow
        // menu draws the entry that stands in for the button with it.
        std::shared_ptr<UCImage> GetIconImage() const { return icon; }

        // ===== STYLING METHODS =====
        // The forms with fewer colours derive the others for the look in
        // force (UltraCanvasTheme::Current()): under a light theme a pressed
        // face is darkened and a disabled face or text lightened; under a
        // dark one a hovered or pressed face is a little lighter and a
        // disabled face or text sinks halfway into the theme's ground, so a
        // disabled button reads as quieter, not as a light grey block.
        void SetColors(const Color& normal, const Color& hover,
                       const Color& pressed, const Color& disabled);
        void SetColors(const Color& normal, const Color& hover);
        void SetColors(const Color& normal);
        void SetTextColors(const Color& normal, const Color& hover,
                           const Color& pressed, const Color& disabled);
        void SetTextColors(const Color& normal, const Color& hover);
        void SetTextColors(const Color& normal);
        void SetBorder(float width, const Color& color);
        // A font set here is the button's own: ApplyTheme keeps it (the
        // family and the size with SetFont, the size with SetFontSize) while
        // the colours follow the theme. SetStyle replaces all of it.
        void SetFont(const std::string& family, float size,
                     FontWeight weight = FontWeight::Normal);
        void SetFontSize(float size);
        void SetTextAlign(TextAlignment align);
        void SetEllipsize(EllipsizeMode mode);   // ButtonStyle::ellipsize
        void SetWrap(TextWrap wrap);             // ButtonStyle::wrap
        void SetIconSpacing(int spacing);
        void SetCornerRadius(float radius);
        void SetShadow(bool enabled, const Color& color = Color(0, 0, 0, 64),
                       const Point2Di& offset = Point2Di(1, 1));
        void SetStyle(const ButtonStyle& newStyle);
        ButtonStyle& GetStyle() { return style; }

        void SetOnClick(std::function<void()> onClick_) {
            onClick = onClick_;
        };

        // ===== CALLBACKS =====
        std::function<void()> onClick;
        std::function<void()> onPress;      // When button is pressed down
        std::function<void()> onRelease;    // When button is released
        std::function<void(bool isPressed)> onToggle;      // When button is pressed down
        // A left double-click. Set, it takes the double-click instead of the
        // second press it otherwise counts as (the first click has already
        // pressed, clicked or toggled the button): a list row that selects on
        // a click and renames or opens on a double-click.
        std::function<void()> onDoubleClick;
        std::function<void()> onSecondaryClick;  // For secondary section click
        // Right (secondary) mouse button pressed over the button; args are window-relative
        // coordinates, suitable for popping up a context menu there.
        std::function<void(int windowX, int windowY)> onContextMenu;
        // The pointer comes over the button / goes off it. A toggle button
        // that is on reports it too; a push button held down does not.
        std::function<void()> onHoverEnter;
        std::function<void()> onHoverLeave;

        // ===== OVERRIDES =====
        void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;

        // CSS layout: publish the button's preferred content-box size from its
        // text/icon/split content, and place the internal sub-rects in Arrange.
        // The engine owns finalBounds; the button no longer resizes itself.
        Size2Df MeasureOwnContent(std::optional<float> definiteContentWidth,
                                  const CSSLayout::LayoutContext& ctx) override;
        void ComputeIntrinsicSizes(const CSSLayout::LayoutContext& ctx) override;
        void Arrange(const Rect2Df& finalRect, const CSSLayout::LayoutContext& ctx) override;

        bool OnEvent(const UCEvent& event) override;
        // ButtonStyle::FromTheme for the button's variant; a font size or
        // family set by hand (SetFontSize, SetFont) is kept, the colours follow
        void ApplyTheme(const UltraCanvasTheme& theme) override;
        // The button's part in the window for the theme (Standard unless
        // set); a following button re-styles at once, so an active tool
        // switches between Ghost and Selected with this alone
        void SetThemeVariant(ButtonVariant variant) {
            themeVariant = variant;
            ApplyThemeIfFollowing();
        }
        ButtonVariant GetThemeVariant() const { return themeVariant; }
        bool AcceptsFocus() const override { return canAcceptFocus; }
        void SetAcceptsFocus(bool accept) { canAcceptFocus = accept; }
        // Whether a press with the mouse gives the button the keyboard (on by
        // default). Off, the button still takes it from Tab, and Space / Enter
        // still click it then, but a click leaves the focus where it was - a
        // toolbar beside a list, whose shortcuts (Ctrl+V) have to keep
        // reaching the list after the toolbar's Copy or Back was clicked.
        void SetFocusOnClick(bool on) { focusOnClick = on; }
        bool GetFocusOnClick() const { return focusOnClick; }

    protected:
        // ===== LAYOUT HELPERS =====
        // Content-box size (text + primary icon + split secondary section),
        // excluding padding/border. Used by MeasureOwnContent/ComputeIntrinsicSizes.
        Size2Df MeasureContentSize(IRenderContext* rc) const;
        // Widens a fixed-width button to its text (see SetGrowToFitText), or
        // returns it to its given width; true when the width changed.
        bool FitWidthToText(IRenderContext* rc);
        void CalculateLayout();
        void CalculateSplitLayout();
        bool IsPointInPrimarySection(int x, int y) const;
        bool IsPointInSecondarySection(int x, int y) const;

        // ===== RENDERING HELPERS =====
        void DrawIcon(IRenderContext* ctx);
        void DrawSecondaryIcon(IRenderContext* ctx);  // New method
        void DrawText(IRenderContext* ctx);
        // Markup form of the label with the mnemonic character wrapped in <u>.
        // Only used when a mnemonic is set; plain labels keep the literal path.
        std::string BuildMnemonicMarkup() const;
        void DrawSplitButton(IRenderContext* ctx);
        void GetCurrentColors(Color& bgColor, Color& textColor) const;
        void GetSplitColors(Color& primaryBg, Color& primaryText, Color& secondaryBg, Color& secondaryText);
        void GetSecondaryIconColor(Color& iconColor) const;  // New method
        void Click(const UCEvent& event);  // Helper for click handling
    };

// ===== FACTORY FUNCTIONS =====
    inline std::shared_ptr<UltraCanvasButton> CreateButton(
            const std::string& identifier, float x, float y, float w, float h,
            const std::string& text = "") {
        return std::make_shared<UltraCanvasButton>(identifier, x, y, w, h, text);
    }

    inline std::shared_ptr<UltraCanvasButton> CreateIconButton(
            const std::string& identifier, float x, float y, float w, float h,
            const std::string& iconPath, const std::string& text = "") {
        auto button = CreateButton(identifier, x, y, w, h, text);
        button->SetIcon(iconPath);
        return button;
    }

// ===== BUTTON BUILDER (FLUENT INTERFACE) =====
    class ButtonBuilder {
    private:
        std::shared_ptr<UltraCanvasButton> button;

    public:
        ButtonBuilder(const std::string& identifier = "Button") {
            button = std::make_shared<UltraCanvasButton>(identifier, "");
        }

        ButtonBuilder& SetPosition(float x, float y) {
            button->layoutItem.SetPositionInsets({CSSLayout::Dimension::Px(y),
                                          CSSLayout::Dimension::Auto(),
                                          CSSLayout::Dimension::Auto(),
                                          CSSLayout::Dimension::Px(x)});
            button->layoutItem.SetPositionType(CSSLayout::PositionType::AbsoluteUI);
            return *this;
        }

        ButtonBuilder& SetText(const std::string& text) {
            button->SetText(text);
            return *this;
        }

        ButtonBuilder& SetSplitEnabled(bool enable = true) {
            button->SetSplitEnabled(enable);
            return *this;
        }

        ButtonBuilder& SetSplitSecondaryText(const std::string& text) {
            button->SetSplitSecondaryText(text);
            return *this;
        }

        ButtonBuilder& SetSplitSecondaryIcon(const std::string& icon) {
            button->SetSplitSecondaryIcon(icon);
            return *this;
        }

        ButtonBuilder& SetSplitRatio(float ratio) {
            button->SetSplitRatio(ratio);
            return *this;
        }

        ButtonBuilder& SetSplitColors(const Color& secBg, const Color& secText,
                                      const Color& secHover, const Color& secPressed) {
            button->SetSplitColors(secBg, secText, secHover, secPressed);
            return *this;
        }

        ButtonBuilder& OnSecondaryClick(std::function<void()> callback) {
            button->onSecondaryClick = callback;
            return *this;
        }

        ButtonBuilder& SetIcon(const std::string& iconPath) {
            button->SetIcon(iconPath);
            return *this;
        }

        ButtonBuilder& SetIconPosition(ButtonIconPosition position) {
            button->SetIconPosition(position);
            return *this;
        }

        ButtonBuilder& SetIconSize(int width, int height) {
            button->SetIconSize(width, height);
            return *this;
        }

        ButtonBuilder& SetSplitIconSize(int width, int height) {
            button->SetSplitSecondaryIconSize(width, height);
            return *this;
        }

        ButtonBuilder& SetStyle(const ButtonStyle& style) {
            button->SetStyle(style);
            return *this;
        }
        ButtonBuilder& SetFont(const std::string& family, float size, FontWeight weight = FontWeight::Normal) {
            button->SetFont(family, size, weight);
            return *this;
        }

        ButtonBuilder& SetPadding(int padding) {
            button->SetPadding(padding/2, padding, padding/2, padding);
            return *this;
        }
        ButtonBuilder& SetIconSpacing(int spacing) {
            button->SetIconSpacing(spacing);
            return *this;
        }
        ButtonBuilder& SetCornerRadius(float radius) {
            button->SetCornerRadius(radius);
            return *this;
        }

        ButtonBuilder& SetShadow(bool enabled = true) {
            button->SetShadow(enabled);
            return *this;
        }

        ButtonBuilder& SetTooltip(const std::string& tooltip) {
            button->SetTooltip(tooltip);
            return *this;
        }

        ButtonBuilder& OnClick(std::function<void()> callback) {
            button->onClick = callback;
            return *this;
        }

        ButtonBuilder& OnHover(std::function<void()> enter, std::function<void()> leave = nullptr) {
            button->onHoverEnter = enter;
            if (leave) button->onHoverLeave = leave;
            return *this;
        }

        ButtonBuilder& SetSize(float w, float h) {
            button->SetElementSize({w,h});
            return *this;
        }

        std::shared_ptr<UltraCanvasButton> Build() {
            return button;
        }
    };

// ===== PREDEFINED STYLES =====
    namespace ButtonStyles {
        inline ButtonStyle Default() {
            return ButtonStyle();
        }

        // The stock colours a preset with a coloured face keeps are a light
        // window's: its disabled face, a light grey, is the loudest thing on a
        // dark one. There the disabled state and the frame are the theme's, as
        // FromTheme has them.
        inline void FitDarkTheme(ButtonStyle& style) {
            const UltraCanvasTheme& theme = UltraCanvasTheme::Current();
            if (!theme.dark) return;
            style.disabledColor = theme.roles.panel;
            style.disabledTextColor = theme.roles.inkFaint;
            style.borderColor = theme.roles.lineStrong;
        }

        inline ButtonStyle PrimaryStyle() {
            // the accent of the theme in force, the text that reads on it
            const ThemeRoles& r = UltraCanvasTheme::Current().roles;
            ButtonStyle style;
            style.normalColor = r.accent;
            style.hoverColor = r.accentHover;
            style.pressedColor = Color(static_cast<uint8_t>(r.accentHover.r * 0.8), static_cast<uint8_t>(r.accentHover.g * 0.8),
                                       static_cast<uint8_t>(r.accentHover.b * 0.8), 255);
            style.normalTextColor = r.onAccent;
            style.hoverTextColor = r.onAccent;
            style.pressedTextColor = r.onAccent;
            style.fontWeight = FontWeight::Normal;
            FitDarkTheme(style);
            return style;
        }

        inline ButtonStyle SecondaryStyle() {
            ButtonStyle style;
            style.normalColor = Colors::ButtonFace;
            style.borderWidth = 2.0f;
            style.borderColor = UltraCanvasTheme::Current().roles.accent;
            style.hoverColor = Color(240, 240, 250, 255);
            return style;
        }

        inline ButtonStyle DangerStyle() {
            ButtonStyle style;
            style.normalColor = Color(220, 53, 69, 255);
            style.hoverColor = Color(200, 35, 51, 255);
            style.pressedColor = Color(180, 20, 36, 255);
            style.normalTextColor = Colors::White;
            style.hoverTextColor = Colors::White;
            style.pressedTextColor = Colors::White;
            FitDarkTheme(style);
            return style;
        }

        inline ButtonStyle SuccessStyle() {
            ButtonStyle style;
            style.normalColor = Color(40, 167, 69, 255);
            style.hoverColor = Color(34, 142, 59, 255);
            style.pressedColor = Color(28, 117, 49, 255);
            style.normalTextColor = Colors::White;
            style.hoverTextColor = Colors::White;
            style.pressedTextColor = Colors::White;
            FitDarkTheme(style);
            return style;
        }

        inline ButtonStyle FlatStyle() {
            ButtonStyle style;
            style.normalColor = Colors::Transparent;
            style.hoverColor = Color(240, 240, 240, 128);
            style.pressedColor = Color(220, 220, 220, 180);
            style.borderWidth = 0.0f;
            style.hasShadow = false;
            return style;
        }

        inline ButtonStyle SplitButtonStyle() {
            ButtonStyle style;
            style.splitStyle.enabled = true;
            style.splitStyle.showSeparator = true;
            style.splitStyle.primaryRatio = 0.75f;
            return style;
        }

        inline ButtonStyle BadgeButtonStyle() {
            ButtonStyle style;
            style.splitStyle.enabled = true;
            style.splitStyle.showSeparator = false;
            style.splitStyle.primaryRatio = 0.8f;
            style.splitStyle.secondaryBackgroundColor = Color(255, 100, 100, 255);
            style.splitStyle.secondaryTextColor = Colors::White;
            style.splitStyle.secondaryHoverColor = Colors::LightGray;
            style.splitStyle.secondaryPressedColor = Colors::Gray;
            style.cornerRadius = 5.0f;
            return style;
        }

        inline ButtonStyle CounterButtonStyle() {
            ButtonStyle style;
            style.splitStyle.enabled = true;
            style.splitStyle.primaryRatio = 0.70f;
            style.splitStyle.secondaryBackgroundColor = Color(100, 150, 255, 255);
            style.splitStyle.secondaryTextColor = Colors::White;
            style.splitStyle.secondaryHoverColor = Colors::LightGray;
            style.splitStyle.secondaryPressedColor = Colors::Gray;
            style.splitStyle.separatorColor = Colors::White;
            style.splitStyle.separatorWidth = 2.0f;
            return style;
        }
    }

} // namespace UltraCanvas