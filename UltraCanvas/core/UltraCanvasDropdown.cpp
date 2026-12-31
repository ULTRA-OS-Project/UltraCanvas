// core/UltraCanvasDropdown.cpp
// Interactive dropdown/combobox component with icon support and multi-selection
// Uses ListView popup for rendering dropdown items
// The history is in the header (include/UltraCanvasDropdown.h).
// Version: 1.8.0 - the button's corners and one focus line (UltraCanvasControlFrame.h); the open list
//                  as a menu's panel (ListView::SetOpenedLook) with rows of the theme's height
// Version: 1.7.1 - Super+Space, Ctrl+Space and Alt+Space open nothing and tick nothing
// Version: 1.7.0 - the button's text ends in "…" where it does not fit
// Version: 1.6.0 - ForgetDestroyedWindow reaches its popup list, which SetWindow reaches too
// Version: 1.5.0 - SetFontSize: a size set by hand, kept through ApplyTheme
// Version: 1.4.2 - SetSelectedIndex redraws the box: a choice set from outside showed the old one until another redraw
// Version: 1.4.1 - the open list's scroll bar follows the theme (DropdownStyle::FromTheme)
// Version: 1.5.0 - an item's picture from memory, in a box of DropdownStyle::iconWidth; a list of
//                  pictures alone (listShowsText)
// Version: 1.4.0 - icons as masks in the item's text colour (DropdownItem::iconAsMask, SetIconsAsMask)
// Version: 1.3.0 - DropdownItem::fontFamily, prepared in idle slices before the list opens
// Version: 1.2.0 - SetPlaceholderText
// Version: 1.1.0 - the button's text and the rows' are shaped once and kept
// Version: 1.0.4 - type-ahead, the keyboard focus, Return chooses, DropdownItem::tooltip,
//                  DropdownStyle::buttonShowsText
// Version: 1.0.3 - DropdownStyle::FromTheme, ApplyTheme
// Last Modified: 2026-12-31
#include "UltraCanvasDropdown.h"
#include "UltraCanvasControlFrame.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <chrono>
#include "UltraCanvasWindow.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasImage.h"

namespace UltraCanvas {

    // ===== DROPDOWN LIST MODEL =====

    int DropdownListModel::GetRowCount() const {
        return items ? static_cast<int>(items->size()) : 0;
    }

    ListDataValue DropdownListModel::GetData(const ListIndex& index, ListDataRole role) const {
        if (!items || index.row < 0 || index.row >= static_cast<int>(items->size()))
            return std::monostate{};

        const auto& item = (*items)[index.row];

        if (role == ListDataRole::DisplayRole)    return item.text;
        if (role == ListDataRole::DecorationRole) return item.iconPath;
        if (role == ListDataRole::ToolTipRole)    return item.tooltip;
        if (role == DropdownValueRole)            return item.value;
        if (role == DropdownEnabledRole)          return item.enabled ? 1 : 0;
        if (role == DropdownSeparatorRole)        return item.separator ? 1 : 0;
        if (role == DropdownSelectedRole)         return item.selected ? 1 : 0;
        if (role == DropdownFontRole)             return item.fontFamily;
        if (role == DropdownIconMaskRole)         return item.iconAsMask ? 1 : 0;

        return std::monostate{};
    }

    // ===== DROPDOWN ITEM DELEGATE =====

    void DropdownItemDelegate::RenderItem(IRenderContext* ctx, const IListModel* model,
                                          int row, int column,
                                          const ListItemStyleOption& option) {
        if (!style || !model) return;

        // Query item properties from model
        auto sepVal = model->GetData({row, 0}, DropdownSeparatorRole);
        bool isSeparator = (std::get_if<int>(&sepVal) && std::get<int>(sepVal) != 0);

        auto enabledVal = model->GetData({row, 0}, DropdownEnabledRole);
        bool isEnabled = !(std::get_if<int>(&enabledVal) && std::get<int>(enabledVal) == 0);

        // For separator and disabled items, paint over hover/selection background
        if (isSeparator || !isEnabled) {
            if (option.isHovered || option.isSelected) {
                ctx->SetFillPaint(style->listBackgroundColor);
                ctx->FillRectangle(option.rect);
            }
        }

        if (isSeparator) {
            // Draw separator line centered vertically
            int sepY = option.rect.y + option.rect.height / 2;
            ctx->SetStrokePaint(style->listBorderColor);
            ctx->SetStrokeWidth(1.0f);
            ctx->DrawLine(Point2Dd(option.rect.x + 4, sepY),
                         Point2Dd(option.rect.x + option.rect.width - 4, sepY));
            return;
        }

        // Determine text color
        Color textColor = isEnabled ? style->normalTextColor : style->disabledTextColor;

        ctx->SetFontFace(style->fontFamily, FontWeight::Normal, FontSlant::Normal);
        ctx->SetFontSize(style->fontSize);
        ctx->SetTextPaint(textColor);

        int currentX = option.rect.x + 4;

        // Render checkbox for multi-select
        if (multiSelectEnabled) {
            auto selVal = model->GetData({row, 0}, DropdownSelectedRole);
            bool isChecked = (std::get_if<int>(&selVal) && std::get<int>(selVal) != 0);

            Rect2Di checkboxRect(
                currentX,
                option.rect.y + (option.rect.height - static_cast<int>(style->checkboxSize)) / 2,
                static_cast<int>(style->checkboxSize),
                static_cast<int>(style->checkboxSize)
            );
            RenderCheckbox(ctx, isChecked, checkboxRect);
            currentX += static_cast<int>(style->checkboxSize + style->checkboxPadding);
        }

        // Render icon if present: the item's picture, else its icon file
        std::string iconPath = GetStringValue(model->GetData({row, 0}, ListDataRole::DecorationRole));
        std::shared_ptr<UCImage> picture;
        if (auto* dropdownModel = dynamic_cast<const DropdownListModel*>(model)) {
            if (const DropdownItem* item = dropdownModel->ItemAt(row)) picture = item->picture;
        }
        if (picture || !iconPath.empty()) {
            const int boxWidth = static_cast<int>(style->IconBoxWidth());
            Rect2Di iconRect(
                currentX,
                option.rect.y + (option.rect.height - static_cast<int>(style->iconSize)) / 2,
                boxWidth,
                static_cast<int>(style->iconSize)
            );
            auto maskVal = model->GetData({row, 0}, DropdownIconMaskRole);
            const bool asMask = style->iconsAsMask || (std::get_if<int>(&maskVal) && std::get<int>(maskVal) != 0);
            RenderIcon(ctx, iconPath, iconRect, asMask, textColor, picture);
            currentX += static_cast<int>(boxWidth + style->iconPadding);
        }

        // Render text
        TextLayoutKey key;
        if (style->listShowsText && RowKey(model, row, key)) {
            if (row >= static_cast<int>(rowLayouts.size())) rowLayouts.resize(static_cast<size_t>(row) + 1);
            if (ITextLayout* layout = rowLayouts[static_cast<size_t>(row)].Get(ctx, key)) {
                int textY = option.rect.y + (option.rect.height - static_cast<int>(layout->GetLayoutHeight())) / 2;
                ctx->DrawTextLayout(*layout, Point2Di(currentX, textY));
            }
        }
    }

