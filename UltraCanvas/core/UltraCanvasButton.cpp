// core/UltraCanvasButton.cpp
// Interactive button component implementation with secondary icon support
// Version: 2.19.0 - SetIconScale
// Version: 2.18.1 - Super+Space, Ctrl+Return and the like are no press of the button: a keyboard layout
//                  switched with Super+Space clicked whichever button had the focus
// Version: 2.18.0 - a wrapped text's height is that of all its lines when the button is given no height
// Version: 2.17.0 - SetToggleOnRelease: the toggle changes on a release over the button
// Version: 2.16.0 - Selected: the ink as the label where the accent does not read on the soft fill
// Version: 2.15.1 - the one-character centring is the shared DrawTextCentredOnInk
// Version: 2.15.0 - a one-character label ("+", "x", a check mark) is centred on its ink, across and down:
//                  centred on its line box, a "+" sat 2.5 px low in a round 48 px button
// Version: 2.14.0 - SetColors / SetTextColors with fewer than four colours derive the others for the look:
//                  under a dark theme the disabled face and text sink toward the ground instead of
//                  turning light grey; a font size or family set by hand survives ApplyTheme
// Version: 2.13.1 - a width grown during a layout pass asks for one more pass at the next frame:
//                  the parent read the given width before the button measured its text
// Version: 2.13.0 - ButtonStyle::wrap: the text wrapped onto the lines its area holds, from the top
// Version: 2.12.4 - a split button's two captions are centred on their capitals, not their line box
// Version: 2.12.3 - SetText fits the width to the new text at once, so a parent
//                  breaking a row into lines reads the new width
// Version: 2.12.2 - that layout is an UltraCanvasTextLayoutCache
// Version: 2.12.1 - that layout is kept from draw to draw and rebuilt only when its inputs change
// Version: 2.12.0 - ButtonStyle::ellipsize: a text shortened in the middle or at the start goes through a layout
// Version: 2.11.1 - OnEvent's switch says the events it ignores (default; -Wswitch)
// Version: 2.11.0 - FromTheme by ButtonVariant
// Version: 2.10.0 - ButtonStyle::FromTheme
// Version: 2.9.1 - SetTextAlign is honoured: DrawText aligns as style.textAlign says
// Version: 2.9.0 - onDoubleClick takes a left double-click instead of a second press
// Version: 2.8.0 - icons are drawn on whole pixels (SnapToPixelGrid): an icon
//                  centred half a pixel off was resampled and blurred
// Version: 2.7.0
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework

#include "UltraCanvasButton.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasImage.h"
#include "CSSLayout/LayoutUtils.h"
#include <algorithm>
#include <cmath>
#include <cctype>

namespace UltraCanvas {
    namespace {
        // An icon drawn off the pixel grid is resampled across pixel
        // boundaries and every edge in it blurs - a 22 px icon centred in
        // an odd-width button sat half a pixel off, its 1-2 px lines and
        // dashes smeared over two rows. The rectangle's corner is moved onto
        // the nearest whole pixel of the surface; its size is kept.
        Rect2Df SnapToPixelGrid(IRenderContext* ctx, const Rect2Df& r) {
            const Point2Dd device = ctx->UserToDevice(Point2Dd(r.x, r.y));
            const Point2Dd snapped = ctx->DeviceToUser(Point2Dd(std::round(device.x), std::round(device.y)));
            return Rect2Df(static_cast<float>(snapped.x), static_cast<float>(snapped.y), r.width, r.height);
        }

        // The states SetColors / SetTextColors derive from fewer colours, for
        // the look in force. A light look darkens a pressed face and lightens
        // a disabled one (as always); under a dark theme lightening turns a
        // dark face into a light grey block, so there a pressed face is a
        // little lighter, a hovered one too, and a disabled face or text sinks
        // halfway into the window's ground.
        bool DarkLook() { return UltraCanvasTheme::Current().dark; }
        Color SunkIntoGround(const Color& c, float amount) {
            return c.Blend(UltraCanvasTheme::Current().roles.ground, amount).WithAlpha(c.a);
        }
    }


// ===== CONSTRUCTOR =====
    UltraCanvasButton::UltraCanvasButton(const std::string& identifier,
                                         float x, float y, float w, float h,
                                         const std::string& buttonText)
            : UltraCanvasUIElement(identifier, x, y, w, h), text(buttonText) {
        SetMouseCursor(UCMouseCursor::Hand);
        SetPadding(4,8,4,8);
        ApplyThemeIfFollowing();
    }

// ===== SPLIT BUTTON METHODS =====
    void UltraCanvasButton::SetSplitEnabled(bool enabled) {
        style.splitStyle.enabled = enabled;
        InvalidateLayout();
        RequestRedraw();
    }

    void UltraCanvasButton::SetSplitRatio(float primaryRatio) {
        style.splitStyle.primaryRatio = primaryRatio;
        InvalidateLayout();
        RequestRedraw();
    }

    void UltraCanvasButton::SetSplitHorizontal(bool horizontal) {
        style.splitStyle.horizontal = horizontal;
        InvalidateLayout();
        RequestRedraw();
    }

    void UltraCanvasButton::SetSplitSecondaryText(const std::string& secondaryText) {
        style.splitStyle.secondaryText = secondaryText;
        InvalidateLayout();
        RequestRedraw();
    }

    void UltraCanvasButton::SetSplitSecondaryIcon(const std::string& iconPath,
                                                  ButtonSecondaryIconPosition position) {
        style.splitStyle.secondaryIcon = UCImage::Get(iconPath);
        style.splitStyle.secondaryIconPosition = position;
        InvalidateLayout();
        RequestRedraw();
    }

    void UltraCanvasButton::SetSplitSecondaryIconSize(int width, int height) {
        style.splitStyle.secondaryIconWidth = width;
        style.splitStyle.secondaryIconHeight = height;
        InvalidateLayout();
        RequestRedraw();
    }

    void UltraCanvasButton::SetSplitSecondaryIconSpacing(int spacing) {
        style.splitStyle.secondaryIconSpacing = spacing;
        InvalidateLayout();
        RequestRedraw();
    }

    void UltraCanvasButton::SetSplitSecondaryIconPosition(ButtonSecondaryIconPosition position) {
        style.splitStyle.secondaryIconPosition = position;
        InvalidateLayout();
        RequestRedraw();
    }

    void UltraCanvasButton::SetSplitSecondaryIconColors(const Color& normal, const Color& hover,
                                                        const Color& pressed, const Color& disabled) {
        style.splitStyle.secondaryNormalIconColor = normal;
        style.splitStyle.secondaryHoverIconColor = hover;
        style.splitStyle.secondaryPressedIconColor = pressed;
        style.splitStyle.secondaryDisabledIconColor = disabled;
        RequestRedraw();
    }

    void UltraCanvasButton::SetSplitColors(const Color& secBg, const Color& secText,
                                           const Color& secHover, const Color& secPressed) {
        style.splitStyle.secondaryBackgroundColor = secBg;
        style.splitStyle.secondaryTextColor = secText;
        style.splitStyle.secondaryHoverColor = secHover;
        style.splitStyle.secondaryPressedColor = secPressed;
        RequestRedraw();
    }

    void UltraCanvasButton::SetSplitSeparator(bool show, const Color& color, float width) {
        style.splitStyle.showSeparator = show;
        style.splitStyle.separatorColor = color;
        style.splitStyle.separatorWidth = width;
        InvalidateLayout();
        RequestRedraw();
    }

// ===== TEXT & ICON METHODS =====
    // ===== ACCESSIBILITY =====
    std::string UltraCanvasButton::GetAccessibleName() const {
        if (!GetAccessibleNameOverride().empty()) return GetAccessibleNameOverride();
        if (!text.empty()) return text;
        return GetTooltip();   // an icon button says what it does in its tooltip
    }

    std::string UltraCanvasButton::GetAccessibleDescription() const {
        // The tooltip of an icon button is already its name.
        if (GetAccessibleNameOverride().empty() && text.empty()) return accessibleDescription;
        return UltraCanvasUIElement::GetAccessibleDescription();
    }

