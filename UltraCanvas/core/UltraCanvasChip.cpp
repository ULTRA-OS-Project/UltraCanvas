// core/UltraCanvasChip.cpp
// Platform-independent chip and tag-input implementation.
// Version: 1.2.0 - the tag input's corners and focus line are the theme's (ControlFrame)
// Version: 1.1.1 - Space and Return with Super, Ctrl or Alt held do not flip a filter chip; no key
//                  with one of them held types into a tag input
// Version: 1.1.0 - a chip, and a row of a tag input, as tall as its text needs (ChipStyle::RowHeight)
// Version: 1.0.3 - TagInput made without a height starts at OneRowHeight(), in the
//                  layout's size.height too
// Version: 1.0.2 - TagInput grows inside a layout: its height in the layout too
// Version: 1.0.1
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework

#include "UltraCanvasChip.h"
#include "UltraCanvasControlFrame.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasUtils.h"
#include <algorithm>
#include <cctype>
#include <cmath>

namespace UltraCanvas {

// ===================================================================
// ChipStyle
// ===================================================================

    float ChipStyle::RowHeight() const {
        // A line of the text (points at the text engine's 96 per inch) and
        // 3 px over and under: 27 at the default 12 pt, under the default 28.
        const double points = fontStyle.fontSize > 0 ? fontStyle.fontSize : 12.0;
        const float needed = static_cast<float>(std::ceil(points * 96.0 / 72.0 * 1.3)) + 6.0f;
        return std::max(height, needed);
    }

    float ChipStyle::CornerRadiusFor(float drawnHeight) const {
        const bool pill = cornerRadius >= height / 2.0f;
        return pill ? drawnHeight / 2.0f : std::min(cornerRadius, drawnHeight / 2.0f);
    }

// ===================================================================
// UltraCanvasChip
// ===================================================================

    UltraCanvasChip::UltraCanvasChip(const std::string& identifier,
                                     float x, float y, float w, float h)
            : UltraCanvasUIElement(identifier, x, y, w, h) {
        mouseCursor = UCMouseCursor::Default;
        if (h <= 0) SetHeight(style.RowHeight());
        ApplyThemeIfFollowing();
    }

    void UltraCanvasChip::SetIcon(const std::string& path) {
        iconPath = path;
        iconImage = path.empty() ? nullptr : UCImage::Get(path);
        InvalidateLayout();
        RequestRedraw();
    }

    void UltraCanvasChip::SetSelected(bool s) {
        if (selected == s) return;
        selected = s;
        if (onSelectedChanged) onSelectedChanged(selected);
        RequestRedraw();
    }

    float UltraCanvasChip::GetPreferredWidth(IRenderContext* ctx) const {
        ctx->SetFontStyle(style.fontStyle);
        float w = style.paddingH;
        if (iconImage) w += style.iconSize + style.spacing;
        w += ctx->GetTextDimension(label).x;
        if (closable) w += style.spacing + style.closeSize;
        w += style.paddingH;
        return w;
    }

    float UltraCanvasChip::ContentWidthForLayout() const {
        if (IRenderContext* rc = GetRenderContext()) {
            return GetPreferredWidth(rc);
        }
        // No render context yet (measured before the window's first frame):
        // approximate the text width from the font size so the chip still
        // gets a usable, non-zero size.
        float fs = static_cast<float>(style.fontStyle.fontSize > 0 ? style.fontStyle.fontSize : 12.0);
        float w = style.paddingH * 2.0f + static_cast<float>(label.size()) * fs * 0.6f;
        if (iconImage) w += style.iconSize + style.spacing;
        if (closable)  w += style.spacing + style.closeSize;
        return w;
    }

    Size2Df UltraCanvasChip::MeasureOwnContent(std::optional<float> definiteContentWidth,
                                               const CSSLayout::LayoutContext& /*ctx*/) {
        float w = definiteContentWidth.has_value() ? std::max(0.0f, *definiteContentWidth)
                                                   : ContentWidthForLayout();
        return Size2Df(w, style.RowHeight());
    }