    bool DropdownItemDelegate::RowKey(const IListModel* model, int row, TextLayoutKey& key) const {
        if (!style || !model) return false;
        key.text = GetStringValue(model->GetData({row, 0}, ListDataRole::DisplayRole));
        if (key.text.empty()) return false;
        // A row with a font of its own (a font list) is drawn in it.
        const std::string family = GetStringValue(model->GetData({row, 0}, DropdownFontRole));
        key.font.fontFamily = family.empty() ? style->fontFamily : family;
        key.font.fontSize = style->fontSize;
        return true;
    }

    bool DropdownItemDelegate::PrepareRow(IRenderContext* ctx, const IListModel* model, int row) {
        TextLayoutKey key;
        if (!ctx || !RowKey(model, row, key)) return false;
        if (row >= static_cast<int>(rowLayouts.size())) rowLayouts.resize(static_cast<size_t>(row) + 1);
        bool rebuilt = false;
        ITextLayout* layout = rowLayouts[static_cast<size_t>(row)].Get(ctx, key, &rebuilt);
        // Measuring shapes the text: the font is loaded and the glyphs found now.
        if (layout && rebuilt) (void)layout->GetLayoutHeight();
        return layout != nullptr;
    }

    int DropdownItemDelegate::GetRowHeight(const IListModel* model, int row) const {
        return style ? static_cast<int>(style->RowHeight()) : UltraCanvasTheme::Current().RowHeight();
    }

    void DropdownItemDelegate::RenderCheckbox(IRenderContext* ctx, bool checked, const Rect2Di& checkboxRect) const {
        if (!style) return;

        // Checkbox border
        const float corners = ThemeCorners(ThemeRadius::Mark, checkboxRect.width, checkboxRect.height);
        ctx->DrawFilledRectangle(checkboxRect, Colors::White, 1.0f, style->checkboxBorderColor, corners);

        if (checked) {
            // Checked background
            Rect2Di innerRect(
                checkboxRect.x + 2, checkboxRect.y + 2,
                checkboxRect.width - 4, checkboxRect.height - 4
            );
            ctx->DrawFilledRectangle(innerRect, style->checkboxCheckedColor, 0.0f, Colors::Transparent,
                                     std::max(0.0f, corners - 2.0f));

            // Checkmark
            ctx->SetStrokePaint(style->checkmarkColor);
            ctx->SetStrokeWidth(2.0f);

            int cx = checkboxRect.x + checkboxRect.width / 2;
            int cy = checkboxRect.y + checkboxRect.height / 2;

            ctx->DrawLine(
                Point2Dd(checkboxRect.x + 3, cy),
                Point2Dd(cx - 1, checkboxRect.y + checkboxRect.height - 4)
            );
            ctx->DrawLine(
                Point2Dd(cx - 1, checkboxRect.y + checkboxRect.height - 4),
                Point2Dd(checkboxRect.x + checkboxRect.width - 3, checkboxRect.y + 3)
            );
        }
    }

    void DropdownItemDelegate::RenderIcon(IRenderContext* ctx, const std::string& iconPath, const Rect2Di& iconRect,
                                          bool asMask, const Color& maskColor, const std::shared_ptr<UCImage>& picture) const {
        if (!picture && iconPath.empty()) return;

        auto icon = picture ? picture : UCImage::Get(iconPath);
        if (icon && icon->IsValid()) {
            if (asMask) ctx->DrawMask(maskColor, *icon.get(), Rect2Dd(iconRect), ImageFitMode::Contain);
            else ctx->DrawImage(*icon.get(), iconRect, ImageFitMode::Contain);
        }
    }

    void UltraCanvasDropdown::SetIconsAsMask(bool asMask) {
        if (style.iconsAsMask == asMask) return;
        style.iconsAsMask = asMask;
        RequestRedraw();
    }

    // ===== DROPDOWN CONSTRUCTOR =====

    UltraCanvasDropdown::UltraCanvasDropdown(const std::string &identifier, float x, float y,
                                             float w, float h)
            : UltraCanvasUIElement(identifier, x, y, w, h) {
        style.scrollbarStyle = GetDefaultScrollbarStyleOr(ScrollbarStyle::DropDown());
        dropdownModel = std::make_shared<DropdownListModel>();
        CreatePopupListView();
        WireListViewCallbacks();
        ApplyThemeIfFollowing();
    }

    UltraCanvasDropdown::~UltraCanvasDropdown() {
        StopPreviewTimer();
    }

    // ===== FONT PREVIEWS =====
    // A row in a font of its own costs the font's loading the first time it
    // is shaped - a few milliseconds a font, so a list of a computer's
    // hundreds of fonts would stall for a second or more when it opens, and
    // stutter as it scrolls. The rows are prepared instead in small slices on
    // the UI thread's timer once the dropdown is drawn: first the rows the
    // list opens on (around the selected item), then the rest. A row not
    // prepared yet when it is shown is prepared as it is drawn.

    void UltraCanvasDropdown::StopPreviewTimer() {
        if (!previewTimer) return;
        if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(previewTimer);
        previewTimer = 0;
    }

