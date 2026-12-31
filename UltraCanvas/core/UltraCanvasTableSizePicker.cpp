// core/UltraCanvasTableSizePicker.cpp
// The grid a new table's size is picked on: hover to light rows × columns,
// click to pick; shown as a popup under a button.
// Version: 1.1.0 - the corners are the theme's
// Version: 1.0.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework

#include "UltraCanvasTableSizePicker.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasTooltipManager.h"
#include "UltraCanvasWindow.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cmath>

namespace UltraCanvas {

    namespace {
        // The picker is never narrower than this, so the label ("15 × 20
        // table") has its room under a small grid.
        constexpr float kMinimumWidth = 140.0f;
    }

    UltraCanvasTableSizePicker::UltraCanvasTableSizePicker(const std::string& identifier,
                                                           float x, float y, float w, float h)
            : UltraCanvasUIElement(identifier, x, y, w, h) {
        sizedByHost = w > 0.0f || h > 0.0f;
        mouseCursor = UCMouseCursor::Hand;
        ApplyThemeIfFollowing();
        ApplyGridSize();
    }

    UltraCanvasTableSizePicker::~UltraCanvasTableSizePicker() = default;

// ===================================================================
// THE GRID
// ===================================================================

    void UltraCanvasTableSizePicker::SetStartSize(int rows, int columns) {
        startRows = std::clamp(rows, 1, maximumRows);
        startColumns = std::clamp(columns, 1, maximumColumns);
        Reset();
    }

    void UltraCanvasTableSizePicker::SetMaximumSize(int rows, int columns) {
        maximumRows = std::max(1, rows);
        maximumColumns = std::max(1, columns);
        startRows = std::min(startRows, maximumRows);
        startColumns = std::min(startColumns, maximumColumns);
        if (gridRows > maximumRows || gridColumns > maximumColumns) Reset();
    }

    void UltraCanvasTableSizePicker::Reset() {
        gridRows = startRows;
        gridColumns = startColumns;
        pressedInside = false;
        SetHighlight(0, 0);
        ApplyGridSize();
    }

    int UltraCanvasTableSizePicker::RoomForColumns() const {
        if (!IsOpen()) return maximumColumns;
        const UltraCanvasWindowBase* win = GetWindow();
        if (!win) return maximumColumns;
        const float room = static_cast<float>(win->GetWidth()) - 2.0f * (style.borderWidth + style.padding) + style.cellGap;
        const int fit = static_cast<int>(std::floor(room / Step()));
        return std::max(startColumns, std::min(maximumColumns, fit));
    }

    int UltraCanvasTableSizePicker::RoomForRows() const {
        if (!IsOpen()) return maximumRows;
        const UltraCanvasWindowBase* win = GetWindow();
        if (!win) return maximumRows;
        // On the side of the anchor it opened on.
        const float side = placedAbove ? anchorRect.y
                                       : static_cast<float>(win->GetHeight()) - (anchorRect.y + anchorRect.height);
        const float room = side - 2.0f * (style.borderWidth + style.padding) - style.labelHeight + style.cellGap;
        const int fit = static_cast<int>(std::floor(room / Step()));
        return std::max(startRows, std::min(maximumRows, fit));
    }

    void UltraCanvasTableSizePicker::GrowFor(int rows, int columns) {
        // The size itself, and one more row or column once it reaches the
        // last one, so the pointer always has a square to move on to.
        int wantRows = std::max(gridRows, rows >= gridRows ? rows + 1 : rows);
        int wantColumns = std::max(gridColumns, columns >= gridColumns ? columns + 1 : columns);
        wantRows = std::max(gridRows, std::min(wantRows, RoomForRows()));
        wantColumns = std::max(gridColumns, std::min(wantColumns, RoomForColumns()));
        if (wantRows == gridRows && wantColumns == gridColumns) return;
        gridRows = wantRows;
        gridColumns = wantColumns;
        ApplyGridSize();
    }

    Size2Df UltraCanvasTableSizePicker::GetPreferredSize() const {
        const float edge = 2.0f * (style.borderWidth + style.padding);
        const float width = edge + gridColumns * style.cellSize + (gridColumns - 1) * style.cellGap;
        const float height = edge + gridRows * style.cellSize + (gridRows - 1) * style.cellGap + style.labelHeight;
        return Size2Df(std::max(kMinimumWidth, width), height);
    }