    AccessibleToggleState UltraCanvasButton::GetAccessibleToggleState() const {
        if (!canToggled) return AccessibleToggleState::NotToggleable;
        return IsPressed() ? AccessibleToggleState::On : AccessibleToggleState::Off;
    }

    bool UltraCanvasButton::DoAccessibleAction() {
        if (IsDisabled() || !IsVisible()) return false;
        if (canToggled) {
            SetPressed(!IsPressed());
            if (onToggle) onToggle(IsPressed());
            NotifyAccessibility(AccessibilityEventType::StateChanged);
            RequestRedraw();
            return true;
        }
        if (onPress) onPress();
        if (onRelease) onRelease();
        // The primary section of a split button: its left edge.
        UCEvent click;
        click.pointer = Point2Di(0, 0);
        Click(click);
        return true;
    }

    void UltraCanvasButton::SetText(const std::string& buttonText) {
        const bool renamed = text != buttonText;
        text = buttonText;
        if (renamed && GetAccessibleNameOverride().empty()) NotifyAccessibility(AccessibilityEventType::NameChanged);
        // The old index points into the previous string and would underline an
        // unrelated character; owners re-apply the mnemonic after setting text.
        mnemonicIndex = -1;
        // Fit the width to the new text now, not when the button is next
        // measured: its parent reads that width to break a wrapping row into
        // lines before it measures the button, and with the old width it
        // laid the row out a line short ("Pause" becoming "Resume", a longer
        // translation).
        if (renamed) FitWidthToText(GetRenderContext());
        InvalidateLayout();
        RequestRedraw();
    }

// ===== MNEMONIC (ACCELERATOR) SUPPORT =====
    void UltraCanvasButton::SetMnemonicIndex(int index) {
        int newIndex = -1;
        if (index >= 0 && index < static_cast<int>(text.size())) {
            // Only ASCII characters can be split out of the UTF-8 label by a
            // byte index without risking a broken sequence in the markup.
            unsigned char ch = static_cast<unsigned char>(text[index]);
            if (ch < 0x80 && std::isalnum(ch)) {
                newIndex = index;
            }
        }
        if (newIndex == mnemonicIndex) return;
        mnemonicIndex = newIndex;
        RequestRedraw();
    }

    bool UltraCanvasButton::SetMnemonicChar(char letter) {
        unsigned char wanted = static_cast<unsigned char>(letter);
        if (wanted >= 0x80 || !std::isalnum(wanted)) return false;

        for (size_t i = 0; i < text.size(); ++i) {
            unsigned char ch = static_cast<unsigned char>(text[i]);
            if (ch < 0x80 && std::toupper(ch) == std::toupper(wanted)) {
                SetMnemonicIndex(static_cast<int>(i));
                return mnemonicIndex >= 0;
            }
        }
        return false;
    }

    char UltraCanvasButton::GetMnemonicChar() const {
        if (!HasMnemonic()) return 0;
        return static_cast<char>(std::toupper(static_cast<unsigned char>(text[mnemonicIndex])));
    }

    bool UltraCanvasButton::HasMnemonic() const {
        return mnemonicIndex >= 0 && mnemonicIndex < static_cast<int>(text.size());
    }

    void UltraCanvasButton::SetIcon(const std::string& path) {
        icon = UCImage::Get(path);
        InvalidateLayout();
        RequestRedraw();
    }

    void UltraCanvasButton::SetIcon(std::shared_ptr<UCImage> image) {
        icon = std::move(image);
        InvalidateLayout();
        RequestRedraw();
    }

    void UltraCanvasButton::SetIconPosition(ButtonIconPosition position) {
        iconPosition = position;
        InvalidateLayout();
        RequestRedraw();
    }

    void UltraCanvasButton::SetIconSize(int width, int height) {
        iconWidth = width;
        iconHeight = height;
        InvalidateLayout();
        RequestRedraw();
    }
    
    void UltraCanvasButton::SetIconScale(float scale, float largest) {
        scale = std::max(0.0f, scale);
        largest = std::max(largest, scale);
        const bool same = scale == iconScale && largest == iconScaleLargest;
        iconScale = scale;
        iconScaleLargest = largest;
        // The icon's place in the button follows at once - no layout, which
        // the scale is no part of - and in any case: a caller that animates
        // the scale has moved the button itself (SetBounds), too.
        CalculateLayout();
        if (!same) RequestRedraw();
    }

    void UltraCanvasButton::SetUseIconAsMask(bool useAsMask) {
        style.useIconAsMask = useAsMask;
        RequestRedraw();
    }

    void UltraCanvasButton::SetIconMaskColor(const Color& c) {
        style.iconMaskColor = c;
        // Specifying a mask tint only makes sense when the icon is drawn as a
        // mask, so enable that mode as a convenience.
        style.useIconAsMask = true;
        RequestRedraw();
    }

// ===== STYLING METHODS =====
    void UltraCanvasButton::SetColors(const Color& normal, const Color& hover,
                                      const Color& pressed, const Color& disabled) {
        style.normalColor = normal;
        style.hoverColor = hover;
        style.pressedColor = pressed;
        style.disabledColor = disabled;
        RequestRedraw();
    }

    void UltraCanvasButton::SetColors(const Color& normal, const Color& hover) {
        style.normalColor = normal;
        style.hoverColor = hover;
        const bool dark = DarkLook();
        style.pressedColor = dark ? normal.Lighten(0.12f) : normal.Darken(0.1);
        style.disabledColor = dark ? SunkIntoGround(normal, 0.5f) : normal.Lighten(0.3);
        RequestRedraw();
    }

    void UltraCanvasButton::SetColors(const Color& normal) {
        style.normalColor = normal;
        const bool dark = DarkLook();
        style.hoverColor = dark ? normal.Lighten(0.08f) : normal.Darken(0.1);
        style.pressedColor = dark ? normal.Lighten(0.16f) : normal.Darken(0.2);
        style.disabledColor = dark ? SunkIntoGround(normal, 0.5f) : normal.Lighten(0.3);
        RequestRedraw();
    }

    void UltraCanvasButton::SetTextColors(const Color& normal, const Color& hover,
                                          const Color& pressed, const Color& disabled) {
        style.normalTextColor = normal;
        style.hoverTextColor = hover;
        style.pressedTextColor = pressed;
        style.disabledTextColor = disabled;
        RequestRedraw();
    }

    void UltraCanvasButton::SetTextColors(const Color& normal, const Color& hover) {
        style.normalTextColor = normal;
        style.hoverTextColor = hover;
        style.pressedTextColor = normal.Darken(0.1);
        style.disabledTextColor = DarkLook() ? SunkIntoGround(normal, 0.45f) : normal.Lighten(0.3);
        RequestRedraw();
    }

    void UltraCanvasButton::SetTextColors(const Color& normal) {
        style.normalTextColor = normal;
        if (DarkLook()) {
            // light text on a dark face: brighter under the pointer, not dimmer
            style.hoverTextColor = normal.Lighten(0.1f);
            style.pressedTextColor = normal;
            style.disabledTextColor = SunkIntoGround(normal, 0.45f);
        } else {
            style.hoverTextColor = normal.Darken(0.1);
            style.pressedTextColor = normal.Darken(0.2);
            style.disabledTextColor = normal.Lighten(0.3);
        }
        RequestRedraw();
    }

    void UltraCanvasButton::SetBorder(float width, const Color& color) {
        style.borderWidth = width;
        style.borderColor = color;
        SetBorders(static_cast<int>(width), color, style.cornerRadius);
        InvalidateLayout();
        RequestRedraw();
    }

    void UltraCanvasButton::SetFont(const std::string& family, float size, FontWeight weight) {
        if (!IsApplyingTheme()) fontFamilyByHand = fontSizeByHand = true;
        style.fontFamily = family;
        style.fontSize = size;
        style.fontWeight = weight;
        InvalidateLayout();
        RequestRedraw();
    }

    void UltraCanvasButton::SetFontSize(float size) {
        if (!IsApplyingTheme()) fontSizeByHand = true;
        style.fontSize = size;
        InvalidateLayout();
        RequestRedraw();
    }

