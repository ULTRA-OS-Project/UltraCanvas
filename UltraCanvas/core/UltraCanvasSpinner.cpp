// core/UltraCanvasSpinner.cpp
// Platform-independent spinner / spin-button component implementation.
// Version: 1.9.0 - one frame around the field and its buttons, with the theme's corners and focus line
// Version: 1.8.0 - SpinnerLayout::DropdownRight, SetDropdownValues, SetUpdateWhileTyping; a double click
//                  types into a numeric field whose click opens the list, as documented
// Version: 1.7.1 - the step buttons' glyph follows the text size (glyphSize is its extent at a
//                  12-size text): at Windows' smaller body text the arrows stood as tall as the digits
// Version: 1.7.0 - a Decimal value as the person's language writes it ("2,5"): shown, typed (either key
//                  is the decimal point) and read back (UltraLocalisation::FormatNumber / ParseNumber)
// Version: 1.6.0 - SpinnerLayout::FieldOnly: the field takes the whole control, no buttons
// Version: 1.5.0 - onStepsFinished: once per run of steps (held button or key, wheel)
// Version: 1.4.0 - SetSnapToStep(false): a Decimal value keeps its own places off the step grid
// Version: 1.3.0 - the value list opens anchored to the field: above it when there is
//                  no room below, never over it
// Version: 1.2.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework

#include "UltraCanvasSpinner.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasControlFrame.h"
#include "UltraCanvasMenu.h"
#include "UltraLocalisation/UltraLocalisation.h"
#include <algorithm>
#include <cstdio>
#include <cmath>
#include <sstream>
#include <utility>

namespace UltraCanvas {

    UltraCanvasSpinner::UltraCanvasSpinner(const std::string& identifier,
                                           float x, float y, float w, float h)
            : UltraCanvasUIElement(identifier, x, y, w, h) {
        mouseCursor = UCMouseCursor::Default;
        ApplyThemeIfFollowing();
    }

    UltraCanvasSpinner::~UltraCanvasSpinner() {
        // The run and repeat timers capture `this`.
        CancelStepRunTimer();
        StopButtonRepeat();
    }

// ===================================================================
// VALUE MODEL
// ===================================================================

    void UltraCanvasSpinner::SetRange(double minVal, double maxVal) {
        if (minVal > maxVal) std::swap(minVal, maxVal);
        minValue = minVal;
        maxValue = maxVal;
        // Re-clamp the current value into the new range.
        ApplyValue(value, false);
    }

    void UltraCanvasSpinner::SetValue(double newValue) {
        ApplyValue(newValue, false);
    }

    void UltraCanvasSpinner::SetDecimals(int d) {
        decimals = std::max(0, d);
        if (decimals > 0 && valueType == SpinnerValueType::Integer) {
            valueType = SpinnerValueType::Decimal;
        }
        RequestRedraw();
    }

    void UltraCanvasSpinner::SetValueType(SpinnerValueType type) {
        valueType = type;
        if (type == SpinnerValueType::Integer) decimals = 0;
        if (type == SpinnerValueType::List) {
            // Keep the range locked to the list bounds.
            minValue = 0.0;
            maxValue = listItems.empty() ? 0.0 : static_cast<double>(listItems.size() - 1);
            step = 1.0;
        }
        RequestRedraw();
    }

    void UltraCanvasSpinner::StepBy(double steps) {
        double delta = (valueType == SpinnerValueType::List ? 1.0 : step) * steps;
        ApplyValue(value + delta, true);
    }

    double UltraCanvasSpinner::ClampWrap(double v) const {
        if (maxValue <= minValue) return minValue;
        if (wrap) {
            double span = maxValue - minValue;
            if (valueType == SpinnerValueType::List || valueType == SpinnerValueType::Integer) {
                // Integer wrap over an inclusive range of (span+1) slots.
                double slots = span + 1.0;
                double rel = std::fmod(v - minValue, slots);
                if (rel < 0) rel += slots;
                return minValue + rel;
            }
            // Continuous wrap.
            double rel = std::fmod(v - minValue, span);
            if (rel < 0) rel += span;
            return minValue + rel;
        }
        return std::max(minValue, std::min(maxValue, v));
    }

    double UltraCanvasSpinner::SnapToStep(double v) const {
        if (valueType == SpinnerValueType::List || valueType == SpinnerValueType::Integer) {
            return std::llround(v);
        }
        if (!snapToStep) {
            const double scale = std::pow(10.0, decimals);
            return std::round(v * scale) / scale;
        }
        if (step > 0.0) {
            double steps = std::round((v - minValue) / step);
            v = minValue + steps * step;
        }
        // Guard against floating drift beyond the range after snapping.
        return v;
    }