    void UltraCanvasTableSizePicker::ApplyGridSize() {
        if (!sizedByHost) SetElementSize(GetPreferredSize());
        if (IsOpen()) PlacePopup();
        RequestRedraw();
    }

    Rect2Df UltraCanvasTableSizePicker::CellRect(int row, int column) const {
        const float origin = style.borderWidth + style.padding;
        return Rect2Df(origin + column * Step(), origin + row * Step(), style.cellSize, style.cellSize);
    }

    bool UltraCanvasTableSizePicker::SizeAt(const Point2Df& local, int& rows, int& columns) const {
        if (!GetLocalBounds().Contains(local)) return false;
        const float origin = style.borderWidth + style.padding;
        const float gridWidth = gridColumns * Step() - style.cellGap;
        const float gridHeight = gridRows * Step() - style.cellGap;
        const float gx = local.x - origin, gy = local.y - origin;
        // The padding round the grid counts as its edge squares; the label
        // under it, and the room beside a grid narrower than the label, as
        // none.
        if (gx > gridWidth + style.padding || gy > gridHeight + style.padding) return false;
        columns = std::clamp(static_cast<int>(std::floor(gx / Step())) + 1, 1, gridColumns);
        rows = std::clamp(static_cast<int>(std::floor(gy / Step())) + 1, 1, gridRows);
        return true;
    }

// ===================================================================
// THE SIZE
// ===================================================================

    void UltraCanvasTableSizePicker::SetHighlight(int rows, int columns) {
        rows = std::clamp(rows, 0, maximumRows);
        columns = std::clamp(columns, 0, maximumColumns);
        if (rows == 0 || columns == 0) rows = columns = 0;
        else GrowFor(rows, columns);
        rows = std::min(rows, gridRows);
        columns = std::min(columns, gridColumns);
        if (rows == litRows && columns == litColumns) return;
        litRows = rows;
        litColumns = columns;
        RequestRedraw();
        NotifyAccessibility(AccessibilityEventType::ValueChanged);
        if (onHighlightChanged) onHighlightChanged(litRows, litColumns);
    }

    std::string UltraCanvasTableSizePicker::GetSizeText() const {
        if (!HasHighlight()) return Tr("Insert table");
        return TrF("{0} × {1} table", litRows, litColumns);
    }

    bool UltraCanvasTableSizePicker::Pick() {
        if (!HasHighlight()) return false;
        const int rows = litRows, columns = litColumns;
        // The window lets go of an open popup as it closes it.
        auto keep = shared_from_this();
        if (IsOpen()) {
            if (UltraCanvasWindowBase* win = GetWindow()) {
                picking = true;
                win->ClosePopup(*this, ClosePopupReason::Manual);
                picking = false;
            }
        }
        if (onPick) onPick(rows, columns);
        return true;
    }

// ===================================================================
// AS A POPUP
// ===================================================================

    void UltraCanvasTableSizePicker::PlacePopup() {
        const UltraCanvasWindowBase* win = GetWindow();
        if (!win) return;
        const Size2Df size = GetPreferredSize();
        const float windowWidth = static_cast<float>(win->GetWidth());
        float x = anchorRect.x;
        if (x + size.width > windowWidth) x = std::max(0.0f, windowWidth - size.width);
        const float y = placedAbove ? anchorRect.y - size.height : anchorRect.y + anchorRect.height;
        SetElementAbsolutePosition(Point2Df(std::round(x), std::round(std::max(0.0f, y))));
    }