    void UltraCanvasButton::SetTextAlign(TextAlignment align) {
        style.textAlign = align;
        RequestRedraw();
    }

    void UltraCanvasButton::SetEllipsize(EllipsizeMode mode) {
        style.ellipsize = mode;
        RequestRedraw();
    }

    void UltraCanvasButton::SetWrap(TextWrap wrap) {
        style.wrap = wrap;
        RequestRedraw();
    }

    void UltraCanvasButton::SetIconSpacing(int spacing) {
        style.iconSpacing = spacing;
        InvalidateLayout();
        RequestRedraw();
    }

    void UltraCanvasButton::SetCornerRadius(float radius) {
        style.cornerRadius = radius;
        RequestRedraw();
    }

    void UltraCanvasButton::SetShadow(bool enabled, const Color& color, const Point2Di& offset) {
        style.hasShadow = enabled;
        style.shadowColor = color;
        style.shadowOffset = offset;
        RequestRedraw();
    }

    void UltraCanvasButton::SetStyle(const ButtonStyle& newStyle) {
        StyleSetByHand();
        style = newStyle;
        InvalidateLayout();
        RequestRedraw();
    }

// ===== LAYOUT CALCULATION =====
    Size2Df UltraCanvasButton::MeasureContentSize(IRenderContext* rc) const {
        // Returns the CONTENT-box size (no padding/border). Primary section =
        // text + icon; for a split button, add the secondary section's extent
        // plus the separator on the split axis.
        float contentW = 0.f, contentH = 0.f;

        rc->SetFontFace(style.fontFamily, style.fontWeight, FontSlant::Normal);
        rc->SetFontSize(style.fontSize);

        // An icon placed Center is drawn instead of the text.
        const bool textShown = !text.empty() && !(HasIcon() && iconPosition == ButtonIconPosition::Center);
        if (textShown) {
            Size2Di textSize = rc->GetTextLineDimensions(text);
            contentW += textSize.width;
            contentH = std::max(contentH, (float)textSize.height);
        }

        // Primary icon: beside the text it adds to the width, above or below
        // it to the height (the width is then the wider of the two).
        if (HasIcon()) {
            const bool stacked = textShown &&
                (iconPosition == ButtonIconPosition::Top || iconPosition == ButtonIconPosition::Bottom);
            if (stacked) {
                contentW = std::max(contentW, (float)iconWidth);
                contentH += iconHeight + style.iconSpacing;
            } else {
                contentW += iconWidth;
                contentH = std::max(contentH, (float)iconHeight);
                if (textShown) contentW += style.iconSpacing;
            }
        }

        // Split secondary section
        if (style.splitStyle.enabled) {
            const SplitButtonStyle& split = style.splitStyle;
            float secWidth = 0.f, secHeight = 0.f;

            if (!split.secondaryText.empty()) {
                Size2Di secTextSize = rc->GetTextLineDimensions(split.secondaryText);
                secWidth += secTextSize.width;
                secHeight = std::max(secHeight, (float)secTextSize.height);
            }
            if (HasSecondaryIcon()) {
                secWidth += split.secondaryIconWidth;
                secHeight = std::max(secHeight, (float)split.secondaryIconHeight);
                if (!split.secondaryText.empty()) {
                    secWidth += split.secondaryIconSpacing;
                }
            }

            // Reserve the secondary section's own horizontal padding (the section
            // is a self-contained box inside the button).
            if (split.horizontal) {
                contentW += secWidth + GetPaddingLeft() + GetPaddingRight();
                if (split.showSeparator) contentW += split.separatorWidth;
                contentH = std::max(contentH, secHeight);
            } else {
                contentH += secHeight + GetPaddingTop() + GetPaddingBottom();
                if (split.showSeparator) contentH += split.separatorWidth;
                contentW = std::max(contentW, secWidth);
            }
        }

        return Size2Df(contentW, contentH);
    }

    void UltraCanvasButton::SetGrowToFitText(bool grow) {
        if (growToFitText == grow) return;
        growToFitText = grow;
        if (FitWidthToText(GetRenderContext())) InvalidateLayout();
        RequestRedraw();
    }

    bool UltraCanvasButton::FitWidthToText(IRenderContext* rc) {
        using CSSLayout::DimensionUnit;
        const bool isFixed = size.width.unit == DimensionUnit::Pixels;
        const bool isGrown = grownWidth > 0.f && isFixed && size.width.value == grownWidth;
        // A width set since the last fit (SetSize, a style) is the new given width.
        if (isFixed && !isGrown) {
            declaredWidth = size.width.value;
            grownWidth = -1.f;
        }
        if (!rc) return false;

        // The border-box width the text needs; 0 when there is nothing to fit.
        float needed = 0.f;
        const bool hasText =
            (!text.empty() && !(HasIcon() && iconPosition == ButtonIconPosition::Center)) ||
            (style.splitStyle.enabled && !style.splitStyle.secondaryText.empty());
        if (growToFitText && hasText) {
            rc->PushState();
            Size2Df content = MeasureContentSize(rc);
            rc->PopState();
            needed = content.width + style.shadowOffset.x;
            if (box.boxSizing == CSSLayout::BoxSizing::BorderBox) {
                needed += GetTotalPaddingHorizontal() + GetTotalBorderHorizontal();
            }
            needed = std::ceil(needed);
        }

        bool changed = false;

        // The text width is also the least a flex row may shrink the button
        // to (CSS's min-width: auto). A minimum the application set is kept.
        const bool ownMin = !boxConstraints || boxConstraints->minWidth.isAuto() ||
            (fitMinWidth > 0.f && boxConstraints->minWidth.unit == DimensionUnit::Pixels &&
             boxConstraints->minWidth.value == fitMinWidth);
        if (ownMin) {
            if (needed > 0.f && needed != fitMinWidth) {
                if (!boxConstraints) boxConstraints = CSSLayout::BoxConstraints{};
                boxConstraints->minWidth = CSSLayout::Dimension::Px(needed);
                fitMinWidth = needed;
                changed = true;
            } else if (needed <= 0.f && fitMinWidth > 0.f) {
                boxConstraints->minWidth = CSSLayout::Dimension::Auto();
                fitMinWidth = -1.f;
                changed = true;
            }
        }

        // A fixed width grows to the text and returns when the text shrinks.
        if (isFixed) {
            const float target = std::max(declaredWidth, needed);
            if (target != size.width.value) {
                size.width = CSSLayout::Dimension::Px(target);
                grownWidth = target > declaredWidth ? target : -1.f;
                changed = true;
            }
        }
        return changed;
    }

    Size2Df UltraCanvasButton::MeasureOwnContent(std::optional<float> definiteContentWidth,
                                                 const CSSLayout::LayoutContext& /*ctx*/) {
        IRenderContext* rc = GetRenderContext();
        if (!rc) {
            // No surface to measure text against yet — report no own content;
            // the block path resolves from size.width/height or the constraints.
            return Size2Df(0.f, 0.f);
        }
        if (FitWidthToText(rc)) grewDuringLayout = true;
        rc->PushState();
        Size2Df content = MeasureContentSize(rc);
        rc->PopState();
        // One line, whatever the width - except a wrapped text (ButtonStyle::wrap),
        // which takes the lines it needs at the width it gets: a button given
        // no height is as tall as they are, instead of cutting all but the first.
        const bool textShown = !text.empty() && !(HasIcon() && iconPosition == ButtonIconPosition::Center);
        if (definiteContentWidth && style.wrap != TextWrap::WrapNone && textShown && !style.splitStyle.enabled) {
            const bool beside = HasIcon() &&
                (iconPosition == ButtonIconPosition::Left || iconPosition == ButtonIconPosition::Right);
            TextLayoutKey key;
            key.text = text;
            key.font.fontFamily = style.fontFamily;
            key.font.fontSize = style.fontSize;
            key.font.fontWeight = style.fontWeight;
            key.wrap = style.wrap;
            key.align = style.textAlign;
            key.width = std::max(0.f, *definiteContentWidth - (beside ? iconWidth + style.iconSpacing : 0));
            UltraCanvasTextLayoutCache lines;
            if (ITextLayout* layout = lines.Get(rc, key)) {
                float height = std::ceil(static_cast<float>(layout->GetLayoutHeight()));
                if (HasIcon()) {
                    height = beside ? std::max(height, static_cast<float>(iconHeight))
                                    : height + iconHeight + style.iconSpacing;
                }
                content.height = height;
            }
        }
        return content;
    }