    void UltraCanvasChip::ComputeIntrinsicSizes(const CSSLayout::LayoutContext& /*ctx*/) {
        const float padH = static_cast<float>(GetTotalPaddingHorizontal() + GetTotalBorderHorizontal());
        const float padV = static_cast<float>(GetTotalPaddingVertical()   + GetTotalBorderVertical());
        const float w = ContentWidthForLayout();
        // Border-box units, matching the protocol (see UltraCanvasLabel).
        intrinsic.valid = true;
        intrinsic.minContentWidth  = intrinsic.maxContentWidth  = w + padH;
        intrinsic.minContentHeight = intrinsic.maxContentHeight = style.RowHeight() + padV;
    }

    Rect2Df UltraCanvasChip::CloseRect() const {
        if (!closable) return Rect2Df(0, 0, 0, 0);
        Rect2Df b = GetLocalBounds();
        float cs = style.closeSize;
        return Rect2Df(b.width - style.paddingH - cs, (b.height - cs) / 2.0f, cs, cs);
    }

    void UltraCanvasChip::Render(IRenderContext* ctx, const Rect2Df& /*dirtyRect*/) {
        if (autoWidth) {
            float pw = GetPreferredWidth(ctx);
            if (std::abs(pw - GetWidth()) > 0.5f) SetWidth(pw);
        }
        Rect2Df b = GetLocalBounds();
        bool disabled = IsDisabled();
        bool sel = selectable && selected;

        Color fill, txt = style.textColor;
        if (disabled)          { fill = style.disabledFillColor; txt = style.disabledTextColor; }
        else if (sel)          { fill = style.selectedFillColor; txt = style.selectedTextColor; }
        else if (IsPressed())  { fill = style.pressedFillColor; }
        else if (IsHovered())  { fill = style.hoverFillColor; }
        else                   { fill = style.fillColor; }

        float radius = style.CornerRadiusFor(b.height);

        if (variant == ChipVariant::Filled) {
            ctx->DrawFilledRectangle(b, fill, sel ? 0.0f : style.borderWidth,
                                     style.borderColor, radius);
        } else { // Outlined
            Color bord = sel ? style.selectedFillColor
                       : (disabled ? style.disabledFillColor : style.borderColor);
            Color obg  = sel ? style.selectedFillColor
                       : (IsHovered() && !disabled ? style.hoverFillColor : Colors::Transparent);
            ctx->DrawFilledRectangle(b, obg, style.borderWidth, bord, radius);
            txt = sel ? style.selectedTextColor
                : (disabled ? style.disabledTextColor : style.textColor);
        }

        float x = b.x + style.paddingH;
        float cy = b.y + b.height / 2.0f;

        if (iconImage) {
            ctx->DrawImage(*iconImage,
                           Rect2Dd(x, cy - style.iconSize / 2.0f, style.iconSize, style.iconSize),
                           ImageFitMode::Contain);
            x += style.iconSize + style.spacing;
        }

        ctx->SetFontStyle(style.fontStyle);
        ctx->SetTextPaint(txt);
        Point2Di ts = ctx->GetTextDimension(label);
        ctx->DrawText(label, Point2Di(static_cast<int>(x), static_cast<int>(cy - ts.y / 2.0f)));

        if (closable) {
            Rect2Df cr = CloseRect();
            Point2Dd cc(cr.x + cr.width / 2.0f, cr.y + cr.height / 2.0f);
            if (closeHovered && !disabled) {
                ctx->SetFillPaint(style.closeHoverBg);
                ctx->FillCircle(cc, cr.width / 2.0f);
            }
            Color xc = disabled ? style.disabledTextColor
                     : (closeHovered ? style.closeHoverColor
                        : (variant == ChipVariant::Outlined ? txt : style.closeColor));
            float p = cr.width * 0.28f;
            ctx->SetStrokePaint(xc);
            ctx->SetStrokeWidth(1.6f);
            ctx->DrawLine(Point2Dd(cr.x + p, cr.y + p),
                          Point2Dd(cr.x + cr.width - p, cr.y + cr.height - p));
            ctx->DrawLine(Point2Dd(cr.x + cr.width - p, cr.y + p),
                          Point2Dd(cr.x + p, cr.y + cr.height - p));
        }
    }