    void UltraCanvasSpinner::ApplyValue(double newValue, bool interactive) {
        double snapped = SnapToStep(newValue);
        double clamped = ClampWrap(snapped);
        // After a wrap the snapped value can still land off-grid at the far end;
        // re-snap once more so wrapped values stay on the step grid.
        clamped = ClampWrap(SnapToStep(clamped));

        bool changed = std::abs(clamped - value) > 1e-9;
        value = clamped;

        if (changed) {
            if (interactive) stepRunOpen = true;
            if (interactive && onValueChanging) onValueChanging(value);
            if (onValueChanged) onValueChanged(value);
            if (valueType == SpinnerValueType::List && onSelectionChanged) {
                onSelectionChanged(GetSelectedIndex(), GetSelectedText());
            }
            NotifyAccessibility(AccessibilityEventType::ValueChanged);
        }
        RequestRedraw();
    }

    bool UltraCanvasSpinner::GetAccessibleRange(AccessibleRange& range) const {
        range.value = value;
        range.minimum = minValue;
        range.maximum = maxValue;
        range.step = valueType == SpinnerValueType::List ? 1.0 : step;
        range.readOnly = IsDisabled();
        return true;
    }

    bool UltraCanvasSpinner::SetAccessibleValue(double newValue) {
        if (IsDisabled()) return false;
        ApplyValue(newValue, true);
        return true;
    }

    std::string UltraCanvasSpinner::GetAccessibleValueText() const {
        return GetDisplayText();
    }

// ===================================================================
// LIST MODE
// ===================================================================

    void UltraCanvasSpinner::SetListItems(const std::vector<std::string>& items) {
        listItems = items;
        valueType = SpinnerValueType::List;
        minValue = 0.0;
        maxValue = listItems.empty() ? 0.0 : static_cast<double>(listItems.size() - 1);
        step = 1.0;
        value = std::min(value, maxValue);
        value = std::max(0.0, value);
        RequestRedraw();
    }

    void UltraCanvasSpinner::AddListItem(const std::string& item) {
        listItems.push_back(item);
        if (valueType == SpinnerValueType::List) {
            maxValue = static_cast<double>(listItems.size() - 1);
        }
        RequestRedraw();
    }

    void UltraCanvasSpinner::ClearListItems() {
        listItems.clear();
        if (valueType == SpinnerValueType::List) {
            minValue = maxValue = value = 0.0;
        }
        RequestRedraw();
    }

    void UltraCanvasSpinner::SetSelectedIndex(int index) {
        SetValue(static_cast<double>(index));
    }

    int UltraCanvasSpinner::GetSelectedIndex() const {
        if (listItems.empty()) return -1;
        return static_cast<int>(std::llround(value));
    }

    std::string UltraCanvasSpinner::GetSelectedText() const {
        int idx = GetSelectedIndex();
        if (idx < 0 || idx >= static_cast<int>(listItems.size())) return "";
        return listItems[idx];
    }

// ===================================================================
// DISPLAY / FORMATTING
// ===================================================================

    void UltraCanvasSpinner::SetEditable(bool enabled) {
        allowTextEditing = enabled;
        if (!enabled && editing) CancelEditing();
    }

    std::string UltraCanvasSpinner::FormatNumber(double v) const {
        if (formatter) return formatter(v);
        if (valueType == SpinnerValueType::List) return GetSelectedText();

        char buffer[64];
        if (valueType == SpinnerValueType::Integer || decimals <= 0) {
            std::snprintf(buffer, sizeof(buffer), "%lld",
                          static_cast<long long>(std::llround(v)));
        } else {
            // As the person's language writes it ("2,5" in German), not grouped
            // - the field is also where the number is typed.
            return UltraLocalisation::FormatNumber(v, decimals, false);
        }
        return std::string(buffer);
    }

    std::string UltraCanvasSpinner::GetDisplayText() const {
        std::string body = FormatNumber(value);
        if (body.empty() && !placeholder.empty()) return placeholder;
        return prefix + body + suffix;
    }

    std::string UltraCanvasSpinner::FormatValueForDisplay(double v) const {
        // FormatNumber() reports the *current* selection in List mode, so the
        // list index has to be resolved explicitly here; numeric / formatter
        // modes format the passed value directly.
        std::string body;
        if (valueType == SpinnerValueType::List) {
            int idx = static_cast<int>(std::llround(v));
            if (idx >= 0 && idx < static_cast<int>(listItems.size())) {
                body = listItems[idx];
            }
        } else {
            body = FormatNumber(v);
        }
        return prefix + body + suffix;
    }

// ===================================================================
// GEOMETRY (element-local coordinates; ctx is translated to our origin)
// ===================================================================

    Rect2Di UltraCanvasSpinner::GetFieldRect(const Rect2Di& b) const {
        float t = style.buttonThickness;
        if (layout == SpinnerLayout::FieldOnly) return b;
        if (layout == SpinnerLayout::SidesHorizontal) {
            return Rect2Di(b.x + t, b.y, b.width - 2 * t, b.height);
        }
        // UpDownRight, DropdownRight: buttons take a column on the right.
        return Rect2Di(b.x, b.y, b.width - t, b.height);
    }