    void UltraCanvasDropdown::QueuePreviews() {
        previewsDirty = false;
        previewQueue.clear();
        previewNext = 0;
        const int count = static_cast<int>(items.size());
        bool anyFont = false;
        for (const auto& item : items) anyFont = anyFont || !item.fontFamily.empty();
        if (!anyFont) { StopPreviewTimer(); return; }
        // The rows the list opens on first: around the selected item, as far
        // as the list shows.
        std::vector<bool> queued(static_cast<size_t>(count), false);
        const int centre = std::clamp(selectedIndex, 0, std::max(0, count - 1));
        const int reach = std::max(1, style.maxVisibleItems);
        for (int row = std::max(0, centre - reach); row < std::min(count, centre + reach + 1); ++row) {
            previewQueue.push_back(row);
            queued[static_cast<size_t>(row)] = true;
        }
        for (int row = 0; row < count; ++row)
            if (!queued[static_cast<size_t>(row)]) previewQueue.push_back(row);

        auto* app = UltraCanvasApplication::GetInstance();
        if (!app) return;
        StopPreviewTimer();
        std::weak_ptr<UltraCanvasUIElement> self = weak_from_this();
        // Every 15 ms a slice of about 6 ms: the UI stays responsive meanwhile.
        previewTimer = app->StartTimer(15, true, [self](TimerId) {
            auto element = self.lock();
            if (!element) return;
            static_cast<UltraCanvasDropdown*>(element.get())->PrepareNextPreviews();
        });
    }

    void UltraCanvasDropdown::PrepareNextPreviews() {
        IRenderContext* ctx = GetRenderContext();
        if (!ctx || !dropdownDelegate) return;   // not on a window yet: the next tick
        const auto start = std::chrono::steady_clock::now();
        while (previewNext < previewQueue.size()) {
            const int row = previewQueue[previewNext++];
            if (row < static_cast<int>(items.size()) && !items[static_cast<size_t>(row)].fontFamily.empty())
                dropdownDelegate->PrepareRow(ctx, dropdownModel.get(), row);
            if (std::chrono::steady_clock::now() - start > std::chrono::milliseconds(6)) return;
        }
        StopPreviewTimer();
    }

    // ===== ITEM MANAGEMENT =====

    void UltraCanvasDropdown::AddItem(const std::string &text) {
        items.emplace_back(text);
        dropdownModel->DataChanged();
        ItemsChangedWidth();
    }

    void UltraCanvasDropdown::AddItem(const std::string &text, const std::string &value) {
        items.emplace_back(text, value);
        dropdownModel->DataChanged();
        ItemsChangedWidth();
    }

    void UltraCanvasDropdown::AddItem(const std::string &text, const std::string &value, const std::string &iconPath) {
        items.emplace_back(text, value, iconPath);
        dropdownModel->DataChanged();
        ItemsChangedWidth();
    }

    void UltraCanvasDropdown::AddItem(const DropdownItem &item) {
        items.push_back(item);
        if (!item.fontFamily.empty()) previewsDirty = true;
        dropdownModel->DataChanged();
        ItemsChangedWidth();
    }

    void UltraCanvasDropdown::AddSeparator() {
        DropdownItem separator;
        separator.separator = true;
        separator.enabled = false;
        items.push_back(separator);
        dropdownModel->DataChanged();
    }

    void UltraCanvasDropdown::ClearItems() {
        items.clear();
        selectedIndex = -1;
        selectedIndices.clear();
        dropdownModel->DataChanged();
        ItemsChangedWidth();
    }

    void UltraCanvasDropdown::RemoveItem(int index) {
        if (index >= 0 && index < (int)items.size()) {
            items.erase(items.begin() + index);

            // Update single selection
            if (selectedIndex == index) {
                selectedIndex = -1;
            } else if (selectedIndex > index) {
                selectedIndex--;
            }

            // Update multi-selection indices
            if (multiSelectEnabled) {
                std::set<int> newSelectedIndices;
                for (int idx : selectedIndices) {
                    if (idx < index) {
                        newSelectedIndices.insert(idx);
                    } else if (idx > index) {
                        newSelectedIndices.insert(idx - 1);
                    }
                }
                selectedIndices = newSelectedIndices;
            }

            dropdownModel->DataChanged();
            ItemsChangedWidth();
        }
    }

    // ===== SELECTION MANAGEMENT =====

    bool UltraCanvasDropdown::SetAccessibleValueText(const std::string& text) {
        if (IsDisabled() || multiSelectEnabled) return false;
        for (size_t i = 0; i < items.size(); ++i) {
            if (items[i].text != text || items[i].separator || !items[i].enabled) continue;
            SetSelectedIndex(static_cast<int>(i));
            return true;
        }
        return false;
    }

    void UltraCanvasDropdown::SetSelectedIndex(int index, bool runNotifications) {
        if (multiSelectEnabled) {
            return;
        }

        if (index >= -1 && index < (int)items.size()) {
            if (selectedIndex != index) {
                selectedIndex = index;
                // The box shows the new choice: a choice set from outside
                // (a tool panel following the caret) was drawn only with the
                // next redraw something else asked for.
                RequestRedraw();
                NotifyAccessibility(AccessibilityEventType::ValueChanged);

                if (index >= 0 && runNotifications) {
                    if (onSelectionChanged) {
                        onSelectionChanged(index, items[index]);
                    }
                    // The posted event is a notification too, so it belongs
                    // inside the flag: every caller that passes false does so
                    // to move the control without anything reacting - "don't
                    // fire SetInputDevice yet" - and was getting a
                    // DropdownSelect anyway. Guarded on the application as
                    // well, the way the rest of the core reaches the
                    // singleton, so building a dropdown before (or without)
                    // an application is not a crash.
                    UCEvent ev;
                    ev.type = UCEventType::DropdownSelect;
                    ev.targetElement = this;
                    ev.userDataInt = index;
                    if (auto* app = UltraCanvasApplication::GetInstance())
                        app->PushEvent(ev);
                }
            }
        }
    }

    const DropdownItem* UltraCanvasDropdown::GetSelectedItem() const {
        if (selectedIndex >= 0 && selectedIndex < (int)items.size()) {
            return &items[selectedIndex];
        }
        return nullptr;
    }