    bool UltraCanvasChip::OnEvent(const UCEvent& event) {
        if (!IsVisible() || IsDisabled()) return false;
        if (UltraCanvasUIElement::OnEvent(event)) return true;

        Point2Df p(static_cast<float>(event.pointer.x), static_cast<float>(event.pointer.y));

        switch (event.type) {
            case UCEventType::MouseDown:
                if (closable && CloseRect().Contains(p)) {
                    if (onClose) onClose();
                    return true;
                }
                SetPressed(true);
                return true;
            case UCEventType::MouseUp: {
                bool was = IsPressed();
                SetPressed(false);
                if (was && GetLocalBounds().Contains(p) &&
                    !(closable && CloseRect().Contains(p))) {
                    if (selectable) SetSelected(!selected);
                    if (onClick) onClick();
                }
                return true;
            }
            case UCEventType::MouseMove: {
                bool ch = closable && CloseRect().Contains(p);
                if (ch != closeHovered) { closeHovered = ch; RequestRedraw(); }
                mouseCursor = (ch || onClick || selectable) ? UCMouseCursor::Hand
                                                            : UCMouseCursor::Default;
                return true;
            }
            case UCEventType::MouseEnter:
                SetHovered(true);
                return true;
            case UCEventType::MouseLeave:
                SetHovered(false);
                SetPressed(false);
                closeHovered = false;
                RequestRedraw();
                return true;
            case UCEventType::KeyDown:
                if (selectable && IsFocused() && !event.ctrl && !event.alt && !event.meta &&
                    (event.virtualKey == UCKeys::Space || event.virtualKey == UCKeys::Return)) {
                    SetSelected(!selected);
                    return true;
                }
                break;
            default:
                break;
        }
        return false;
    }

// ===================================================================
// UltraCanvasTagInput
// ===================================================================

    UltraCanvasTagInput::UltraCanvasTagInput(const std::string& identifier,
                                             float x, float y, float w, float h)
            : UltraCanvasUIElement(identifier, x, y, w, h) {
        mouseCursor = UCMouseCursor::Text;
        // No height given: one row of chips, in the layout too (size.height),
        // so a field in a flex container is as tall on its first frame as it
        // will be after it has measured its chips.
        if (h <= 0) {
            size.height = CSSLayout::Dimension::Px(OneRowHeight());
            SetHeight(OneRowHeight());
        }
        ApplyThemeIfFollowing();
    }

    bool UltraCanvasTagInput::HasTag(const std::string& tag) const {
        return std::find(tags.begin(), tags.end(), tag) != tags.end();
    }

    void UltraCanvasTagInput::FireChanged() {
        if (onTagsChanged) onTagsChanged(tags);
    }

    bool UltraCanvasTagInput::AddTag(const std::string& tag, bool runCallback) {
        std::string t = Trim(tag);
        if (t.empty()) return false;
        if (!allowDuplicates && HasTag(t)) return false;
        if (maxTags > 0 && GetTagCount() >= maxTags) return false;
        if (validator && !validator(t)) return false;
        tags.push_back(t);
        if (runCallback) {
            if (onTagAdded) onTagAdded(t);
            FireChanged();
        }
        RequestRedraw();
        return true;
    }

    void UltraCanvasTagInput::RemoveTag(int index, bool runCallback) {
        if (index < 0 || index >= GetTagCount()) return;
        std::string removed = tags[index];
        tags.erase(tags.begin() + index);
        if (runCallback) {
            if (onTagRemoved) onTagRemoved(removed);
            FireChanged();
        }
        RequestRedraw();
    }