    Rect2Di UltraCanvasSpinner::GetIncButtonRect(const Rect2Di& b) const {
        float t = style.buttonThickness;
        if (layout == SpinnerLayout::SidesHorizontal) {
            // Increment button on the right.
            return Rect2Di(b.x + b.width - t, b.y, t, b.height);
        }
        // Up button = top half of the right column.
        int half = b.height / 2;
        return Rect2Di(b.x + b.width - t, b.y, t, half);
    }

    Rect2Di UltraCanvasSpinner::GetDecButtonRect(const Rect2Di& b) const {
        float t = style.buttonThickness;
        if (layout == SpinnerLayout::SidesHorizontal) {
            // Decrement button on the left.
            return Rect2Di(b.x, b.y, t, b.height);
        }
        // Down button = bottom half of the right column.
        int half = b.height / 2;
        return Rect2Di(b.x + b.width - t, b.y + half, t, b.height - half);
    }

    Rect2Di UltraCanvasSpinner::GetDropButtonRect(const Rect2Di& b) const {
        float t = style.buttonThickness;
        return Rect2Di(b.x + b.width - t, b.y, t, b.height);
    }

    UltraCanvasSpinner::Part UltraCanvasSpinner::HitTest(const Point2Di& p) const {
        Rect2Di b = GetLocalBounds();
        if (HasDropButton() && GetDropButtonRect(b).Contains(p)) return Part::DropButton;
        if (HasButtons()) {
            if (GetIncButtonRect(b).Contains(p)) return Part::IncButton;
            if (GetDecButtonRect(b).Contains(p)) return Part::DecButton;
        }
        if (GetFieldRect(b).Contains(p))     return Part::Field;
        return Part::NonePart;
    }

// ===================================================================
// TEXT EDITING
// ===================================================================

    void UltraCanvasSpinner::BeginEditing() {
        if (!IsEditableNumeric()) return;
        if (!editing) valueBeforeEditing = value;
        editing = true;
        editBuffer = FormatNumber(value);   // seed with current value (no prefix/suffix)
        // The seeded text starts out "selected": the first keystroke replaces
        // it, matching how a native spin box behaves when you focus/click it.
        editBufferFresh = true;
        RequestRedraw();
    }

    void UltraCanvasSpinner::CommitEditing() {
        if (!editing) return;
        editing = false;
        const std::string typed = std::exchange(editBuffer, std::string());
        // The seed untouched is no change, whatever its shown places round off.
        const bool untouched = std::exchange(editBufferFresh, false);
        if (!typed.empty() && !untouched) {
            // Either "2,5" or "2.5"; unparseable input reverts to the previous value.
            double parsed = 0.0;
            if (UltraLocalisation::ParseNumber(typed, parsed)) ApplyValue(parsed, false);
        }
        if (onEditingFinished) onEditingFinished();
        RequestRedraw();
    }

    void UltraCanvasSpinner::CancelEditing() {
        if (!editing) return;
        editing = false;
        editBufferFresh = false;
        editBuffer.clear();
        if (updateWhileTyping) {
            // What the typing applied so far is taken back.
            ApplyValue(valueBeforeEditing, false);
            if (onEditingFinished) onEditingFinished();
        }
        RequestRedraw();
    }

    // A number on its way to being one ("-", "0,") or outside the range (the
    // "1" of "12" where the least is 10) waits for the next key; what is
    // still out of range at the end is clamped by CommitEditing.
    void UltraCanvasSpinner::ApplyTypedValue() {
        if (!updateWhileTyping || !editing || editBuffer.empty()) return;
        double parsed = 0.0;
        if (!UltraLocalisation::ParseNumber(editBuffer, parsed)) return;
        if (parsed < minValue || parsed > maxValue) return;
        ApplyValue(parsed, false);
    }

// ===================================================================
// VALUE DROPDOWN (optional combobox-style value picker)
// ===================================================================

    void UltraCanvasSpinner::SetDropdownEnabled(bool enabled) {
        if (dropdownEnabled == enabled) return;
        dropdownEnabled = enabled;
        if (!enabled && dropdownOpen) CloseValueDropdown();
        RequestRedraw();
    }

    void UltraCanvasSpinner::SetDropdownValues(const std::vector<double>& values) {
        dropdownValues = values;
    }

    void UltraCanvasSpinner::ToggleValueDropdown() {
        if (dropdownOpen) CloseValueDropdown();
        else              OpenValueDropdown();
    }

    int UltraCanvasSpinner::DropdownItemCount() const {
        if (valueType == SpinnerValueType::List) {
            return static_cast<int>(listItems.size());
        }
        if (!dropdownValues.empty()) return static_cast<int>(dropdownValues.size());
        if (maxValue < minValue) return 0;
        double s = (valueType == SpinnerValueType::Integer) ? std::max(1.0, step) : step;
        if (s <= 0.0) return -1;   // no usable grid
        long long n = static_cast<long long>(std::floor((maxValue - minValue) / s + 1e-9)) + 1;
        if (n <= 0) return 0;
        if (n > kMaxDropdownItems) return -1;   // too many to list
        return static_cast<int>(n);
    }