    const DropdownItem* UltraCanvasDropdown::GetItem(int index) const {
        if (index >= 0 && index < (int)items.size()) {
            return &items[index];
        }
        return nullptr;
    }

    // ===== MULTI-SELECTION =====

    void UltraCanvasDropdown::SetMultiSelectEnabled(bool enabled) {
        if (multiSelectEnabled != enabled) {
            multiSelectEnabled = enabled;

            if (enabled) {
                selectedIndices.clear();
                if (selectedIndex >= 0) {
                    selectedIndices.insert(selectedIndex);
                    items[selectedIndex].selected = true;
                }
            } else {
                if (!selectedIndices.empty()) {
                    selectedIndex = *selectedIndices.begin();
                } else {
                    selectedIndex = -1;
                }
                for (auto& item : items) {
                    item.selected = false;
                }
                selectedIndices.clear();
            }

            // Update delegate and selection model
            dropdownDelegate->SetMultiSelectEnabled(enabled);
            dropdownModel->DataChanged();
            RequestRedraw();
        }
    }

    void UltraCanvasDropdown::SetItemSelected(int index, bool selected) {
        if (!multiSelectEnabled || index < 0 || index >= (int)items.size()) {
            return;
        }

        if (items[index].separator || !items[index].enabled) {
            return;
        }

        bool changed = false;

        if (selected) {
            if (selectedIndices.insert(index).second) {
                items[index].selected = true;
                changed = true;
            }
        } else {
            if (selectedIndices.erase(index) > 0) {
                items[index].selected = false;
                changed = true;
            }
        }

        if (changed) {
            dropdownModel->DataChanged();

            if (onMultiSelectionChanged) {
                std::vector<int> indices(selectedIndices.begin(), selectedIndices.end());
                onMultiSelectionChanged(indices);
            }

            if (onSelectedItemsChanged) {
                onSelectedItemsChanged(GetSelectedItems());
            }

            RequestRedraw();
        }
    }

    bool UltraCanvasDropdown::IsItemSelected(int index) const {
        if (!multiSelectEnabled) {
            return index == selectedIndex;
        }
        return selectedIndices.find(index) != selectedIndices.end();
    }

    void UltraCanvasDropdown::SelectAll() {
        if (!multiSelectEnabled) return;

        selectedIndices.clear();
        for (int i = 0; i < (int)items.size(); ++i) {
            if (!items[i].separator && items[i].enabled) {
                selectedIndices.insert(i);
                items[i].selected = true;
            }
        }

        dropdownModel->DataChanged();

        if (onMultiSelectionChanged) {
            std::vector<int> indices(selectedIndices.begin(), selectedIndices.end());
            onMultiSelectionChanged(indices);
        }
        if (onSelectedItemsChanged) {
            onSelectedItemsChanged(GetSelectedItems());
        }
        RequestRedraw();
    }

    void UltraCanvasDropdown::DeselectAll() {
        if (!multiSelectEnabled) return;

        selectedIndices.clear();
        for (auto& item : items) {
            item.selected = false;
        }

        dropdownModel->DataChanged();

        if (onMultiSelectionChanged) {
            std::vector<int> empty;
            onMultiSelectionChanged(empty);
        }
        if (onSelectedItemsChanged) {
            std::vector<DropdownItem> empty;
            onSelectedItemsChanged(empty);
        }
        RequestRedraw();
    }

    std::vector<int> UltraCanvasDropdown::GetSelectedIndices() const {
        if (!multiSelectEnabled) {
            if (selectedIndex >= 0) return {selectedIndex};
            return {};
        }
        return std::vector<int>(selectedIndices.begin(), selectedIndices.end());
    }

    std::vector<DropdownItem> UltraCanvasDropdown::GetSelectedItems() const {
        std::vector<DropdownItem> result;
        if (!multiSelectEnabled) {
            if (selectedIndex >= 0 && selectedIndex < (int)items.size()) {
                result.push_back(items[selectedIndex]);
            }
        } else {
            for (int idx : selectedIndices) {
                if (idx >= 0 && idx < (int)items.size()) {
                    result.push_back(items[idx]);
                }
            }
        }
        return result;
    }

    // ===== DROPDOWN OPEN / CLOSE =====

    void UltraCanvasDropdown::OpenDropdown() {
        if (!isPopup && !items.empty() && window) {
            dropdownOpen = true;
            typeAheadPrefix.clear();   // each opening is typed into afresh
            dropdownModel->DataChanged();
            CalculateAndSetPopupSize();

            Point2Di pos = CalculatePopupPosition();

            PopupElementSettings settings;
            settings.popupOwner = shared_from_this();
            settings.closeByEscapeKey = true;
            settings.closeByClickOutside = true;

            window->OpenPopup(pos, *popupListView, settings);

            // Sync current selection to the ListView
            if (!multiSelectEnabled && selectedIndex >= 0) {
                auto* sel = popupListView->GetSelection();
                if (sel) sel->Select(selectedIndex);
                popupListView->EnsureRowVisible(selectedIndex);
            }

            if (onDropdownOpened) onDropdownOpened();
            RequestRedraw();
        }
    }

    void UltraCanvasDropdown::CloseDropdown() {
        if (window && popupListView) {
            window->ClosePopup(*popupListView);
        }
    }

    // ===== STYLING =====

    void UltraCanvasDropdown::SetStyle(const DropdownStyle &newStyle) {
        StyleSetByHand();
        style = newStyle;
        ApplyStyleToListView();
        ItemsChangedWidth();
        RequestRedraw();
    }

    void UltraCanvasDropdown::SetFontSize(float size) {
        if (!IsApplyingTheme()) fontSizeByHand = true;
        style.fontSize = size;
        ApplyStyleToListView();
        ItemsChangedWidth();
        RequestRedraw();
    }

    void UltraCanvasDropdown::ApplyTheme(const UltraCanvasTheme& theme) {
        DropdownStyle themed = DropdownStyle::FromTheme(theme, GetStyle());
        if (fontSizeByHand) themed.fontSize = style.fontSize;
        SetStyle(themed);
    }

    // ===== WIDTH FROM THE ITEMS =====