    void UltraCanvasButton::ComputeIntrinsicSizes(const CSSLayout::LayoutContext& /*ctx*/) {
        IRenderContext* rc = GetRenderContext();
        if (!rc) {
            intrinsic.minContentWidth = intrinsic.maxContentWidth = 0;
            intrinsic.minContentHeight = intrinsic.maxContentHeight = 0;
            return;
        }

        if (FitWidthToText(rc)) grewDuringLayout = true;
        const float padH = GetTotalPaddingHorizontal() + GetTotalBorderHorizontal();
        const float padV = GetTotalPaddingVertical()   + GetTotalBorderVertical();

        rc->PushState();
        Size2Df content = MeasureContentSize(rc);
        rc->PopState();

        // A button doesn't wrap, so min-content == max-content. Publish in
        // border-box units so Flex/Grid can use them directly.
        intrinsic.valid = true;
        intrinsic.maxContentWidth  = content.width  + padH;
        intrinsic.minContentWidth  = content.width  + padH;
        intrinsic.maxContentHeight = content.height + padV;
        intrinsic.minContentHeight = content.height + padV;
    }

    void UltraCanvasButton::CalculateLayout() {
        if (style.splitStyle.enabled) {
            CalculateSplitLayout();
            return;
        }

        // Regular button layout calculation, with the icon as large as it is
        // drawn (SetIconScale)
        const float iconWidth = static_cast<float>(this->iconWidth) * iconScale;
        const float iconHeight = static_cast<float>(this->iconHeight) * iconScale;
        Rect2Df bounds = GetLocalBounds();
        float contentX = GetPaddingLeft();
        float contentY = GetPaddingTop();
        float contentWidth = finalBounds.width - GetPaddingLeft() - GetPaddingRight();
        float contentHeight = finalBounds.height - GetPaddingTop() - GetPaddingBottom();

        // Reset rectangles
        iconRect = Rect2Df(0, 0, 0, 0);
        textRect = Rect2Df(0, 0, 0, 0);
        secondaryTextRect = Rect2Df(0, 0, 0, 0);
        secondaryIconRect = Rect2Df(0, 0, 0, 0);
        primarySectionRect = Rect2Df(0, 0, 0, 0);
        secondarySectionRect = Rect2Df(0, 0, 0, 0);

        if (HasIcon() && !text.empty()) {
            // Both icon and text
            if (iconPosition == ButtonIconPosition::Left) {
                iconRect = Rect2Df(contentX, contentY + (contentHeight - iconHeight) / 2,
                                   iconWidth, iconHeight);
                textRect = Rect2Df(contentX + iconWidth + style.iconSpacing, contentY,
                                   contentWidth - iconWidth - style.iconSpacing, contentHeight);
            } else if (iconPosition == ButtonIconPosition::Right) {
                textRect = Rect2Df(contentX, contentY,
                                   contentWidth - iconWidth - style.iconSpacing, contentHeight);
                iconRect = Rect2Df(contentX + contentWidth - iconWidth,
                                   contentY + (contentHeight - iconHeight) / 2,
                                   iconWidth, iconHeight);
            } else if (iconPosition == ButtonIconPosition::Top) {
                iconRect = Rect2Df(contentX + (contentWidth - iconWidth) / 2, contentY,
                                   iconWidth, iconHeight);
                textRect = Rect2Df(contentX, contentY + iconHeight + style.iconSpacing,
                                   contentWidth, contentHeight - iconHeight - style.iconSpacing);
            } else if (iconPosition == ButtonIconPosition::Bottom) {
                textRect = Rect2Df(contentX, contentY,
                                   contentWidth, contentHeight - iconHeight - style.iconSpacing);
                iconRect = Rect2Df(contentX + (contentWidth - iconWidth) / 2,
                                   contentY + contentHeight - iconHeight,
                                   iconWidth, iconHeight);
            } else if (iconPosition == ButtonIconPosition::Center) {
                iconRect = Rect2Df(contentX + (contentWidth - iconWidth) / 2,
                                   contentY + (contentHeight - iconHeight) / 2,
                                   iconWidth, iconHeight);
            }
        } else if (HasIcon()) {
            // Icon only
            iconRect = Rect2Df(contentX + (contentWidth - iconWidth) / 2,
                               contentY + (contentHeight - iconHeight) / 2,
                               iconWidth, iconHeight);
        } else if (!text.empty()) {
            // Text only
            textRect = Rect2Df(contentX, contentY, contentWidth, contentHeight);
        }
    }