    void UltraCanvasSpinner::OpenValueDropdown() {
        UltraCanvasWindowBase* win = GetWindow();
        if (!win) return;

        int count = DropdownItemCount();
        if (count <= 0) return;   // nothing to show, or too many grid values

        if (!valueMenu) {
            valueMenu = std::make_shared<UltraCanvasMenu>(GetIdentifier() + "_ValueMenu");
            valueMenu->SetMenuType(MenuType::PopupMenu);
            valueMenu->onMenuClosed = [this]() {
                dropdownOpen = false;
                RequestRedraw();
            };
            // Radio items don't self-close the popup, so close on any pick.
            valueMenu->onItemSelected = [this](int) { CloseValueDropdown(); };
        }

        valueMenu->Clear();
        double s = (valueType == SpinnerValueType::Integer) ? std::max(1.0, step) : step;
        const bool ownValues = valueType != SpinnerValueType::List && !dropdownValues.empty();
        // Values of its own are marked when they are the value, not when near it.
        const double eps = ownValues ? 1e-6
                         : (valueType == SpinnerValueType::Decimal && s > 0.0) ? s * 0.5 : 0.5;
        for (int i = 0; i < count; ++i) {
            double v = (valueType == SpinnerValueType::List)
                           ? static_cast<double>(i)
                     : ownValues ? SnapToStep(dropdownValues[static_cast<size_t>(i)])
                           : SnapToStep(minValue + i * s);
            if (ownValues && (v < minValue || v > maxValue)) continue;
            bool checked = std::abs(v - value) < eps;
            valueMenu->AddItem(MenuItemData::Radio(
                    FormatValueForDisplay(v), /*group*/ 1, checked,
                    [this, v]() { SetValue(v); }));
        }

        Point2Df origin = GetPositionInWindow();
        Rect2Df local   = GetLocalBounds();
        Rect2Di field(static_cast<int>(origin.x), static_cast<int>(origin.y),
                      static_cast<int>(local.width), static_cast<int>(local.height));

        PopupElementSettings settings;
        settings.popupOwner = shared_from_this();
        settings.closeByEscapeKey = true;
        settings.closeByClickOutside = true;

        dropdownOpen = true;
        valueMenu->OpenMenuAnchored(field, *win, settings, 0);
        RequestRedraw();
    }

    void UltraCanvasSpinner::CloseValueDropdown() {
        if (valueMenu && dropdownOpen) {
            valueMenu->CloseMenu();
        }
        dropdownOpen = false;
    }

// ===================================================================
// RENDERING
// ===================================================================

    void UltraCanvasSpinner::Render(IRenderContext* ctx, const Rect2Df& /*dirtyRect*/) {
        Rect2Di bounds = GetLocalBounds();

        // One box: the field and its buttons lie side by side inside one
        // frame, cut to its corners, with a hairline between them.
        const Rect2Dd box(bounds.x, bounds.y, bounds.width, bounds.height);
        const double radius = ThemeCorners(style.cornerRadius, box.width, box.height);
        ctx->PushState();
        if (radius > 0) ctx->ClipRoundedRectangle(box, radius, radius, radius, radius);
        RenderField(GetFieldRect(bounds), ctx);
        if (HasDropButton()) RenderDropButton(GetDropButtonRect(bounds), ctx);
        if (HasButtons()) {
            RenderButton(GetIncButtonRect(bounds), Part::IncButton, true,  ctx);
            RenderButton(GetDecButtonRect(bounds), Part::DecButton, false, ctx);
        }
        ctx->PopState();

        ControlFrame frame;
        frame.border = style.borderColor;
        frame.borderWidth = style.borderWidth;
        frame.radius = style.cornerRadius;
        frame.focused = IsFocused();
        frame.focusColor = style.focusBorderColor;
        DrawControlFrame(ctx, box, frame);
    }