    void UltraCanvasDropdown::SetFitWidthToItems(bool fit) {
        if (fit == fitWidthToItems) return;
        fitWidthToItems = fit;
        if (fit) {
            // The declared width becomes the floor; the engine sizes an
            // automatic width from MeasureOwnContent.
            fitFloorWidth = size.width.unit == CSSLayout::DimensionUnit::Pixels
                    ? size.width.value : std::max(0.f, GetBounds().width);
            size.width = CSSLayout::Dimension::Auto();
        } else {
            size.width = CSSLayout::Dimension::Px(fitFloorWidth);
        }
        InvalidateLayout();
        RequestRedraw();
    }

    void UltraCanvasDropdown::ItemsChangedWidth() {
        if (fitWidthToItems) InvalidateLayout();
    }

    float UltraCanvasDropdown::WidthForItems() {
        IRenderContext* ctx = GetRenderContext();
        if (!ctx) return 0.f;
        ctx->PushState();
        ctx->SetFontFace(style.fontFamily, FontWeight::Normal, FontSlant::Normal);
        ctx->SetFontSize(style.fontSize);
        // What the button can read: every item, the placeholder, and with
        // multi-selection the summary it shows.
        float widestText = 0.f;
        bool anyIcon = false;
        auto measure = [&](const std::string& text) {
            if (!text.empty())
                widestText = std::max(widestText,
                        static_cast<float>(ctx->GetTextLineDimensions(text).width));
        };
        for (const auto& item : items) {
            if (item.separator) continue;
            if (item.HasIcon()) anyIcon = true;
            if (style.buttonShowsText) measure(item.text);
        }
        if (style.buttonShowsText) {
            measure(placeholderText);
            if (multiSelectEnabled) measure(GetDisplayText());
        }
        ctx->PopState();

        // RenderButton's arithmetic: the text starts paddingLeft in, after the
        // icon and its gap (multi-selection draws no icon), and the arrow
        // keeps arrowSize * 2 + 2 at the right. Two pixels spare, so the
        // last letter is not on the clip.
        const float arrowSpace = style.arrowSize * 2 + 2;
        const bool icon = anyIcon && !multiSelectEnabled;
        float need;
        if (widestText > 0.f) {
            need = style.paddingLeft + widestText + arrowSpace + 2.f;
            if (icon) need += style.IconBoxWidth() + style.iconPadding;
        } else {
            need = (icon ? style.IconBoxWidth() + style.paddingLeft : 0.f) + arrowSpace;
        }
        return std::ceil(need);
    }

    Size2Df UltraCanvasDropdown::MeasureOwnContent(std::optional<float> /*definiteContentWidth*/,
                                                   const CSSLayout::LayoutContext& /*ctx*/) {
        if (!fitWidthToItems) return Size2Df(0.f, 0.f);
        const float padH = GetTotalPaddingHorizontal() + GetTotalBorderHorizontal();
        const float width = std::max(WidthForItems(), fitFloorWidth) - padH;
        const float padV = GetTotalPaddingVertical() + GetTotalBorderVertical();
        const float height = size.height.unit == CSSLayout::DimensionUnit::Pixels
                ? size.height.value : std::max(0.f, GetBounds().height);
        return Size2Df(std::max(0.f, width), std::max(0.f, height - padV));
    }

    void UltraCanvasDropdown::ComputeIntrinsicSizes(const CSSLayout::LayoutContext& ctx) {
        if (!fitWidthToItems) {
            UltraCanvasUIElement::ComputeIntrinsicSizes(ctx);
            return;
        }
        // The button does not wrap or shrink its text: min-content is
        // max-content. Border-box units, as Flex and Grid use them.
        const float width = std::max(WidthForItems(), fitFloorWidth);
        const float height = size.height.unit == CSSLayout::DimensionUnit::Pixels
                ? size.height.value : std::max(0.f, GetBounds().height);
        intrinsic.valid = true;
        intrinsic.minContentWidth = intrinsic.maxContentWidth = width;
        intrinsic.minContentHeight = intrinsic.maxContentHeight = height;
    }

    // ===== POPUP SIZING AND POSITIONING =====

    void UltraCanvasDropdown::CalculateAndSetPopupSize() {
        if (items.empty() || !popupListView) return;

        auto ctx = GetRenderContext();
        if (!ctx) return;

        ctx->SetFontFace(style.fontFamily, FontWeight::Normal, FontSlant::Normal);
        ctx->SetFontSize(style.fontSize);

        // Calculate maximum width needed
        int maxTextWidth = 0;
        for (const auto& item : items) {
            if (item.separator) continue;

            // A list of pictures alone is as wide as the picture.
            int textWidth = style.listShowsText ? ctx->GetTextLineDimensions(item.text).width : 0;

            if (item.HasIcon()) {
                textWidth += static_cast<int>(style.IconBoxWidth() + style.iconPadding * 2);
            }
            if (multiSelectEnabled) {
                textWidth += static_cast<int>(style.checkboxSize + style.checkboxPadding * 2);
            }

            maxTextWidth = std::max(maxTextWidth, textWidth);
        }

        const float frame = UltraCanvasListView::OpenedFrame(style.borderWidth);
        float dropdownWidth = maxTextWidth + style.paddingLeft + style.paddingRight + frame;
        dropdownWidth = std::max(dropdownWidth, GetBounds().width);
        dropdownWidth = std::min(dropdownWidth, style.maxItemWidth);

        // Calculate height
        int itemCount = static_cast<int>(items.size());
        int visibleItems = (style.maxVisibleItems == -1)
            ? itemCount
            : std::min(itemCount, style.maxVisibleItems);

        float dropdownHeight = visibleItems * style.RowHeight() + frame;

        popupListView->SetElementSize(Size2Df(dropdownWidth, dropdownHeight));
    }