    void UltraCanvasButton::CalculateSplitLayout() {
        Rect2Df bounds = GetLocalBounds();
        const SplitButtonStyle& split = style.splitStyle;

        if (split.horizontal) {
            // Horizontal split layout
            int primaryWidth, secondaryWidth;

            if (split.primaryRatio == 0) {
                // Auto-size secondary section based on content
                int contentWidth = 0;
                auto ctx = GetRenderContext();

                if (ctx && !split.secondaryText.empty()) {
                    // Measure inside a saved state: SetFontFace mutates the shared
                    // context's persistent font state, and this runs in the
                    // (unbracketed) layout pass — without Push/PopState the weight
                    // would leak to later-rendered elements (e.g. the nav TreeView).
                    ctx->PushState();
                    ctx->SetFontFace(style.fontFamily, style.fontWeight, FontSlant::Normal);
                    Size2Di textSize = ctx->GetTextLineDimensions(split.secondaryText);
                    ctx->PopState();
                    contentWidth += textSize.width;
                }

                if (HasSecondaryIcon()) {
                    contentWidth += split.secondaryIconWidth;
                    if (!split.secondaryText.empty()) {
                        contentWidth += split.secondaryIconSpacing;
                    }
                }

                secondaryWidth = contentWidth + GetPaddingLeft() + GetPaddingRight();
                primaryWidth = finalBounds.width - secondaryWidth;
            } else {
                primaryWidth = finalBounds.width * split.primaryRatio;
                secondaryWidth = finalBounds.width - primaryWidth;
            }

            if (split.showSeparator) {
                primaryWidth -= split.separatorWidth / 2;
                secondaryWidth -= split.separatorWidth / 2;
            }

            // Section rects are in ELEMENT-LOCAL coordinates (origin 0,0): the
            // render context is translated to the element origin, and hit-testing
            // (Contains/event.pointer) is element-local too.
            primarySectionRect = Rect2Df(0, 0, primaryWidth, finalBounds.height);
            secondarySectionRect = Rect2Df(primaryWidth +
                                           (split.showSeparator ? split.separatorWidth : 0),
                                           0, secondaryWidth, finalBounds.height);

            // Text rectangles within sections
            textRect = Rect2Df(primarySectionRect.x + GetPaddingLeft(),
                               primarySectionRect.y + GetPaddingTop(),
                               primarySectionRect.width - GetPaddingLeft() - GetPaddingRight(),
                               primarySectionRect.height - GetPaddingTop() - GetPaddingBottom());

            // Secondary section layout with icon support
            int secContentX = secondarySectionRect.x + GetPaddingLeft();
            int secContentY = secondarySectionRect.y + GetPaddingTop();
            int secContentWidth = secondarySectionRect.width - GetPaddingLeft() - GetPaddingRight();
            int secContentHeight = secondarySectionRect.height - GetPaddingTop() - GetPaddingBottom();

            if (HasSecondaryIcon() && !split.secondaryText.empty()) {
                // Both icon and text in secondary section
                if (split.secondaryIconPosition == ButtonSecondaryIconPosition::Left) {
                    secondaryIconRect = Rect2Df(secContentX,
                                                secContentY + (secContentHeight - split.secondaryIconHeight) / 2,
                                                split.secondaryIconWidth, split.secondaryIconHeight);
                    secondaryTextRect = Rect2Df(secContentX + split.secondaryIconWidth + split.secondaryIconSpacing,
                                                secContentY,
                                                secContentWidth - split.secondaryIconWidth - split.secondaryIconSpacing,
                                                secContentHeight);
                } else {
                    // Icon on right
                    secondaryTextRect = Rect2Df(secContentX, secContentY,
                                                secContentWidth - split.secondaryIconWidth - split.secondaryIconSpacing,
                                                secContentHeight);
                    secondaryIconRect = Rect2Df(secContentX + secContentWidth - split.secondaryIconWidth,
                                                secContentY + (secContentHeight - split.secondaryIconHeight) / 2,
                                                split.secondaryIconWidth, split.secondaryIconHeight);
                }
            } else if (HasSecondaryIcon()) {
                // Icon only in secondary section
                secondaryIconRect = Rect2Df(secContentX + (secContentWidth - split.secondaryIconWidth) / 2,
                                            secContentY + (secContentHeight - split.secondaryIconHeight) / 2,
                                            split.secondaryIconWidth, split.secondaryIconHeight);
                secondaryTextRect = Rect2Df(0, 0, 0, 0);
            } else {
                // Text only in secondary section
                secondaryTextRect = Rect2Df(secContentX, secContentY, secContentWidth, secContentHeight);
                secondaryIconRect = Rect2Df(0, 0, 0, 0);
            }

            // Icon positioning for primary section
            if (HasIcon()) {
                if (iconPosition == ButtonIconPosition::Left) {
                    iconRect = Rect2Df(textRect.x, textRect.y + (textRect.height - iconHeight) / 2,
                                       iconWidth, iconHeight);
                    textRect.x += iconWidth + style.iconSpacing;
                    textRect.width -= iconWidth + style.iconSpacing;
                } else if (iconPosition == ButtonIconPosition::Right) {
                    iconRect = Rect2Df(textRect.x + textRect.width - iconWidth,
                                       textRect.y + (textRect.height - iconHeight) / 2,
                                       iconWidth, iconHeight);
                    textRect.width -= iconWidth + style.iconSpacing;
                }
            }
        } else {
            // Vertical split layout
            int primaryHeight = finalBounds.height * split.primaryRatio;
            int secondaryHeight = finalBounds.height - primaryHeight;

            if (split.showSeparator) {
                primaryHeight -= split.separatorWidth / 2;
                secondaryHeight -= split.separatorWidth / 2;
            }

            // Element-local coordinates (origin 0,0); see horizontal branch.
            primarySectionRect = Rect2Df(0, 0, finalBounds.width, primaryHeight);
            secondarySectionRect = Rect2Df(0, primaryHeight +
                                                     (split.showSeparator ? split.separatorWidth : 0),
                                           finalBounds.width, secondaryHeight);

            // Text rectangles within sections
            textRect = Rect2Df(primarySectionRect.x + GetPaddingLeft(),
                               primarySectionRect.y + GetPaddingTop(),
                               primarySectionRect.width - GetPaddingLeft() - GetPaddingRight(),
                               primarySectionRect.height - GetPaddingTop() - GetPaddingBottom());

            // Secondary section layout for vertical split
            int secContentX = secondarySectionRect.x + GetPaddingLeft();
            int secContentY = secondarySectionRect.y + 2;
            int secContentWidth = secondarySectionRect.width - GetPaddingLeft() - GetPaddingRight();
            int secContentHeight = secondarySectionRect.height - 4;

            // For vertical split, always stack icon above text
            if (HasSecondaryIcon() && !split.secondaryText.empty()) {
                // Icon above text
                secondaryIconRect = Rect2Df(secContentX + (secContentWidth - split.secondaryIconWidth) / 2,
                                            secContentY, split.secondaryIconWidth, split.secondaryIconHeight);
                secondaryTextRect = Rect2Df(secContentX,
                                            secContentY + split.secondaryIconHeight + split.secondaryIconSpacing,
                                            secContentWidth,
                                            secContentHeight - split.secondaryIconHeight - split.secondaryIconSpacing);
            } else if (HasSecondaryIcon()) {
                secondaryIconRect = Rect2Df(secContentX + (secContentWidth - split.secondaryIconWidth) / 2,
                                            secContentY + (secContentHeight - split.secondaryIconHeight) / 2,
                                            split.secondaryIconWidth, split.secondaryIconHeight);
                secondaryTextRect = Rect2Df(0, 0, 0, 0);
            } else {
                secondaryTextRect = Rect2Df(secContentX, secContentY, secContentWidth, secContentHeight);
                secondaryIconRect = Rect2Df(0, 0, 0, 0);
            }
        }

    }

    bool UltraCanvasButton::IsPointInPrimarySection(int x, int y) const {
        if (!style.splitStyle.enabled) return true;
        return primarySectionRect.Contains(x, y);
    }

    bool UltraCanvasButton::IsPointInSecondarySection(int x, int y) const {
        if (!style.splitStyle.enabled) return false;
        return secondarySectionRect.Contains(x, y);
    }

// ===== RENDERING HELPERS =====
    void UltraCanvasButton::GetCurrentColors(Color& bgColor, Color& textColor) const {
        switch (GetPrimaryState()) {
            case ElementState::Hovered:
                bgColor = style.hoverColor;
                textColor = style.hoverTextColor;
                break;
            case ElementState::Pressed:
                bgColor = style.pressedColor;
                textColor = style.pressedTextColor;
                break;
            case ElementState::Disabled:
                bgColor = style.disabledColor;
                textColor = style.disabledTextColor;
                break;
            default:
                bgColor = style.normalColor;
                textColor = style.normalTextColor;
                break;
        }
    }

    void UltraCanvasButton::GetSplitColors(Color& primaryBg, Color& primaryText,
                                           Color& secondaryBg, Color& secondaryText)  {
        // Primary section uses normal button colors
        GetCurrentColors(primaryBg, primaryText);

        // Secondary section colors based on state
        const SplitButtonStyle& split = style.splitStyle;

        switch (GetPrimaryState()) {
            case ElementState::Hovered:
                secondaryBg = split.secondaryHoverColor;
                secondaryText = split.secondaryTextColor;
                break;
            case ElementState::Pressed:
                secondaryBg = split.secondaryPressedColor;
                secondaryText = split.secondaryTextColor;
                break;
            case ElementState::Disabled:
                secondaryBg = style.disabledColor;
                secondaryText = style.disabledTextColor;
                break;
            default:
                secondaryBg = split.secondaryBackgroundColor;
                secondaryText = split.secondaryTextColor;
                break;
        }
    }

    void UltraCanvasButton::GetSecondaryIconColor(Color& iconColor) const {
        const SplitButtonStyle& split = style.splitStyle;
        switch (GetPrimaryState()) {
            case ElementState::Hovered:
                iconColor = split.secondaryHoverIconColor;
                break;
            case ElementState::Pressed:
                iconColor = split.secondaryPressedIconColor;
                break;
            case ElementState::Disabled:
                iconColor = split.secondaryDisabledIconColor;
                break;
            default:
                iconColor = split.secondaryNormalIconColor;
                break;
        }
    }