    bool UltraCanvasTagInput::RemoveTag(const std::string& tag, bool runCallback) {
        auto it = std::find(tags.begin(), tags.end(), tag);
        if (it == tags.end()) return false;
        RemoveTag(static_cast<int>(it - tags.begin()), runCallback);
        return true;
    }

    void UltraCanvasTagInput::ClearTags(bool runCallback) {
        if (tags.empty()) return;
        tags.clear();
        if (runCallback) FireChanged();
        RequestRedraw();
    }

    void UltraCanvasTagInput::SetTags(const std::vector<std::string>& newTags) {
        tags = newTags;
        RequestRedraw();
    }

    bool UltraCanvasTagInput::CommitBuffer() {
        std::string t = Trim(editBuffer);
        if (t.empty()) { editBuffer.clear(); RequestRedraw(); return false; }
        if (AddTag(t, true)) {
            editBuffer.clear();
            RequestRedraw();
            return true;
        }
        return false;   // rejected (duplicate / invalid / full) — keep the text
    }

    void UltraCanvasTagInput::ComputeLayout(IRenderContext* ctx) const {
        chipBoxes.clear();
        Rect2Df b = GetLocalBounds();
        const ChipStyle& cs = style.chipStyle;
        float pad = style.padding;
        float innerL = b.x + pad;
        float innerR = b.x + b.width - pad;
        float rowH = cs.RowHeight();
        float x = innerL;
        float y = b.y + pad;

        ctx->SetFontStyle(cs.fontStyle);
        for (int i = 0; i < GetTagCount(); ++i) {
            float tw = ctx->GetTextDimension(tags[i]).x;
            float cw = cs.paddingH + tw + cs.spacing + cs.closeSize + cs.paddingH;
            if (x > innerL && x + cw > innerR) {   // wrap
                x = innerL;
                y += rowH + style.rowSpacing;
            }
            Rect2Df rect(x, y, cw, rowH);
            Rect2Df closeRect(x + cw - cs.paddingH - cs.closeSize,
                              y + (rowH - cs.closeSize) / 2.0f, cs.closeSize, cs.closeSize);
            chipBoxes.push_back({i, rect, closeRect});
            x += cw + style.chipSpacing;
        }

        float remaining = innerR - x;
        if (remaining < style.minInputWidth && x > innerL) {
            x = innerL;
            y += rowH + style.rowSpacing;
            remaining = innerR - x;
        }
        inputRect = Rect2Df(x, y, std::max(remaining, style.minInputWidth), rowH);
        contentHeight = (y + rowH + pad) - b.y;
    }