    Point2Df UltraCanvasDropdown::CalculatePopupPosition() {
        Point2Df globalPos = GetPositionInWindow();
        Size2Df buttonSize = GetSize();

        float windowHeight = window ? window->GetHeight() : 9999;
        float windowWidth = window ? window->GetWidth() : 9999;

        float popupWidth = popupListView->GetBounds().width;
        float popupHeight = popupListView->GetBounds().height;

        // Calculate available space below and above the button
        float spaceBelow = windowHeight - (globalPos.y + buttonSize.height);
        float spaceAbove = globalPos.y;

        const float oneRow = style.RowHeight() + UltraCanvasListView::OpenedFrame(style.borderWidth);
        float effectiveHeight = popupHeight;
        float listY;

        if (effectiveHeight <= spaceBelow) {
            // Fits below
            listY = globalPos.y + buttonSize.height;
        } else if (effectiveHeight <= spaceAbove) {
            // Fits above
            listY = globalPos.y - effectiveHeight;
        } else if (spaceBelow >= spaceAbove) {
            // More space below — clamp
            effectiveHeight = std::max(spaceBelow, oneRow);
            listY = globalPos.y + buttonSize.height;
        } else {
            // More space above — clamp
            effectiveHeight = std::max(spaceAbove, oneRow);
            listY = globalPos.y - effectiveHeight;
        }

        // Update popup size if clamped
        if (effectiveHeight != popupHeight) {
            popupListView->SetElementSize(Size2Df(popupWidth, effectiveHeight));
        }

        float listX = globalPos.x;
        // Horizontal adjustment
        if (listX + popupWidth > windowWidth) {
            listX = windowWidth - popupWidth;
        }

        return Point2Df(listX, listY);
    }

    // ===== LISTVIEW SETUP =====

    void UltraCanvasDropdown::CreatePopupListView() {
        popupListView = std::make_shared<UltraCanvasListView>(
            GetIdentifier() + "_popup_lv", 0, 0, 200, 100);

        dropdownModel->SetItems(&items);
        popupListView->SetModel(dropdownModel);
        popupListView->SetShowHeader(false);
        // The dropdown keeps the keyboard focus while its list is open: a
        // click on a row would otherwise move it to the list, which then
        // closes and leaves the focus on nothing visible.
        popupListView->SetAcceptsFocus(false);

        dropdownDelegate = std::make_shared<DropdownItemDelegate>();
        dropdownDelegate->SetStyle(&style);
        dropdownDelegate->SetMultiSelectEnabled(multiSelectEnabled);
        popupListView->SetDelegate(dropdownDelegate);

        auto sel = std::make_shared<UltraCanvasSingleSelection>();
        popupListView->SetSelection(sel);

        ApplyStyleToListView();
    }

    void UltraCanvasDropdown::ChooseRow(int row) {
        if (row < 0 || row >= (int)items.size()) return;
        if (items[row].separator || !items[row].enabled) return;

        if (multiSelectEnabled) {
            SetItemSelected(row, !IsItemSelected(row));
        } else {
            SetSelectedIndex(row);
            CloseDropdown();
        }
    }

    void UltraCanvasDropdown::WireListViewCallbacks() {
        popupListView->onItemClicked = [this](int row) { ChooseRow(row); };
        // Return (or Space) on the highlighted row. The dropdown does not take
        // the keyboard focus, so while the list is open the window hands the
        // keys to the list itself; without this the arrow keys moved the
        // highlight and Return chose nothing.
        popupListView->onItemActivated = [this](int row) { ChooseRow(row); };
        // A dropdown left out of the focus (SetAcceptsFocus(false)) leaves
        // the keys to its open list: the letters go to type-ahead from there.
        popupListView->onKeyDown = [this](const UCEvent& event) { return dropdownOpen && HandleTypeAhead(event); };

        popupListView->onItemHovered = [this](int row) {
            if (row >= 0 && row < (int)items.size() && onItemHovered) {
                onItemHovered(row, items[row]);
            }
        };

        popupListView->onPopupClosed = [this](ClosePopupReason /*reason*/) {
            dropdownOpen = false;
            if (onDropdownClosed) onDropdownClosed();
        };
    }

    void UltraCanvasDropdown::ApplyStyleToListView() {
        if (!popupListView) return;

        ListViewStyle lvStyle;
        lvStyle.backgroundColor = style.listBackgroundColor;
        lvStyle.rowHeight = static_cast<int>(style.RowHeight());
        lvStyle.showHeader = false;
        lvStyle.showGridLines = false;
        lvStyle.alternateRowColors = false;
        lvStyle.hoverBackgroundColor = style.itemHoverColor;
        lvStyle.selectionBackgroundColor = style.itemSelectedColor;
        lvStyle.scrollbarStyle = style.scrollbarStyle;

        popupListView->SetStyle(lvStyle);
        popupListView->SetOpenedLook(style.borderWidth, style.listBorderColor);
    }

    // ===== GEOMETRY OVERRIDES =====

    void UltraCanvasDropdown::SetWindow(UltraCanvasWindowBase *win) {
        UltraCanvasUIElement::SetWindow(win);
        if (popupListView) {
            popupListView->SetWindow(win);
        }
    }

    void UltraCanvasDropdown::ForgetDestroyedWindow() {
        UltraCanvasUIElement::ForgetDestroyedWindow();
        if (popupListView) popupListView->ForgetDestroyedWindow();
    }

    // ===== RENDERING =====

    void UltraCanvasDropdown::Render(IRenderContext* ctx, const Rect2Df& dirtyRect) {
        // On screen now: its font previews are prepared from here on.
        if (previewsDirty) QueuePreviews();
        RenderButton(ctx);
    }

    std::string UltraCanvasDropdown::GetDisplayText() const {
        if (multiSelectEnabled) {
            int count = static_cast<int>(selectedIndices.size());
            if (count == 0) {
                return "Select items...";
            } else if (count == 1) {
                int idx = *selectedIndices.begin();
                if (idx >= 0 && idx < (int)items.size()) {
                    return items[idx].text;
                }
            } else {
                return std::to_string(count) + " items selected";
            }
        } else {
            if (selectedIndex >= 0 && selectedIndex < (int)items.size()) {
                return items[selectedIndex].text;
            }
            return placeholderText;
        }
        return "";
    }

    void UltraCanvasDropdown::SetPlaceholderText(const std::string& text) {
        if (placeholderText == text) return;
        placeholderText = text;
        ItemsChangedWidth();
        RequestRedraw();
    }