    void UltraCanvasButton::DrawIcon(IRenderContext* ctx) {
        if (!HasIcon() || iconRect.width <= 0) return;

        Color bgColor, textColor;
        GetCurrentColors(bgColor, textColor);

        // Tint the mask with the explicit mask color if one was set; otherwise
        // follow the text color so the icon tracks the button state.
        Color maskColor = (style.iconMaskColor.a != 0) ? style.iconMaskColor : textColor;

        // Growing or shrinking (SetIconScale): one picture, drawn at the size
        // it has now.
        if (iconScale != 1.0f) {
            auto picture = icon->GetPixmap(
                    std::max(1, static_cast<int>(std::lround(iconWidth * iconScaleLargest))),
                    std::max(1, static_cast<int>(std::lround(iconHeight * iconScaleLargest))),
                    ImageFitMode::Contain, ctx->GetDeviceScale());
            if (picture) {
                const bool disabled = GetPrimaryState() == ElementState::Disabled;
                if (disabled) {
                    ctx->PushState();
                    ctx->SetAlpha(0.35f);
                }
                if (style.useIconAsMask) ctx->DrawMask(maskColor, *picture, iconRect, ImageFitMode::Contain);
                else ctx->DrawPixmap(*picture, iconRect, ImageFitMode::Contain);
                if (disabled) ctx->PopState();
                return;
            }
        }

        const Rect2Df rect = SnapToPixelGrid(ctx, iconRect);

        // Dim icon when disabled
        if (GetPrimaryState() == ElementState::Disabled) {
            ctx->PushState();
            ctx->SetAlpha(0.35f);
            if (style.useIconAsMask) {
                ctx->DrawMask(maskColor, *icon.get(), rect, ImageFitMode::Contain);
            } else {
                ctx->DrawImage(*icon.get(), rect, ImageFitMode::Contain);
            }
            ctx->PopState();
        } else {
            if (style.useIconAsMask) {
                ctx->DrawMask(maskColor, *icon.get(), rect, ImageFitMode::Contain);
            } else {
                ctx->DrawImage(*icon.get(), rect, ImageFitMode::Contain);
            }
        }
    }

    void UltraCanvasButton::DrawSecondaryIcon(IRenderContext* ctx) {
        if (!HasSecondaryIcon() || secondaryIconRect.width <= 0) return;

        Color iconColor;
        GetSecondaryIconColor(iconColor);

        // Apply icon tinting if needed
        if (iconColor != Colors::White) {
            // TODO: Apply color tinting to icon
        }

        const Rect2Df rect = SnapToPixelGrid(ctx, secondaryIconRect);

        // Dim icon when disabled
        if (GetPrimaryState() == ElementState::Disabled) {
            ctx->PushState();
            ctx->SetAlpha(0.35f);
            if (style.useIconAsMask) {
                ctx->DrawMask(iconColor, *style.splitStyle.secondaryIcon.get(), rect, ImageFitMode::Contain);
            } else {
                ctx->DrawImage(*style.splitStyle.secondaryIcon.get(), rect, ImageFitMode::Contain);
            }
            ctx->PopState();
        } else {
            if (style.useIconAsMask) {
                ctx->DrawMask(iconColor, *style.splitStyle.secondaryIcon.get(), rect, ImageFitMode::Contain);
            } else {
                ctx->DrawImage(*style.splitStyle.secondaryIcon.get(), rect, ImageFitMode::Contain);
            }
        }
    }

    // Escape the characters Pango markup reserves so a literal label survives
    // being embedded in the <u>…</u> wrapper below.
    static std::string EscapeMarkup(const std::string& s) {
        std::string out;
        out.reserve(s.size());
        for (char c : s) {
            switch (c) {
                case '&':  out += "&amp;";  break;
                case '<':  out += "&lt;";   break;
                case '>':  out += "&gt;";   break;
                case '"':  out += "&quot;"; break;
                case '\'': out += "&apos;"; break;
                default:   out += c;        break;
            }
        }
        return out;
    }

    std::string UltraCanvasButton::BuildMnemonicMarkup() const {
        size_t i = static_cast<size_t>(mnemonicIndex);
        return EscapeMarkup(text.substr(0, i)) +
               "<u>" + EscapeMarkup(text.substr(i, 1)) + "</u>" +
               EscapeMarkup(text.substr(i + 1));
    }

    void UltraCanvasButton::DrawText(IRenderContext* ctx) {
        if (text.empty() || textRect.width <= 0) return;

        Color bgColor, textColor;
        GetCurrentColors(bgColor, textColor);

        ctx->SetTextPaint(textColor);
        ctx->SetFontFace(style.fontFamily, style.fontWeight, FontSlant::Normal);
        ctx->SetFontSize(style.fontSize);
        // Underlining one character needs markup. Labels without a mnemonic stay
        // on the literal path so text containing & or < renders as typed.
        const bool useMarkup = HasMnemonic();
        ctx->SetTextIsMarkup(useMarkup);
        ctx->SetTextVerticalAlignment(VerticalAlignment::Middle);
        // style.textAlign (SetTextAlign): Center unless the application asked
        // otherwise - a list of flat buttons reads as a list only left-aligned.
        ctx->SetTextAlignment(style.textAlign);

        const std::string drawnText = useMarkup ? BuildMnemonicMarkup() : text;
        const double nudge = GetPrimaryState() == ElementState::Pressed ? 1.0 : 0.0;
        const Rect2Dd rect(textRect.x + nudge, textRect.y + nudge, textRect.width, textRect.height);

        // Wrapped: the lines from the area's top (under a top icon, where a
        // tile's name starts), as many as the area holds, the last one
        // shortened at its end. The context's wrap is put back afterwards:
        // the elements drawn next did not ask for it.
        if (style.wrap != TextWrap::WrapNone) {
            const TextWrap previous = ctx->GetTextStyle().wrap;
            ctx->SetTextWrap(style.wrap);
            ctx->SetTextVerticalAlignment(VerticalAlignment::Top);
            ctx->DrawTextInRect(drawnText, rect, useMarkup);
            ctx->SetTextWrap(previous);
            return;
        }

        // Shortened anywhere but at the end: DrawTextInRect cuts from the
        // right only, so the text goes through a layout of the rectangle's
        // width that cuts where the style says, placed as the alignment says.
        if (style.ellipsize != EllipsizeMode::EllipsizeEnd && style.ellipsize != EllipsizeMode::EllipsizeNone) {
            // The layout is kept between draws: a list of such buttons is
            // repainted on every hover, and shaping the text each time is
            // what would make that slow. Rebuilt when any input changed.
            TextLayoutKey key;
            key.text = drawnText;
            key.markup = useMarkup;
            key.font.fontFamily = style.fontFamily;
            key.font.fontSize = style.fontSize;
            key.font.fontWeight = style.fontWeight;
            key.wrap = TextWrap::WrapNone;
            key.align = style.textAlign;
            key.ellipsize = style.ellipsize;
            key.width = rect.width;
            ITextLayout* layout = shortenedLayout.Get(ctx, key);
            if (!layout) return;
            const double height = layout->GetLayoutHeight();
            ctx->DrawTextLayout(*layout, Point2Dd(rect.x, rect.y + (rect.height - height) / 2));
            return;
        }
        // One character - "+", "x", "<", a check mark - centred on its ink
        // (DrawTextCentredOnInk, UltraCanvasTextLayoutCache.h): centred on
        // its line box, a 26 px "+" sat 2.5 px low in a round 48 px button.
        if (!useMarkup && style.textAlign == TextAlignment::Center && IsSingleCharacterText(text)) {
            FontStyle font;
            font.fontFamily = style.fontFamily;
            font.fontSize = style.fontSize;
            font.fontWeight = style.fontWeight;
            if (DrawTextCentredOnInk(ctx, shortenedLayout, text, font, rect)) return;
        }
        shortenedLayout.Reset();   // shortened at the end again: nothing to keep

        //debugOutput << "btn draw text=" << text << " rect=" << textRect.x << "," << textRect.y << " " << textRect.width << "x" << textRect.height << std::endl;
        if (GetPrimaryState() == ElementState::Pressed) {
            ctx->DrawTextInRect(drawnText, Rect2Dd(textRect.x+1, textRect.y+1, textRect.width, textRect.height), useMarkup);
        } else {
            ctx->DrawTextInRect(drawnText, textRect, useMarkup);
        }
    }