    void UltraCanvasSpinner::RenderField(const Rect2Di& fieldRect, IRenderContext* ctx) {
        Color bg = IsDisabled() ? style.disabledBackgroundColor : style.backgroundColor;
        ctx->DrawFilledRectangle(fieldRect, bg, 0.0f);

        // Text to draw: live edit buffer while editing, otherwise formatted value.
        std::string text = editing ? editBuffer : GetDisplayText();
        bool isPlaceholder = (!editing && text == placeholder && FormatNumber(value).empty());

        ctx->SetFontStyle(style.fontStyle);
        Color txtColor = IsDisabled() ? style.disabledTextColor : style.textColor;
        if (isPlaceholder) txtColor = style.disabledTextColor;
        ctx->SetTextPaint(txtColor);

        Point2Di textSize = ctx->GetTextDimension(text);
        int innerLeft  = fieldRect.x + static_cast<int>(style.textPaddingH);
        int innerRight = fieldRect.x + fieldRect.width - static_cast<int>(style.textPaddingH);
        // Centre the capitals on the field, as the framework's other single-line text is.
        int textY = ctx->TextTopCentredOnCaps(fieldRect, style.fontStyle);

        int textX = innerLeft;
        switch (textAlignment) {
            case TextAlignment::Center:
                textX = fieldRect.x + (fieldRect.width - textSize.x) / 2;
                break;
            case TextAlignment::Right:
                textX = innerRight - textSize.x;
                break;
            default:
                textX = innerLeft;
                break;
        }
        // Keep text within the field's padded area.
        textX = std::max(innerLeft, textX);

        ctx->DrawText(text, Point2Di(textX, textY));

        // Caret at the end of the edit buffer.
        if (editing && IsFocused()) {
            int caretX = std::min(textX + textSize.x + 1, innerRight);
            int caretTop = fieldRect.y + 3;
            int caretBottom = fieldRect.y + fieldRect.height - 3;
            ctx->SetStrokePaint(style.caretColor);
            ctx->SetStrokeWidth(1.0f);
            ctx->DrawLine(Point2Di(caretX, caretTop), Point2Di(caretX, caretBottom));
        }
    }

    Color UltraCanvasSpinner::CurrentButtonColor(Part part) const {
        if (IsDisabled()) return style.buttonDisabledColor;
        // A button whose value cannot move any further reads as disabled.
        if (!wrap) {
            if (part == Part::IncButton && value >= maxValue) return style.buttonDisabledColor;
            if (part == Part::DecButton && value <= minValue) return style.buttonDisabledColor;
        }
        if (pressedPart == part || (part == Part::DropButton && dropdownOpen)) return style.buttonPressedColor;
        if (hoveredPart == part) return style.buttonHoverColor;
        return style.buttonColor;
    }

    // A button's face, with the hairline that parts it from the field and
    // from the button above it; the spinner's own frame is its outer edge.
    void UltraCanvasSpinner::RenderButtonFace(const Rect2Di& rect, Part part, IRenderContext* ctx) {
        ctx->DrawFilledRectangle(rect, CurrentButtonColor(part), 0.0f);
        const double line = style.borderWidth;
        if (line <= 0) return;
        const double side = rect.x > 0 ? rect.x : rect.x + rect.width - line;
        ctx->DrawFilledRectangle(Rect2Dd(side, rect.y, line, rect.height), style.buttonBorderColor, 0.0f);
        if (rect.y > 0) {
            ctx->DrawFilledRectangle(Rect2Dd(rect.x, rect.y, rect.width, line), style.buttonBorderColor, 0.0f);
        }
    }

    void UltraCanvasSpinner::RenderButton(const Rect2Di& rect, Part part,
                                          bool isIncrement, IRenderContext* ctx) {
        RenderButtonFace(rect, part, ctx);

        bool atLimit = !wrap &&
                       ((isIncrement && value >= maxValue) ||
                        (!isIncrement && value <= minValue));
        Color glyphColor = (IsDisabled() || atLimit) ? style.glyphDisabledColor : style.glyphColor;
        RenderGlyph(rect, isIncrement, glyphColor, ctx);
    }

    // The arrow that opens the value list: the step buttons' downward glyph,
    // whichever glyph they have (a "-" would say something else).
    void UltraCanvasSpinner::RenderDropButton(const Rect2Di& rect, IRenderContext* ctx) {
        RenderButtonFace(rect, Part::DropButton, ctx);
        const SpinnerButtonGlyph steps = style.glyph;
        if (steps == SpinnerButtonGlyph::PlusMinus) style.glyph = SpinnerButtonGlyph::Triangle;
        RenderGlyph(rect, false, IsDisabled() ? style.glyphDisabledColor : style.glyphColor, ctx);
        style.glyph = steps;
    }