    void UltraCanvasTagInput::Render(IRenderContext* ctx, const Rect2Df& /*dirtyRect*/) {
        ComputeLayout(ctx);
        Rect2Df b = GetLocalBounds();

        ControlFrame frame;
        frame.face = style.backgroundColor;
        frame.border = style.borderColor;
        frame.borderWidth = style.borderWidth;
        frame.radius = style.cornerRadius;
        frame.focused = IsFocused();
        frame.focusColor = style.focusBorderColor;
        DrawControlFrame(ctx, b, frame);

        const ChipStyle& cs = style.chipStyle;
        for (const auto& box : chipBoxes) {
            float radius = cs.CornerRadiusFor(box.rect.height);
            ctx->DrawFilledRectangle(box.rect, cs.fillColor, cs.borderWidth, cs.borderColor, radius);

            ctx->SetFontStyle(cs.fontStyle);
            ctx->SetTextPaint(cs.textColor);
            Point2Di ts = ctx->GetTextDimension(tags[box.index]);
            ctx->DrawText(tags[box.index],
                          Point2Di(static_cast<int>(box.rect.x + cs.paddingH),
                                   static_cast<int>(box.rect.y + box.rect.height / 2.0f - ts.y / 2.0f)));

            Rect2Df cr = box.closeRect;
            bool hovered = (hoveredChip == box.index);
            Point2Dd cc(cr.x + cr.width / 2.0f, cr.y + cr.height / 2.0f);
            if (hovered) {
                ctx->SetFillPaint(cs.closeHoverBg);
                ctx->FillCircle(cc, cr.width / 2.0f);
            }
            Color xc = hovered ? cs.closeHoverColor : cs.closeColor;
            float p = cr.width * 0.28f;
            ctx->SetStrokePaint(xc);
            ctx->SetStrokeWidth(1.6f);
            ctx->DrawLine(Point2Dd(cr.x + p, cr.y + p),
                          Point2Dd(cr.x + cr.width - p, cr.y + cr.height - p));
            ctx->DrawLine(Point2Dd(cr.x + cr.width - p, cr.y + p),
                          Point2Dd(cr.x + p, cr.y + cr.height - p));
        }

        // Inline editor.
        ctx->SetFontStyle(style.fontStyle);
        float tyc = inputRect.y + inputRect.height / 2.0f;
        bool showPlaceholder = editBuffer.empty() && tags.empty() && !IsFocused();
        if (showPlaceholder) {
            ctx->SetTextPaint(style.placeholderColor);
            Point2Di ps = ctx->GetTextDimension(placeholder);
            ctx->DrawText(placeholder, Point2Di(static_cast<int>(inputRect.x),
                                                static_cast<int>(tyc - ps.y / 2.0f)));
        } else if (!editBuffer.empty()) {
            ctx->SetTextPaint(style.textColor);
            Point2Di es = ctx->GetTextDimension(editBuffer);
            ctx->DrawText(editBuffer, Point2Di(static_cast<int>(inputRect.x),
                                               static_cast<int>(tyc - es.y / 2.0f)));
        }
        if (IsFocused()) {
            int caretX = static_cast<int>(inputRect.x) +
                         (editBuffer.empty() ? 0 : ctx->GetTextDimension(editBuffer).x) + 1;
            ctx->SetStrokePaint(style.caretColor);
            ctx->SetStrokeWidth(1.0f);
            ctx->DrawLine(Point2Dd(caretX, inputRect.y + 4),
                          Point2Dd(caretX, inputRect.y + inputRect.height - 4));
        }

        // Grow to fit wrapped rows - in the layout too: a field in a flex
        // container is given size.height at the next layout pass, which would
        // put the height it was made with straight back.
        if (autoHeight && std::abs(contentHeight - b.height) > 0.5f) {
            size.height = CSSLayout::Dimension::Px(contentHeight);
            SetHeight(contentHeight);
            InvalidateLayout();
            RequestRedraw();
        }
    }

    bool UltraCanvasTagInput::OnEvent(const UCEvent& event) {
        if (!IsVisible() || IsDisabled()) return false;
        if (UltraCanvasUIElement::OnEvent(event)) return true;

        switch (event.type) {
            case UCEventType::MouseDown:  return HandleMouseDown(event);
            case UCEventType::MouseMove:  return HandleMouseMove(event);
            case UCEventType::MouseLeave:
                if (hoveredChip != -1) { hoveredChip = -1; RequestRedraw(); }
                return true;
            case UCEventType::KeyDown:    return HandleKeyDown(event);
            default:
                break;
        }
        return false;
    }

    bool UltraCanvasTagInput::HandleMouseDown(const UCEvent& event) {
        Point2Df p(static_cast<float>(event.pointer.x), static_cast<float>(event.pointer.y));
        if (!GetLocalBounds().Contains(p)) return false;
        SetFocus(true);
        for (const auto& box : chipBoxes) {
            if (box.closeRect.Contains(p)) {
                RemoveTag(box.index, true);
                return true;
            }
        }
        RequestRedraw();
        return true;
    }