    void UltraCanvasButton::DrawSplitButton(IRenderContext* ctx) {
        const SplitButtonStyle& split = style.splitStyle;
        // Local draw box, inset by the shadow offset so the button + its shadow
        // fit within finalBounds. Never mutate finalBounds here (the engine owns it).
        Rect2Df bounds = GetLocalBounds();
        bounds.width  -= style.shadowOffset.x;
        bounds.height -= style.shadowOffset.y;

        // Get colors for both sections
        Color primaryBg, primaryText, secondaryBg, secondaryText;
        GetSplitColors(primaryBg, primaryText, secondaryBg, secondaryText);

        // Draw shadow if enabled and not pressed
        if (style.hasShadow && GetPrimaryState() != ElementState::Pressed) {
            Rect2Df shadowBounds = bounds;
            shadowBounds.x += style.shadowOffset.x;
            shadowBounds.y += style.shadowOffset.y;

            ctx->DrawFilledRectangle(shadowBounds, style.shadowColor, 0,
                                     Colors::Transparent, style.cornerRadius);
        }

        Rect2Df drawBounds = bounds;

        // Draw primary and secondary sections
        if (split.horizontal) {
            // Draw primary section
            Rect2Df primaryDraw = primarySectionRect;
            ctx->DrawFilledRectangle(primaryDraw, primaryBg, 0, Colors::Transparent, 0);

            // Draw secondary section
            Rect2Df secondaryDraw = secondarySectionRect;
            ctx->DrawFilledRectangle(secondaryDraw, secondaryBg, 0, Colors::Transparent, 0);
        } else {
            // Vertical split
            Rect2Df primaryDraw = primarySectionRect;
            if (GetPrimaryState() == ElementState::Pressed) {
                primaryDraw.x += 1;
                primaryDraw.y += 1;
            }
            ctx->DrawFilledRectangle(primaryDraw, primaryBg, 0, Colors::Transparent,
                                     style.cornerRadius);

            Rect2Df secondaryDraw = secondarySectionRect;
            ctx->DrawFilledRectangle(secondaryDraw, secondaryBg, 0, Colors::Transparent,
                                     style.cornerRadius);
        }

        // Draw separator if enabled
        if (split.showSeparator) {
            ctx->SetStrokePaint(split.separatorColor);
            ctx->SetStrokeWidth(split.separatorWidth);

            if (split.horizontal) {
                int separatorX = primarySectionRect.x + primarySectionRect.width;
                if (GetPrimaryState() == ElementState::Pressed) separatorX += 1;
                ctx->DrawLine(Point2Dd(separatorX, drawBounds.y),
                              Point2Dd(separatorX, drawBounds.y + drawBounds.height));
            } else {
                int separatorY = primarySectionRect.y + primarySectionRect.height;
                if (GetPrimaryState() == ElementState::Pressed) separatorY += 1;
                ctx->DrawLine(Point2Dd(drawBounds.x, separatorY),
                              Point2Dd(drawBounds.x + drawBounds.width, separatorY));
            }
        }

        // Draw primary section icon
        DrawIcon(ctx);

        // Draw primary text
        if (!text.empty()) {
            ctx->SetTextPaint(primaryText);
            FontStyle primaryFont;
            primaryFont.fontFamily = style.fontFamily;
            primaryFont.fontSize = style.fontSize;
            primaryFont.fontWeight = style.fontWeight;
            ctx->SetFontStyle(primaryFont);

            Size2Di textSize = ctx->GetTextLineDimensions(text);

            // Both captions are centred on their capitals, as the plain
            // button's is (DrawText), not on their line box.
            Point2Dd primaryTextPos;
            primaryTextPos.y = ctx->TextTopCentredOnCaps(textRect, primaryFont);
            if (HasIcon() && (iconPosition == ButtonIconPosition::Left || iconPosition == ButtonIconPosition::Right)) {
                primaryTextPos.x = textRect.x;
            } else {
                primaryTextPos.x = textRect.x + (textRect.width - textSize.width) / 2;
            }

            if (GetPrimaryState() == ElementState::Pressed) {
                primaryTextPos.x += 1;
                primaryTextPos.y += 1;
            }

            ctx->DrawText(text, primaryTextPos);
        }

        // Draw secondary section icon
        DrawSecondaryIcon(ctx);

        // Draw secondary text
        if (!split.secondaryText.empty()) {
            ctx->SetTextPaint(secondaryText);
            FontStyle secondaryFont;
            secondaryFont.fontFamily = style.fontFamily;
            secondaryFont.fontSize = style.fontSize * 0.9f;  // Slightly smaller font
            secondaryFont.fontWeight = style.fontWeight;
            ctx->SetFontStyle(secondaryFont);

            Size2Di textSize = ctx->GetTextLineDimensions(split.secondaryText);

            Point2Dd secondaryTextPos;
            secondaryTextPos.y = ctx->TextTopCentredOnCaps(secondaryTextRect, secondaryFont);

            // Position text based on whether there's an icon
            if (HasSecondaryIcon() && split.horizontal) {
                // Text position already calculated in layout
                secondaryTextPos.x = secondaryTextRect.x;
            } else {
                // Center text if no icon
                secondaryTextPos.x = secondaryTextRect.x + (secondaryTextRect.width - textSize.width) / 2;
            }

            if (GetPrimaryState() == ElementState::Pressed) {
                secondaryTextPos.x += 1;
                secondaryTextPos.y += 1;
            }

            ctx->DrawText(split.secondaryText, secondaryTextPos);
        }

        // Draw border around entire button
        if (style.borderWidth > 0) {
            ctx->SetStrokePaint(IsFocused() ? style.focusedColor : style.borderColor);
            ctx->SetStrokeWidth(IsFocused() ? style.borderWidth + 1 : style.borderWidth);
            ctx->DrawRoundedRectangle(drawBounds, style.cornerRadius);
        }

    }