    void UltraCanvasSpinner::RenderGlyph(const Rect2Di& rect, bool isIncrement,
                                         const Color& color, IRenderContext* ctx) {
        int cx = rect.x + rect.width / 2;
        int cy = rect.y + rect.height / 2;
        // In proportion to the number beside it: glyphSize is the glyph's
        // extent at the default 12-size text and follows the field's text
        // size from there. At a fixed 8 px the arrows stood as tall as the
        // digits where the body text is smaller (Windows, 9) and read as the
        // heaviest thing in the field. Whole pixels, so the edges stay
        // crisp, and never past the button.
        const float textSize = style.fontStyle.fontSize > 0 ? static_cast<float>(style.fontStyle.fontSize) : 12.0f;
        const float room = static_cast<float>(std::min(rect.width, rect.height)) - 4.0f;
        float h = std::round(style.glyphSize * textSize / 12.0f / 2.0f);
        h = std::max(2.0f, std::min(h, std::floor(room / 2.0f)));

        // Direction the glyph points: vertical for the stacked layout,
        // horizontal for the side-button layout.
        bool horizontal = (layout == SpinnerLayout::SidesHorizontal);

        ctx->SetFillPaint(color);
        ctx->SetStrokePaint(color);
        ctx->SetStrokeWidth(1.5f);

        switch (style.glyph) {
            case SpinnerButtonGlyph::PlusMinus: {
                // Horizontal bar (always present), plus a vertical bar for increment.
                ctx->DrawLine(Point2Dd(cx - h, cy), Point2Dd(cx + h, cy));
                if (isIncrement) {
                    ctx->DrawLine(Point2Dd(cx, cy - h), Point2Dd(cx, cy + h));
                }
                break;
            }
            case SpinnerButtonGlyph::Chevron: {
                if (horizontal) {
                    int dir = isIncrement ? 1 : -1;   // right / left
                    ctx->DrawLine(Point2Dd(cx - dir * h, cy - h), Point2Dd(cx + dir * h, cy));
                    ctx->DrawLine(Point2Dd(cx + dir * h, cy),     Point2Dd(cx - dir * h, cy + h));
                } else {
                    int dir = isIncrement ? -1 : 1;   // up / down (y grows downward)
                    ctx->DrawLine(Point2Dd(cx - h, cy - dir * h), Point2Dd(cx, cy + dir * h));
                    ctx->DrawLine(Point2Dd(cx, cy + dir * h),     Point2Dd(cx + h, cy - dir * h));
                }
                break;
            }
            case SpinnerButtonGlyph::Triangle:
            default: {
                std::vector<Point2Dd> tri;
                if (horizontal) {
                    if (isIncrement) {   // pointing right
                        tri = { Point2Dd(cx - h, cy - h), Point2Dd(cx + h, cy), Point2Dd(cx - h, cy + h) };
                    } else {             // pointing left
                        tri = { Point2Dd(cx + h, cy - h), Point2Dd(cx - h, cy), Point2Dd(cx + h, cy + h) };
                    }
                } else {
                    if (isIncrement) {   // pointing up
                        tri = { Point2Dd(cx, cy - h), Point2Dd(cx + h, cy + h), Point2Dd(cx - h, cy + h) };
                    } else {             // pointing down
                        tri = { Point2Dd(cx, cy + h), Point2Dd(cx - h, cy - h), Point2Dd(cx + h, cy - h) };
                    }
                }
                ctx->FillLinePath(tri);
                break;
            }
        }
    }

// ===================================================================
// EVENT HANDLING
// ===================================================================

    bool UltraCanvasSpinner::OnEvent(const UCEvent& event) {
        if (!IsVisible() || IsDisabled()) return false;

        if (UltraCanvasUIElement::OnEvent(event)) return true;

        switch (event.type) {
            case UCEventType::MouseDown:        return HandleMouseDown(event);
            case UCEventType::MouseUp:          return HandleMouseUp(event);
            case UCEventType::MouseMove:        return HandleMouseMove(event);
            case UCEventType::MouseWheel:       return HandleWheel(event);
            case UCEventType::KeyDown:          return HandleKeyDown(event);
            case UCEventType::KeyUp:            return HandleKeyUp(event);
            case UCEventType::MouseDoubleClick:
                // A rapid second click arrives as a double-click instead of a
                // MouseDown; on the arrow buttons every click must step.
                if (HitTest(event.pointer) == Part::Field) {
                    // Where the first click opened the list, the second closes
                    // it and types instead.
                    if (dropdownOpen && IsEditableNumeric()) CloseValueDropdown();
                    BeginEditing();
                    return true;
                }
                return HandleMouseDown(event);
            case UCEventType::MouseEnter:
                SetHovered(true);
                return true;
            case UCEventType::MouseLeave:
                SetHovered(false);
                hoveredPart = Part::NonePart;
                pressedPart = Part::NonePart;
                StopButtonRepeat();
                EndStepRun();
                RequestRedraw();
                return true;
            case UCEventType::FocusLost:
                if (editing) CommitEditing();
                StopButtonRepeat();
                EndStepRun();
                return false;
            default:
                break;
        }
        return false;
    }

    bool UltraCanvasSpinner::HandleMouseDown(const UCEvent& event) {
        Part part = HitTest(event.pointer);
        if (part == Part::NonePart) return false;

        SetFocus(true);
        pressedPart = part;
        hoveredPart = part;   // a press without a move before it is on the part too
        // The run lasts while the button is held: no timer ends it.
        CancelStepRunTimer();

        if (part == Part::IncButton) {
            if (editing) CommitEditing();
            StepBy(1.0);
            StartButtonRepeat();
        } else if (part == Part::DecButton) {
            if (editing) CommitEditing();
            StepBy(-1.0);
            StartButtonRepeat();
        } else if (part == Part::DropButton) {
            if (editing) CommitEditing();
            ToggleValueDropdown();
        } else if (part == Part::Field) {
            // With a button of its own for the list, a field to type in is
            // typed in; one that takes no text opens the list anywhere.
            if (HasDropButton() ? !IsEditableNumeric() : dropdownEnabled) {
                // Combobox-style: the field click toggles the value dropdown.
                if (editing) CommitEditing();
                ToggleValueDropdown();
            } else if (IsEditableNumeric()) {
                if (dropdownOpen) CloseValueDropdown();
                BeginEditing();
            }
        }
        RequestRedraw();
        return true;
    }