    void UltraCanvasDropdown::RenderButton(IRenderContext *ctx) {
        Rect2Di buttonRect = GetLocalBounds();

        // Determine button state colors
        Color bgColor = style.normalColor;
        Color textColor = style.normalTextColor;

        if (IsDisabled()) {
            bgColor = style.disabledColor;
            textColor = style.disabledTextColor;
        } else if (buttonPressed || dropdownOpen) {
            bgColor = style.pressedColor;
        } else if (IsHovered()) {
            bgColor = style.hoverColor;
        }

        ControlFrame frame;
        frame.face = bgColor;
        frame.border = style.borderColor;
        frame.borderWidth = style.borderWidth;
        frame.radius = style.cornerRadius;
        frame.focused = IsFocused() && !dropdownOpen;
        frame.focusColor = style.focusBorderColor;
        DrawControlFrame(ctx, buttonRect, frame);

        // Get display text
        std::string displayText = GetDisplayText();
        // The selected item's icon (single selection only).
        std::string iconPath;
        std::shared_ptr<UCImage> picture;   // the item's picture, where it has one
        bool iconAsMask = style.iconsAsMask;
        if (!multiSelectEnabled && selectedIndex >= 0 && selectedIndex < (int)items.size()) {
            iconPath = items[selectedIndex].iconPath;
            picture = items[selectedIndex].picture;
            iconAsMask = iconAsMask || items[selectedIndex].iconAsMask;
        }
        const bool showText = style.buttonShowsText && !displayText.empty();
        const bool hasIcon = picture || !iconPath.empty();
        const int iconBoxWidth = static_cast<int>(style.IconBoxWidth());

        if (showText || hasIcon) {
            ctx->PushState();
            int arrowSpace = static_cast<int>(style.arrowSize * 2 + 2);
            ctx->ClipRect(Rect2Di(buttonRect.x + 1, buttonRect.y,
                                  buttonRect.width - arrowSpace - 1, buttonRect.height));

            int textX = buttonRect.x + (int)style.paddingLeft;
            if (hasIcon) {
                // Icon-only: centred in the space left of the arrow.
                const int iconX = showText
                    ? textX
                    : buttonRect.x + (buttonRect.width - arrowSpace - iconBoxWidth) / 2;
                Rect2Di iconRect(
                    iconX,
                    buttonRect.y + (buttonRect.height - (int)style.iconSize) / 2,
                    iconBoxWidth,
                    (int)style.iconSize
                );
                auto icon = picture ? picture : UCImage::Get(iconPath);
                if (icon && icon->IsValid()) {
                    if (iconAsMask) ctx->DrawMask(textColor, *icon.get(), Rect2Dd(iconRect), ImageFitMode::Contain);
                    else ctx->DrawImage(*icon.get(), iconRect, ImageFitMode::Contain);
                }
                textX += (int)(iconBoxWidth + style.iconPadding);
            }

            const int textRoom = buttonRect.x + buttonRect.width - arrowSpace - textX;
            if (showText && textRoom > 0) {
                ctx->SetFontFace(style.fontFamily, FontWeight::Normal, FontSlant::Normal);
                ctx->SetFontSize(style.fontSize);
                ctx->SetTextPaint(textColor);
                // Shaped once and kept while the text and the font stay.
                TextLayoutKey key;
                key.text = displayText;
                key.font.fontFamily = style.fontFamily;
                key.font.fontSize = style.fontSize;
                // A button narrower than its text says so with "…".
                key.width = textRoom;
                key.ellipsize = EllipsizeMode::EllipsizeEnd;
                if (ITextLayout* layout = displayLayout_.Get(ctx, key)) {
                    int textY = buttonRect.y + (buttonRect.height - static_cast<int>(layout->GetLayoutHeight())) / 2;
                    ctx->DrawTextLayout(*layout, Point2Di(textX, textY));
                }
            }
            ctx->PopState();
        }

        // Draw dropdown arrow
        RenderDropdownArrow(buttonRect, textColor, ctx);
    }

    void UltraCanvasDropdown::RenderDropdownArrow(const Rect2Di &buttonRect, const Color &color, IRenderContext *ctx) {
        float arrowX = buttonRect.x + buttonRect.width - (style.arrowSize + style.arrowSize);
        float arrowY = buttonRect.y + (buttonRect.height - style.arrowSize) / 2 + 2;

        float arrowCenterX = arrowX + style.arrowSize / 2;
        float arrowBottom = arrowY + style.arrowSize / 2;

        ctx->SetStrokePaint(color);
        ctx->SetStrokeWidth(1.0f);

        ctx->DrawLine({arrowX, arrowY}, {arrowCenterX, arrowBottom});
        ctx->DrawLine({arrowCenterX, arrowBottom}, {arrowX + style.arrowSize, arrowY});
    }

    // ===== EVENT HANDLING =====

    bool UltraCanvasDropdown::OnEvent(const UCEvent &event) {
        // A disabled dropdown ignores all input (it still renders greyed out).
        if (IsDisabled()) {
            if (dropdownOpen) CloseDropdown();
            return false;
        }
        switch (event.type) {
            case UCEventType::MouseDown:
            // A rapid second click arrives as a double-click instead of a
            // MouseDown; the arrow button must toggle on every click.
            case UCEventType::MouseDoubleClick:
                return HandleMouseDown(event);

            case UCEventType::MouseUp:
                return HandleMouseUp(event);

            case UCEventType::MouseMove:
                return HandleMouseMove(event);

            case UCEventType::MouseLeave:
                HandleMouseLeave(event);
                return false;

            case UCEventType::KeyDown:
                if (onKeyDown && onKeyDown(event)) return true;
                return HandleKeyDown(event);

            case UCEventType::FocusLost:
                HandleFocusLost();
                return false;

            default:
                return false;
        }
    }

    bool UltraCanvasDropdown::HandleMouseDown(const UCEvent &event) {
        Rect2Di buttonRect = GetLocalBounds();

        if (buttonRect.Contains(event.pointer)) {
            buttonPressed = true;
            // A click gives the keyboard focus, as on a button: the keys then
            // work the list it opens, and Tab goes on from here.
            SetFocus(true);
            if (dropdownOpen) {
                CloseDropdown();
            } else {
                OpenDropdown();
            }
            return true;
        }

        return false;
    }