    bool UltraCanvasTagInput::HandleMouseMove(const UCEvent& event) {
        Point2Df p(static_cast<float>(event.pointer.x), static_cast<float>(event.pointer.y));
        int nh = -1;
        for (const auto& box : chipBoxes) {
            if (box.closeRect.Contains(p)) { nh = box.index; break; }
        }
        mouseCursor = (nh >= 0) ? UCMouseCursor::Hand : UCMouseCursor::Text;
        if (nh != hoveredChip) { hoveredChip = nh; RequestRedraw(); }
        return true;
    }

    bool UltraCanvasTagInput::HandleKeyDown(const UCEvent& event) {
        if (!IsFocused()) return false;
        switch (event.virtualKey) {
            case UCKeys::Return:
            case UCKeys::NumPadEnter:
                CommitBuffer();
                return true;
            case UCKeys::Backspace:
                if (!editBuffer.empty()) {
                    editBuffer.pop_back();
                    RequestRedraw();
                    return true;
                }
                if (!tags.empty()) {
                    RemoveTag(GetTagCount() - 1, true);
                    return true;
                }
                return false;
            default:
                break;
        }
        // Printable characters are delivered on the KeyDown event itself
        // (event.character / event.text) — the platform layers do not send a
        // separate KeyChar event. Same convention as UltraCanvasTextInput.
        return HandleCharacterInput(event);
    }

    bool UltraCanvasTagInput::HandleCharacterInput(const UCEvent& event) {
        // With Super, Ctrl or Alt held the key is a shortcut, not text.
        if (!IsFocused() || !event.MayTypeText()) return false;
        char c = event.character;
        if (c == '\n' || c == '\r' || c == ',') {   // commit separators
            CommitBuffer();
            return true;
        }
        if (c != 0) {
            if (static_cast<unsigned char>(c) >= 32 && c != 127) {
                editBuffer.push_back(c);
                RequestRedraw();
                return true;
            }
            return false;
        }
        // Multi-byte UTF-8 input: character is 0 and text holds the sequence.
        if (!event.text.empty()) {
            for (char ch : event.text) {
                unsigned char u = static_cast<unsigned char>(ch);
                if (u < 32 || u == 127) return false;   // control sequence — ignore
            }
            editBuffer += event.text;
            RequestRedraw();
            return true;
        }
        return false;
    }


// ===== THE THEME =====
    ChipStyle ChipStyle::FromTheme(const UltraCanvasTheme& theme, const ChipStyle& base) {
        ChipStyle s = base;
        const ThemeRoles& r = theme.roles;
        const FontStyle body = theme.Font(ThemeTextRole::Body);
        s.fontStyle.fontFamily = body.fontFamily;
        s.fontStyle.fontSize = body.fontSize;
        s.fillColor = r.panel;
        s.textColor = r.ink;
        s.borderColor = r.lineStrong;
        s.hoverFillColor = r.hover;
        s.pressedFillColor = r.pressed;
        s.selectedFillColor = r.accent;
        s.selectedTextColor = r.onAccent;
        s.disabledFillColor = r.panel;
        s.disabledTextColor = r.inkFaint;
        s.closeColor = r.inkMuted;
        s.closeHoverColor = r.danger;
        s.closeHoverBg = r.ink.WithAlpha(30);
        return s;
    }

    TagInputStyle TagInputStyle::FromTheme(const UltraCanvasTheme& theme, const TagInputStyle& base) {
        TagInputStyle s = base;
        const ThemeRoles& r = theme.roles;
        const FontStyle body = theme.Font(ThemeTextRole::Body);
        s.fontStyle.fontFamily = body.fontFamily;
        s.fontStyle.fontSize = body.fontSize;
        s.backgroundColor = r.well;
        s.borderColor = r.lineStrong;
        s.focusBorderColor = r.focus;
        s.textColor = r.ink;
        s.placeholderColor = r.inkFaint;
        s.caretColor = r.ink;
        s.chipStyle = ChipStyle::FromTheme(theme, base.chipStyle);
        return s;
    }
} // namespace UltraCanvas