    bool UltraCanvasSpinner::HandleMouseUp(const UCEvent& /*event*/) {
        if (pressedPart == Part::NonePart) return false;
        pressedPart = Part::NonePart;
        StopButtonRepeat();
        EndStepRun();
        RequestRedraw();
        return true;
    }

    bool UltraCanvasSpinner::HandleMouseMove(const UCEvent& event) {
        Part part = HitTest(event.pointer);
        // Cursor: text caret over an editable field, arrow over the buttons.
        // A dropdown-enabled field opens a popup on click, so it keeps the
        // default arrow rather than an editing caret.
        mouseCursor = (part == Part::Field && IsEditableNumeric() && (!dropdownEnabled || HasDropButton()))
                          ? UCMouseCursor::Text : UCMouseCursor::Default;
        if (part != hoveredPart) {
            hoveredPart = part;
            RequestRedraw();
        }
        return part != Part::NonePart;
    }

    bool UltraCanvasSpinner::HandleWheel(const UCEvent& event) {
        if (!IsHovered() && !IsFocused()) return false;
        if (event.wheelDelta == 0) return false;
        if (editing) CommitEditing();
        StepBy(event.wheelDelta > 0 ? 1.0 : -1.0);
        // A wheel has no release: the run ends when it rests.
        EndStepRunAfter(500);
        return true;
    }

    bool UltraCanvasSpinner::HandleKeyDown(const UCEvent& event) {
        if (!IsFocused()) return false;
        // Alt+Down opens the list (and closes it), as in any combo box.
        if (event.alt && (event.virtualKey == UCKeys::Down || event.virtualKey == UCKeys::Up) &&
            (HasDropButton() || dropdownEnabled)) {
            if (editing) CommitEditing();
            ToggleValueDropdown();
            return true;
        }
        // The open list has the arrows and Return: they move through it and
        // choose, rather than step the value behind it.
        if (dropdownOpen && valueMenu) {
            switch (event.virtualKey) {
                case UCKeys::Up: case UCKeys::Down: case UCKeys::Return: case UCKeys::NumPadEnter: {
                    UCEvent key = event;
                    if (key.virtualKey == UCKeys::NumPadEnter) key.virtualKey = UCKeys::Return;
                    auto menu = valueMenu;   // a choice may take this spinner away
                    return menu->OnEvent(key);
                }
                default: break;
            }
        }
        if (IsStepKey(event.virtualKey)) CancelStepRunTimer();

        switch (event.virtualKey) {
            case UCKeys::Up:
            case UCKeys::Right:
                if (editing) CommitEditing();
                StepBy(1.0);
                return true;
            case UCKeys::Down:
            case UCKeys::Left:
                if (editing) CommitEditing();
                StepBy(-1.0);
                return true;
            case UCKeys::PageUp:
                if (editing) CommitEditing();
                ApplyValue(value + (valueType == SpinnerValueType::List ? 1.0 : pageStep), true);
                return true;
            case UCKeys::PageDown:
                if (editing) CommitEditing();
                ApplyValue(value - (valueType == SpinnerValueType::List ? 1.0 : pageStep), true);
                return true;
            case UCKeys::Home:
                if (editing) CancelEditing();
                ApplyValue(minValue, true);
                return true;
            case UCKeys::End:
                if (editing) CancelEditing();
                ApplyValue(maxValue, true);
                return true;
            case UCKeys::Return:
            case UCKeys::NumPadEnter:
                if (editing) CommitEditing();
                return true;
            case UCKeys::Escape:
                if (editing) { CancelEditing(); return true; }
                return false;
            case UCKeys::Backspace:
                if (editing) {
                    if (editBufferFresh) {
                        // Backspace over the "selected" seed clears it entirely.
                        editBuffer.clear();
                        editBufferFresh = false;
                        RequestRedraw();
                        return true;
                    }
                    if (!editBuffer.empty()) {
                        editBuffer.pop_back();
                        ApplyTypedValue();
                        RequestRedraw();
                        return true;
                    }
                }
                return false;
            default:
                return HandleKeyChar(event);
        }
        return false;
    }

    bool UltraCanvasSpinner::HandleKeyChar(const UCEvent& event) {
        if (!IsFocused() || !IsEditableNumeric()) return false;

        char c = event.character;
        bool isDigit = (c >= '0' && c <= '9');
        // Either key is the decimal point; the field shows the language's.
        bool isDot   = ((c == '.' || c == ',') && valueType == SpinnerValueType::Decimal &&
                        editBuffer.find_first_of(".,") == std::string::npos);
        bool isSign  = ((c == '-' || c == '+') && editBuffer.empty() && minValue < 0);

        if (!isDigit && !isDot && !isSign) return false;
        if (dropdownOpen) CloseValueDropdown();   // typed instead of chosen

        if (!editing) {
            valueBeforeEditing = value;
            editing = true;
            editBuffer.clear();   // typing starts a fresh value
        } else if (editBufferFresh) {
            // The seeded value was "selected"; the first keystroke replaces it.
            editBuffer.clear();
        }
        editBufferFresh = false;
        if (isDot) editBuffer += UltraLocalisation::DecimalSeparator();
        else editBuffer.push_back(c);
        ApplyTypedValue();
        RequestRedraw();
        return true;
    }