    bool UltraCanvasDropdown::HandleMouseUp(const UCEvent &event) {
        buttonPressed = false;
        return false;
    }

    bool UltraCanvasDropdown::HandleMouseMove(const UCEvent &event) {
        Rect2Di buttonRect = GetLocalBounds();
        if (buttonRect.Contains(event.pointer)) {
            SetMouseCursor(UCMouseCursor::ContextMenu);
        } else {
            SetMouseCursor(UCMouseCursor::Default);
        }
        return false;
    }

    void UltraCanvasDropdown::HandleMouseLeave(const UCEvent &event) {
        // Nothing needed — ListView handles its own hover
    }

    bool UltraCanvasDropdown::HandleKeyDown(const UCEvent &event) {
        if (!dropdownOpen || items.empty()) {
            // Open on Down/Space when closed; Super+Space, Ctrl+Space and
            // Alt+Space are somebody's shortcut (the keyboard layout's).
            if (event.virtualKey == UCKeys::Down ||
                (event.virtualKey == UCKeys::Space && !event.ctrl && !event.alt && !event.meta)) {
                OpenDropdown();
                return true;
            }
            return false;
        }

        // Forward navigation keys to the ListView
        switch (event.virtualKey) {
            case UCKeys::Up:
            case UCKeys::Down:
            case UCKeys::PageUp:
            case UCKeys::PageDown:
            case UCKeys::Home:
            case UCKeys::End:
                return popupListView->OnEvent(event);

            case UCKeys::Return: {
                // Get the focused row from the ListView's selection
                auto* sel = popupListView->GetSelection();
                ChooseRow(sel ? sel->GetCurrentRow() : -1);
                return true;
            }

            case UCKeys::Space:
                if (event.ctrl || event.alt || event.meta) return false;
                if (multiSelectEnabled) {
                    auto* sel = popupListView->GetSelection();
                    int focusedRow = sel ? sel->GetCurrentRow() : -1;
                    if (focusedRow >= 0 && focusedRow < (int)items.size() &&
                        !items[focusedRow].separator && items[focusedRow].enabled) {
                        SetItemSelected(focusedRow, !IsItemSelected(focusedRow));
                    }
                    return true;
                }
                // A space in the middle of a name being typed ("liberation s").
                return HandleTypeAhead(event);

            case UCKeys::Escape:
                CloseDropdown();
                return true;

            default:
                return HandleTypeAhead(event);
        }
    }

    // Letters typed with the list open go to the first item whose text starts
    // with them, regardless of case - the way a list of every installed font
    // is browsed. Letters typed within a second of each other build one
    // prefix ("Lib" for Liberation Sans), spaces included once it has begun
    // ("liberation s"); the same letter again steps on to the next item
    // starting with it. Return then chooses it.
    bool UltraCanvasDropdown::HandleTypeAhead(const UCEvent& event) {
        if (event.ctrl || event.alt || event.meta) return false;
        std::string typed = event.text;
        if (typed.empty() && static_cast<unsigned char>(event.character) >= 32 && event.character != 127)
            typed = std::string(1, event.character);
        // Only what prints: Return, Tab and Backspace arrive with their
        // control character as text too.
        if (typed.empty()) return false;
        if (std::any_of(typed.begin(), typed.end(), [](unsigned char c) { return c < 32 || c == 127; })) return false;
        const auto now = std::chrono::steady_clock::now();
        const bool fresh = typeAheadPrefix.empty() || now - typeAheadTime > std::chrono::seconds(1);
        // A space carries on a name being typed; on its own it is the list's
        // (it toggles an item of a multi-selection).
        if (typed == " " && fresh) return false;
        auto lower = [](std::string s) {
            std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return s;
        };
        if (fresh) typeAheadPrefix.clear();
        typeAheadTime = now;
        // One letter repeated steps through the items starting with it.
        const std::string add = lower(typed);
        const bool repeat = typeAheadPrefix == add;
        if (!repeat) typeAheadPrefix += add;

        auto* sel = popupListView ? popupListView->GetSelection() : nullptr;
        const int count = static_cast<int>(items.size());
        const int current = sel ? sel->GetCurrentRow() : selectedIndex;
        const int start = repeat || typeAheadPrefix.size() == add.size() ? current + 1 : std::max(0, current);
        for (int n = 0; n < count; ++n) {
            const int row = ((start + n) % count + count) % count;
            const DropdownItem& item = items[static_cast<size_t>(row)];
            if (item.separator || !item.enabled) continue;
            if (lower(item.text).compare(0, typeAheadPrefix.size(), typeAheadPrefix) != 0) continue;
            if (popupListView) popupListView->SetFocusedRow(row);
            else if (sel) sel->Select(row);
            return true;
        }
        return true;   // typed into the list; nothing starts with it
    }

    void UltraCanvasDropdown::HandleFocusLost() {
        if (dropdownOpen && !multiSelectEnabled) {
            CloseDropdown();
        }
    }


    DropdownStyle DropdownStyle::FromTheme(const UltraCanvasTheme& theme, const DropdownStyle& base) {
        DropdownStyle s = base;
        const ThemeRoles& r = theme.roles;
        const FontStyle body = theme.Font(ThemeTextRole::Body);
        s.fontFamily = body.fontFamily;
        s.fontSize = static_cast<float>(body.fontSize);
        s.normalColor = r.raised;
        s.hoverColor = r.hover;
        s.pressedColor = r.pressed;
        s.disabledColor = r.panel;
        s.borderColor = r.lineStrong;
        s.focusBorderColor = r.focus;
        s.normalTextColor = r.ink;
        s.disabledTextColor = r.inkFaint;
        s.listBackgroundColor = r.raised;
        s.listBorderColor = r.line;
        s.itemHoverColor = r.hover;
        s.itemSelectedColor = r.accentSoft;
        s.checkboxBorderColor = r.lineStrong;
        s.checkboxCheckedColor = r.accent;
        s.checkmarkColor = r.onAccent;
        // the open list's scroll bar (handed to its list view): the light
        // look's bar down a dark list otherwise
        s.scrollbarStyle = ScrollbarStyle::FromTheme(theme, base.scrollbarStyle);
        return s;
    }
} // namespace UltraCanvas