    void UltraCanvasTableSizePicker::OpenBelow(UltraCanvasUIElement& anchor) {
        UltraCanvasWindowBase* win = anchor.GetWindow();
        if (!win) return;
        if (IsOpen()) {
            if (UltraCanvasWindowBase* open = GetWindow()) open->ClosePopup(*this, ClosePopupReason::Manual);
        }
        Reset();
        UltraCanvasUIElement* focused = win->GetFocusedElement();
        focusBefore = focused ? focused->weak_from_this() : std::weak_ptr<UltraCanvasUIElement>();

        // Below the anchor; above it when only there is room for the grid.
        anchorRect = anchor.GetBoundsInWindow();
        const Size2Df size = GetPreferredSize();
        const float windowHeight = static_cast<float>(win->GetHeight());
        const float below = windowHeight - (anchorRect.y + anchorRect.height);
        placedAbove = size.height > below && anchorRect.y >= size.height;
        if (!sizedByHost) SetElementSize(size);
        const float windowWidth = static_cast<float>(win->GetWidth());
        float x = anchorRect.x;
        if (x + GetWidth() > windowWidth) x = std::max(0.0f, windowWidth - GetWidth());
        const float y = placedAbove ? anchorRect.y - GetHeight() : anchorRect.y + anchorRect.height;

        PopupElementSettings settings;
        settings.popupOwner = anchor.weak_from_this();
        settings.closeByEscapeKey = true;
        settings.closeByClickOutside = true;
        UltraCanvasTooltipManager::HideTooltip();
        win->OpenPopup(Point2Di(static_cast<int>(std::round(x)), static_cast<int>(std::round(y))), *this, settings);
        // The arrow keys and Enter are the grid's while it is up.
        SetFocus(true);
        RequestRedraw();
    }

    void UltraCanvasTableSizePicker::Close() {
        if (!IsOpen()) return;
        if (UltraCanvasWindowBase* win = GetWindow()) win->ClosePopup(*this, ClosePopupReason::Manual);
    }

    void UltraCanvasTableSizePicker::Toggle(UltraCanvasUIElement& anchor) {
        if (IsOpen()) Close();
        else OpenBelow(anchor);
    }

    void UltraCanvasTableSizePicker::AttachTo(UltraCanvasButton& button) {
        auto picker = std::static_pointer_cast<UltraCanvasTableSizePicker>(shared_from_this());
        // The button raw: the click that runs this is the button's own.
        button.onClick = [picker, anchor = &button]() { picker->Toggle(*anchor); };
    }

    void UltraCanvasTableSizePicker::OnPopupClosed(ClosePopupReason reason) {
        pressedInside = false;
        // The keyboard back where it was.
        if (auto before = focusBefore.lock()) {
            if (before.get() != this && before->GetWindow()) before->SetFocus(true);
        }
        focusBefore.reset();
        if (!picking && onCancel) onCancel();
        UltraCanvasUIElement::OnPopupClosed(reason);
    }

    PopupShadow UltraCanvasTableSizePicker::GetPopupShadow() const {
        PopupShadow shadow;
        shadow.color = Color(0, 0, 0, 56);
        shadow.blur = 12;
        shadow.offset = Point2Di(0, 3);
        shadow.cornerRadius = ThemeCorners(style.cornerRadius);
        return shadow;
    }

// ===================================================================
// APPEARANCE
// ===================================================================

    void UltraCanvasTableSizePicker::SetStyle(const TableSizePickerStyle& s) {
        StyleSetByHand();
        style = s;
        ApplyGridSize();
    }

    void UltraCanvasTableSizePicker::ApplyTheme(const UltraCanvasTheme& theme) {
        SetStyle(TableSizePickerStyle::FromTheme(theme, style));
    }

    TableSizePickerStyle TableSizePickerStyle::FromTheme(const UltraCanvasTheme& theme, const TableSizePickerStyle& base) {
        TableSizePickerStyle s = base;
        const ThemeRoles& r = theme.roles;
        s.background = r.raised;
        s.border = r.lineStrong;
        s.cellFill = r.well;
        s.cellBorder = r.lineStrong;
        s.litFill = r.accentSoft;
        s.litBorder = r.accent;
        s.text = r.ink;
        s.font = theme.Font(ThemeTextRole::Body);
        return s;
    }

    std::string UltraCanvasTableSizePicker::GetAccessibleName() const {
        if (!GetAccessibleNameOverride().empty()) return GetAccessibleNameOverride();
        return Tr("Insert table");
    }

    std::string UltraCanvasTableSizePicker::GetAccessibleValueText() const {
        if (!HasHighlight()) return std::string();
        return TrF("{0} rows, {1} columns", litRows, litColumns);
    }

// ===================================================================
// RENDERING
// ===================================================================