    bool UltraCanvasSpinner::HandleKeyUp(const UCEvent& event) {
        if (!IsStepKey(event.virtualKey) || !stepRunOpen) return false;
        // A held key's repeats are presses only, on every platform (the
        // Linux backend turns on X11's detectable auto-repeat), so its
        // release is the end of the run.
        EndStepRun();
        return true;
    }

// ===================================================================
// STEP RUNS
// ===================================================================

    bool UltraCanvasSpinner::IsStepKey(UCKeys key) {
        switch (key) {
            case UCKeys::Up: case UCKeys::Down: case UCKeys::Left: case UCKeys::Right:
            case UCKeys::PageUp: case UCKeys::PageDown: case UCKeys::Home: case UCKeys::End:
                return true;
            default:
                return false;
        }
    }

    void UltraCanvasSpinner::CancelStepRunTimer() {
        if (stepRunTimer == InvalidTimerId) return;
        if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(stepRunTimer);
        stepRunTimer = InvalidTimerId;
    }

    void UltraCanvasSpinner::EndStepRun() {
        CancelStepRunTimer();
        if (!stepRunOpen) return;
        stepRunOpen = false;
        if (onStepsFinished) onStepsFinished(value);
    }

    void UltraCanvasSpinner::EndStepRunAfter(unsigned int ms) {
        CancelStepRunTimer();
        if (!stepRunOpen) return;
        auto* app = UltraCanvasApplication::GetInstance();
        if (!app) { EndStepRun(); return; }
        stepRunTimer = app->StartTimer(ms, false, [this](TimerId) {
            stepRunTimer = InvalidTimerId;
            EndStepRun();
        });
    }

    void UltraCanvasSpinner::StartButtonRepeat() {
        StopButtonRepeat();
        if (repeatDelayMs == 0 || repeatIntervalMs == 0) return;
        auto* app = UltraCanvasApplication::GetInstance();
        if (!app) return;
        repeatTimer = app->StartTimer(repeatDelayMs, false, [this](TimerId) {
            repeatTimer = InvalidTimerId;
            RepeatHeldButton();
            if (pressedPart != Part::IncButton && pressedPart != Part::DecButton) return;
            if (auto* a = UltraCanvasApplication::GetInstance())
                repeatTimer = a->StartTimer(repeatIntervalMs, true, [this](TimerId) { RepeatHeldButton(); });
        });
    }

    void UltraCanvasSpinner::StopButtonRepeat() {
        if (repeatTimer == InvalidTimerId) return;
        if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(repeatTimer);
        repeatTimer = InvalidTimerId;
    }

    // One repeat of the held button; none while the pointer has slid off
    // it (the press still holds, so sliding back on carries on).
    void UltraCanvasSpinner::RepeatHeldButton() {
        if (pressedPart != Part::IncButton && pressedPart != Part::DecButton) { StopButtonRepeat(); return; }
        if (IsDisabled() || !IsVisible()) { StopButtonRepeat(); return; }
        if (hoveredPart != pressedPart) return;
        StepBy(pressedPart == Part::IncButton ? 1.0 : -1.0);
        RequestRedraw();
    }

    bool UltraCanvasSpinner::SetFocus(bool focus) {
        bool result = UltraCanvasUIElement::SetFocus(focus);
        if (!focus && editing) CommitEditing();
        RequestRedraw();
        return result;
    }

// ===== THE THEME =====
    SpinnerVisualStyle SpinnerVisualStyle::FromTheme(const UltraCanvasTheme& theme, const SpinnerVisualStyle& base) {
        SpinnerVisualStyle s = base;
        const ThemeRoles& r = theme.roles;
        const FontStyle body = theme.Font(ThemeTextRole::Body);
        s.fontStyle.fontFamily = body.fontFamily;
        s.fontStyle.fontSize = body.fontSize;
        s.backgroundColor = r.well;
        s.disabledBackgroundColor = r.panel;
        s.borderColor = r.lineStrong;
        s.focusBorderColor = r.focus;
        s.textColor = r.ink;
        s.disabledTextColor = r.inkFaint;
        s.caretColor = r.ink;
        s.buttonColor = r.raised;
        s.buttonHoverColor = r.hover;
        s.buttonPressedColor = r.pressed;
        s.buttonDisabledColor = r.panel;
        s.buttonBorderColor = r.line;
        s.glyphColor = r.inkMuted;
        s.glyphDisabledColor = r.inkFaint;
        return s;
    }

} // namespace UltraCanvas