    void UltraCanvasButton::Arrange(const Rect2Df& finalRect, const CSSLayout::LayoutContext& ctx) {
        // The engine sizes/places us (finalBounds) from the measure pass; we just
        // lay out the internal sub-rects (text/icon/split sections) in local
        // coordinates against the final size.
        UltraCanvasUIElement::Arrange(finalRect, ctx);
        CalculateLayout();
    }

// ===== MAIN RENDER METHOD =====
    void UltraCanvasButton::Render(IRenderContext* ctx, const Rect2Df& dirtyRect) {
        // A layout that read the width or min-width before the button
        // measured its text (a flex row's base size and minimum) gets the
        // fitted width on the next pass. Once per minimum: a parent that
        // forces a narrower box (a fixed grid column) must not be asked
        // again on every frame.
        bool relayout = FitWidthToText(ctx);
        // A parent that read the width before the pass grew it (a flex
        // row's base size, a row sized to its content) lays the button out
        // at the width it had; one more pass reads the grown one. Once: that
        // pass grows nothing, so it asks for none.
        if (grewDuringLayout) {
            grewDuringLayout = false;
            relayout = true;
        }
        if (fitMinWidth > 0.f && GetWidth() + 0.5f < fitMinWidth && relayoutForMinWidth != fitMinWidth) {
            relayoutForMinWidth = fitMinWidth;
            relayout = true;
        }
        if (relayout) InvalidateLayout();
        if (style.splitStyle.enabled) {
            DrawSplitButton(ctx);
        } else {
            // Regular button rendering
            Color bgColor, textColor;
            GetCurrentColors(bgColor, textColor);

            // Local draw box, inset by the shadow offset. Do not mutate finalBounds.
            Rect2Df bounds = GetLocalBounds();
            bounds.width  -= style.shadowOffset.x;
            bounds.height -= style.shadowOffset.y;

            // Draw shadow if enabled and not pressed
            if (style.hasShadow && GetPrimaryState() != ElementState::Pressed) {
                Rect2Df shadowBounds = bounds;
                shadowBounds.x += style.shadowOffset.x;
                shadowBounds.y += style.shadowOffset.y;

                ctx->DrawFilledRectangle(shadowBounds, style.shadowColor, 0,
                                         Colors::Transparent, style.cornerRadius);
            }

            // Draw button background
            ctx->DrawFilledRectangle(bounds, bgColor, IsFocused() ? style.borderWidth + 1 : style.borderWidth,
                                     (IsFocused() ? style.focusedColor : style.borderColor), style.cornerRadius);

            // Optional background gradient overlay (e.g. "unsaved" indicator)
            if (!style.backgroundGradient.empty()) {
                ctx->PushState();
                auto pattern = ctx->CreateLinearGradientPattern(
                        bounds.x, bounds.y, bounds.x, bounds.y + bounds.height,
                        style.backgroundGradient);
                if (style.cornerRadius > 0) {
                    ctx->RoundedRect(bounds.x, bounds.y, bounds.width, bounds.height, style.cornerRadius);
                } else {
                    ctx->Rect(bounds.x, bounds.y, bounds.width, bounds.height);
                }
                ctx->SetFillPaint(pattern);
                ctx->FillPathPreserve();
                ctx->ClearPath();
                ctx->PopState();
            }

            // Draw icon and text
            DrawIcon(ctx);
            DrawText(ctx);
        }
    }

// ===== CLICK HELPER =====
    void UltraCanvasButton::Click(const UCEvent& event) {
        if (style.splitStyle.enabled) {
            // Determine which section was clicked
            if (IsPointInSecondarySection(event.pointer.x, event.pointer.y)) {
                if (onSecondaryClick) onSecondaryClick();
            } else {
                if (onClick) onClick();
            }
        } else {
            // Regular button click
            if (onClick) onClick();
        }
    }

// ===== EVENT HANDLING =====
    bool UltraCanvasButton::OnEvent(const UCEvent& event) {
        if (IsDisabled() || !IsVisible()) return false;

        switch (event.type) {
            case UCEventType::MouseDown:
            // A rapid second click arrives as a double-click instead of a
            // MouseDown; without treating it as a press, the MouseUp that
            // follows would not fire the click.
            case UCEventType::MouseDoubleClick:
                if (Contains(event.pointer)) {
                    // Right-click opens a context menu (if wired) instead of activating.
                    if (event.button == UCMouseButton::Right) {
                        if (onContextMenu) {
                            onContextMenu(event.pointerWindow.x, event.pointerWindow.y);
                            return true;
                        }
                        return false;
                    }
                    if (event.type == UCEventType::MouseDoubleClick &&
                        event.button == UCMouseButton::Left && onDoubleClick) {
                        onDoubleClick();
                        return true;
                    }
                    if (canToggled && toggleOnRelease) {
                        // Armed only: the release over the button toggles.
                        toggleArmed = true;
                        if (focusOnClick) SetFocus(true);
                        if (onPress) onPress();
                        RequestRedraw();
                        return true;
                    }
                    if (IsPressed() && canToggled) {
                        SetPressed(false);
                    } else {
                        SetPressed(true);
                        if (focusOnClick) SetFocus(true);
                        if (onPress) onPress();
                    }
                    if (canToggled && onToggle) {
                        onToggle(IsPressed());
                    }
                    if (canToggled) NotifyAccessibility(AccessibilityEventType::StateChanged);
                    RequestRedraw();
                    return true;
                }
                break;

            case UCEventType::MouseUp:
                if (toggleArmed) {
                    toggleArmed = false;
                    if (onRelease) onRelease();
                    if (Contains(event.pointer)) {
                        SetPressed(!IsPressed());
                        if (onToggle) onToggle(IsPressed());
                        NotifyAccessibility(AccessibilityEventType::StateChanged);
                    }
                    RequestRedraw();
                    return true;
                }
                if (IsPressed() && !canToggled) {
                    bool wasInside = Contains(event.pointer);
                    SetPressed(false);
                    if (onRelease) onRelease();
                    if (wasInside) {
                        Click(event);
                    }
                    RequestRedraw();
                    return true;
                }
                break;

            case UCEventType::MouseMove:
                if (!IsPressed()) {
                    bool inside = Contains(event.pointer);
                    SetHovered(inside);
                }
                return false;
                break;

            case UCEventType::MouseEnter:
                if (!IsPressed()) {
                    SetHovered(true);
                    if (onHoverEnter) onHoverEnter();
                } else if (canToggled && onHoverEnter) {
                    // A toggle that is on stays pressed between clicks: the
                    // pointer coming over it is a hover like any other (a
                    // taskbar's button of the active window shows its
                    // previews). A push button held down is not.
                    onHoverEnter();
                }
                return true;

            case UCEventType::MouseLeave:
                SetHovered(false);
                if (onHoverLeave) onHoverLeave();
                return true;

            case UCEventType::KeyDown:
                if (IsFocused() && (event.virtualKey == UCKeys::Space || event.virtualKey == UCKeys::Return)) {
                    // With a modifier it is somebody's shortcut, not this press.
                    if (event.meta || event.ctrl || event.alt) return false;
                    pressedByKey = true;
                    SetPressed(true);
                    if (onPress) onPress();
                    return true;
                }
                break;

            case UCEventType::KeyUp:
                if (IsFocused() && IsPressed() && pressedByKey &&
                    (event.virtualKey == UCKeys::Space || event.virtualKey == UCKeys::Return)) {
                    pressedByKey = false;
                    SetPressed(false);
                    if (onRelease) onRelease();
                    Click(event);
                    return true;
                }
                break;

            default:
                break;
        }

        return false;
    }


    void UltraCanvasButton::ApplyTheme(const UltraCanvasTheme& theme) {
        ButtonStyle themed = ButtonStyle::FromTheme(theme, GetStyle(), themeVariant);
        // A size or family set by hand (SetFontSize, SetFont) stays: the
        // colours follow the look, the type the application chose does not
        // jump to the body size.
        if (fontSizeByHand) {
            themed.fontSize = style.fontSize;
            themed.fontStyle.fontSize = style.fontStyle.fontSize;
        }
        if (fontFamilyByHand) {
            themed.fontFamily = style.fontFamily;
            themed.fontStyle.fontFamily = style.fontStyle.fontFamily;
        }
        SetStyle(themed);
    }

    ButtonStyle ButtonStyle::FromTheme(const UltraCanvasTheme& theme, const ButtonStyle& base, ButtonVariant variant) {
        ButtonStyle s = base;
        const ThemeRoles& r = theme.roles;
        // the interface font at the body size; the weight stays the style's
        const FontStyle body = theme.Font(ThemeTextRole::Body);
        s.fontFamily = body.fontFamily;
        s.fontSize = static_cast<float>(body.fontSize);
        s.fontStyle.fontFamily = body.fontFamily;
        s.fontStyle.fontSize = body.fontSize;
        s.focusedColor = r.focus;
        s.disabledTextColor = r.inkFaint;
        switch (variant) {
            case ButtonVariant::Ghost:
                s.normalColor = Colors::Transparent;
                s.hoverColor = theme.Role("button.ghost-hover", r.hover);
                s.pressedColor = theme.Role("button.ghost-pressed", r.pressed);
                s.disabledColor = Colors::Transparent;
                s.borderColor = Colors::Transparent;
                s.normalTextColor = s.hoverTextColor = s.pressedTextColor = r.ink;
                break;
            case ButtonVariant::Primary:
                s.normalColor = theme.Role("button.primary", r.accent);
                s.hoverColor = theme.Role("button.primary-hover", r.accentHover);
                s.pressedColor = s.hoverColor;
                s.disabledColor = r.panel;
                s.borderColor = Colors::Transparent;
                s.normalTextColor = s.hoverTextColor = s.pressedTextColor = theme.Role("button.on-primary", r.onAccent);
                break;
            case ButtonVariant::Selected:
                s.normalColor = theme.Role("button.selected", r.accentSoft);
                s.hoverColor = s.normalColor;
                s.pressedColor = theme.Role("button.ghost-pressed", r.pressed);
                s.disabledColor = Colors::Transparent;
                s.borderColor = Colors::Transparent;
                // The accent as the label where it reads on the soft fill (the
                // Dark preset's light blue, 4.3:1); a dark host accent under a
                // dark look does not (navy on its own tint), the ink then.
                s.normalTextColor = s.hoverTextColor = s.pressedTextColor = theme.Role("button.on-selected",
                        UltraCanvasTheme::Contrast(r.accent, s.normalColor) >= 3.0 ? r.accent : r.ink);
                break;
            default:
                s.normalColor = r.raised;
                s.hoverColor = r.hover;
                s.pressedColor = r.pressed;
                s.disabledColor = r.panel;
                s.borderColor = r.lineStrong;
                s.normalTextColor = s.hoverTextColor = s.pressedTextColor = r.ink;
                break;
        }
        return s;
    }
} // namespace UltraCanvas