    void UltraCanvasTableSizePicker::Render(IRenderContext* ctx, const Rect2Df& /*dirtyRect*/) {
        if (!IsVisible()) return;
        // Drawn in element-local coordinates: the context is at its top-left.
        const Rect2Df b(0, 0, GetWidth(), GetHeight());
        ctx->PushState();
        ctx->DrawFilledRectangle(Rect2Dd(b.x, b.y, b.width, b.height), style.background, style.borderWidth,
                                 style.border, ThemeCorners(style.cornerRadius, b.width, b.height));
        for (int row = 0; row < gridRows; ++row) {
            for (int column = 0; column < gridColumns; ++column) {
                const Rect2Df r = CellRect(row, column);
                const bool lit = row < litRows && column < litColumns;
                ctx->DrawFilledRectangle(Rect2Dd(r.x, r.y, r.width, r.height), lit ? style.litFill : style.cellFill,
                                         1.0f, lit ? style.litBorder : style.cellBorder, 1.0f);
            }
        }
        const float origin = style.borderWidth + style.padding;
        const float gridBottom = origin + gridRows * Step() - style.cellGap;
        ctx->SetFontStyle(style.font);
        ctx->SetTextPaint(style.text);
        ctx->SetTextAlignment(TextAlignment::Center);
        ctx->SetTextVerticalAlignment(VerticalAlignment::Middle);
        ctx->DrawTextInRect(GetSizeText(), Rect2Dd(origin, gridBottom, b.width - 2.0f * origin, style.labelHeight));
        ctx->PopState();
    }

// ===================================================================
// EVENTS
// ===================================================================

    bool UltraCanvasTableSizePicker::OnEvent(const UCEvent& event) {
        if (!IsVisible() || IsDisabled()) return false;
        if (UltraCanvasUIElement::OnEvent(event)) return true;

        const Point2Df local(static_cast<float>(event.pointer.x), static_cast<float>(event.pointer.y));
        int rows = 0, columns = 0;
        switch (event.type) {
            case UCEventType::MouseMove:
                if (!SizeAt(local, rows, columns)) return false;
                SetHighlight(rows, columns);
                return true;
            // A quick second press comes as a double-click.
            case UCEventType::MouseDown:
            case UCEventType::MouseDoubleClick:
                if (event.button != UCMouseButton::Left || !SizeAt(local, rows, columns)) return false;
                if (!IsOpen()) SetFocus(true);
                SetHighlight(rows, columns);
                pressedInside = true;
                return true;
            case UCEventType::MouseUp: {
                if (event.button != UCMouseButton::Left) return false;
                const bool pressed = pressedInside;
                pressedInside = false;
                if (!pressed || !SizeAt(local, rows, columns)) return false;
                SetHighlight(rows, columns);
                Pick();
                return true;
            }
            case UCEventType::KeyDown:
                return HandleKeyDown(event);
            default:
                break;
        }
        return false;
    }

    bool UltraCanvasTableSizePicker::HandleKeyDown(const UCEvent& event) {
        const bool none = !HasHighlight();
        int rows = litRows, columns = litColumns;
        switch (event.virtualKey) {
            case UCKeys::Left:
                if (none) rows = columns = 1;
                else columns = std::max(1, columns - 1);
                break;
            case UCKeys::Right:
                if (none) rows = columns = 1;
                else columns += 1;
                break;
            case UCKeys::Up:
                if (none) rows = columns = 1;
                else rows = std::max(1, rows - 1);
                break;
            case UCKeys::Down:
                if (none) rows = columns = 1;
                else rows += 1;
                break;
            case UCKeys::Home:
                rows = columns = 1;
                break;
            case UCKeys::Return:
            case UCKeys::NumPadEnter:
                Pick();
                return true;
            case UCKeys::Escape:
                if (IsOpen()) {
                    Close();
                } else {
                    SetHighlight(0, 0);
                    if (onCancel) onCancel();
                }
                return true;
            default:
                return false;
        }
        SetHighlight(rows, columns);
        return true;
    }

} // namespace UltraCanvas
