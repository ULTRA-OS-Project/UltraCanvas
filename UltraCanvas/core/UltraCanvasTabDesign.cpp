// core/UltraCanvasTabDesign.cpp
// The looks a tab strip can have and the control to pick one - see the header.
// Version: 1.0.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework

#include "UltraCanvasTabDesign.h"

#include "UltraCanvasContainer.h"
#include "UltraCanvasGalleryPicker.h"
#include "UltraCanvasSettingsPageKit.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasThemeFollow.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace UltraCanvas {

namespace {

    struct DesignName { TabDesign design; const char* id; };
    constexpr DesignName kDesigns[] = {
        { TabDesign::FilledCapsule,   "filled-capsule" },
        { TabDesign::OutlinedCapsule, "outlined-capsule" },
        { TabDesign::Boxes,           "boxes" },
        { TabDesign::LineBelow,       "line-below" },
        { TabDesign::LineAbove,       "line-above" },
        { TabDesign::Rounded,         "rounded" },
    };

    // `from` with `amount` of `to` in it.
    Color Blend(const Color& from, const Color& to, double amount) {
        auto channel = [amount](uint8_t a, uint8_t b) {
            return static_cast<uint8_t>(std::lround(a + (static_cast<double>(b) - a) * amount));
        };
        return Color(channel(from.r, to.r), channel(from.g, to.g), channel(from.b, to.b), 255);
    }

    // ===== THE EXAMPLES =====
    constexpr int kExampleTabs      = 3;
    constexpr int kExampleOpenTab   = 1;
    constexpr int kExampleDotTab    = 2;
    constexpr int kExamplePage      = 8;      // of the page below the strip
    constexpr int kExampleTabWidth  = 124;    // at most
    constexpr int kTileFrame        = 6;      // the gallery's, round a picture
    constexpr int kTileTitle        = 26;     // its title and the space round it
    constexpr int kGalleryPadding   = 8;
    constexpr int kGalleryGap       = 10;
    constexpr int kMinColumn        = 320;    // narrower, and three tabs with a title each do not fit

    std::shared_ptr<UltraCanvasTabbedContainer> MakeExample(const std::string& id, int width,
                                                            const TabDesignPickerOptions& options) {
        auto tabs = std::make_shared<UltraCanvasTabbedContainer>(id);
        tabs->SetCloseMode(TabCloseMode::Closable);
        tabs->SetShowNewTabButton(true);
        tabs->SetNewTabButtonPosition(NewTabButtonPosition::AfterTabs);
        // Tabs of one width, whatever their titles: the examples line up, and
        // a long translation is shortened instead of pushing a tab out.
        const int room = width - tabs->GetNewTabButtonReservedSpace() - 2 * kExampleTabs;
        const int tabWidth = std::clamp(room / kExampleTabs, 24, kExampleTabWidth);
        tabs->SetTabMinWidth(tabWidth);
        tabs->SetTabMaxWidth(tabWidth);
        std::vector<std::string> titles = options.titles;
        const std::string standard[kExampleTabs] = { Tr("Documents"), Tr("Pictures"), Tr("Music") };
        for (int i = static_cast<int>(titles.size()); i < kExampleTabs; ++i) titles.push_back(standard[i]);
        for (int i = 0; i < kExampleTabs; ++i) tabs->AddTab(titles[static_cast<size_t>(i)]);
        // Laid out before a tab is opened: a strip that has no size yet
        // scrolls to the tab it is asked to show, and stays scrolled.
        tabs->Arrange(Rect2Df(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(tabs->GetTabHeight() + kExamplePage)),
                      CSSLayout::LayoutContext());
        tabs->SetActiveTab(kExampleOpenTab);
        if (options.showUnsavedDot) tabs->SetTabShowMarker(kExampleDotTab, true);
        return tabs;
    }

    // An example is in no window: nothing passes it the theme or lays it out.
    void StyleExample(UltraCanvasTabbedContainer& tabs, TabDesign design, const UltraCanvasTheme& theme) {
        tabs.ApplyTheme(theme);
        ApplyTabDesign(tabs, design);
        tabs.Arrange(tabs.GetBounds(), CSSLayout::LayoutContext());
    }

} // namespace

const std::vector<TabDesign>& AllTabDesigns() {
    static const std::vector<TabDesign> all = [] {
        std::vector<TabDesign> designs;
        for (const DesignName& d : kDesigns) designs.push_back(d.design);
        return designs;
    }();
    return all;
}

std::string TabDesignId(TabDesign design) {
    for (const DesignName& d : kDesigns) if (d.design == design) return d.id;
    return kDesigns[0].id;
}

TabDesign TabDesignFromId(const std::string& id, TabDesign fallback) {
    for (const DesignName& d : kDesigns) if (id == d.id) return d.design;
    return fallback;
}

std::string TabDesignLabel(TabDesign design) {
    switch (design) {
        case TabDesign::OutlinedCapsule: return Tr("Outlined capsule");
        case TabDesign::Boxes:           return Tr("Boxes");
        case TabDesign::LineBelow:       return Tr("Line below");
        case TabDesign::LineAbove:       return Tr("Line above");
        case TabDesign::Rounded:         return Tr("Rounded tabs");
        case TabDesign::FilledCapsule:
        default:                         return Tr("Filled capsule");
    }
}

void ApplyTabDesign(UltraCanvasTabbedContainer& t, TabDesign design) {
    const ThemeRoles& r = UltraCanvasTheme::Current().roles;
    // The strip behind the tabs: the window's ground a step towards the ink,
    // so a tab in the page's colour stands out from it in a light look and in
    // a dark one.
    const Color strip = Blend(r.ground, r.ink, 0.08);
    const Color hovered = Blend(r.ground, r.ink, 0.13);
    // The lighter strip behind the capsules, whose accent says enough; the
    // other where a look has no such shade (high contrast on white).
    const Color light = r.well != r.panel ? r.well : strip;
    // A tab's outline: the theme's hairline where it shows on that strip (a
    // high contrast look), a step more towards the ink where it does not.
    const Color shaded = Blend(strip, r.ink, 0.2);
    const Color outline = UltraCanvasTheme::Contrast(r.line, strip) > UltraCanvasTheme::Contrast(shaded, strip) ? r.line : shaded;

    // What the designs share, and every field one of them sets: a design
    // starts from the same strip whichever was on it before.
    t.SetTabStyle(TabStyle::Modern);
    t.SetTabBarColor(strip);
    t.tabBorderColor = outline;
    t.SetTabCornerRadius(8.0f);
    t.SetShowTabSeparators(false);
    t.SetPillInset(2, std::max(2, (t.GetTabHeight() - 24) / 2));   // 24 px tall whatever the strip's height
    t.SetPillBorderWidth(1.0f);
    t.SetPillCornerRadius(0.0f);
    t.SetActiveTabIndicatorColor(r.accent);
    t.SetActiveTabIndicatorThickness(3);
    t.SetActiveTabIndicatorEdge(TabIndicatorEdge::Page);
    t.SetActiveTabBackgroundColor(r.panel);
    t.SetActiveTabBorderColor(Colors::Transparent);
    t.SetActiveTabTextColor(r.ink);
    t.SetActiveTabCloseButtonColor(Colors::Transparent);           // the X of every tab
    t.SetModifiedMarkerColor(r.danger);
    t.SetActiveTabMarkerColor(Colors::Transparent);                // the dot of every tab
    t.SetActiveTabIconPlateColor(Colors::Transparent);
    t.SetInactiveTabBackgroundColor(Colors::Transparent);
    t.SetInactiveTabBorderColor(Colors::Transparent);
    t.SetInactiveTabTextColor(r.inkMuted);
    t.SetHoveredTabBackgroundColor(hovered);
    t.SetHoveredTabBorderColor(Colors::Transparent);
    t.SetCloseButtonColor(r.inkMuted);
    t.SetCloseButtonHoverColor(r.ink);
    t.SetNewTabButtonShape(NewTabButtonShape::RoundedSquare);
    t.SetNewButtonColor(Colors::Transparent);
    t.newTabButtonHoverColor = hovered;
    t.newTabButtonIconColor = r.inkMuted;
    t.navButtonBackgroundColor = strip;                            // the arrows of a strip that scrolls
    t.navButtonIconColor = r.inkMuted;

    switch (design) {
        case TabDesign::OutlinedCapsule:
            t.SetTabStyle(TabStyle::Pill);
            t.SetTabBarColor(light);
            t.navButtonBackgroundColor = light;
            t.SetActiveTabBorderColor(r.accent);
            t.SetNewTabButtonShape(NewTabButtonShape::Circle);
            break;
        case TabDesign::Boxes:
            t.SetTabStyle(TabStyle::Pill);
            t.SetPillCornerRadius(4.0f);
            t.SetActiveTabBackgroundColor(r.accentSoft);
            t.SetActiveTabBorderColor(r.accent);
            t.SetInactiveTabBorderColor(outline);
            t.SetHoveredTabBorderColor(r.lineStrong);
            break;
        case TabDesign::LineBelow:
            break;
        case TabDesign::LineAbove:
            t.SetActiveTabIndicatorEdge(TabIndicatorEdge::Outer);
            break;
        case TabDesign::Rounded:
            t.SetTabStyle(TabStyle::Rounded);
            t.SetInactiveTabBackgroundColor(strip);
            break;
        case TabDesign::FilledCapsule:
        default:
            t.SetTabStyle(TabStyle::Pill);
            t.SetTabBarColor(light);
            t.navButtonBackgroundColor = light;
            t.SetActiveTabBackgroundColor(r.accent);
            t.SetActiveTabTextColor(r.onAccent);
            t.SetActiveTabCloseButtonColor(r.onAccent);
            t.SetActiveTabMarkerColor(r.onAccent);
            t.SetActiveTabIconPlateColor(r.panel);                 // a blue icon drowns in a blue accent
            t.SetNewTabButtonShape(NewTabButtonShape::Circle);
            break;
    }
    t.InvalidateTabbar();
}

std::shared_ptr<UltraCanvasGalleryPicker> CreateTabDesignPicker(const std::string& id, TabDesign current,
                                                                std::function<void(TabDesign)> onPicked,
                                                                const TabDesignPickerOptions& options) {
    const int room = std::max(kMinColumn / 2, options.width - 2 * kGalleryPadding);
    const int columns = std::max(1, (room + kGalleryGap) / (kMinColumn + kGalleryGap));
    const int tileWidth = (room - (columns - 1) * kGalleryGap) / columns;
    const int pictureWidth = tileWidth - 2 * kTileFrame;

    std::vector<GalleryPickerItem> items;
    int pictureHeight = 0;
    for (TabDesign design : AllTabDesigns()) {
        auto example = MakeExample(id + "-" + TabDesignId(design), pictureWidth, options);
        pictureHeight = std::max(pictureHeight, static_cast<int>(example->GetHeight()));
        GalleryPickerItem item;
        item.title = TabDesignLabel(design);
        item.picture = example;
        items.push_back(std::move(item));
    }

    auto picker = std::make_shared<UltraCanvasGalleryPicker>(id, 0.0f, 0.0f, static_cast<float>(options.width), 0.0f);
    picker->SetTileSize(tileWidth, kTileFrame + pictureHeight + kTileTitle, pictureHeight);
    picker->SetItems(items);
    const float height = static_cast<float>(picker->ContentHeightFor(options.width));
    picker->SetBounds(Rect2Df(0.0f, 0.0f, static_cast<float>(options.width), height));
    picker->size.width = CSSLayout::Dimension::Px(static_cast<float>(options.width));
    picker->size.height = CSSLayout::Dimension::Px(height);
    picker->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    picker->SetAccessibleName(Tr("Tab style"));
    SetPickedTabDesign(*picker, current);
    if (onPicked) {
        picker->onSelectionChanged = [onPicked = std::move(onPicked)](int index) {
            const std::vector<TabDesign>& all = AllTabDesigns();
            if (index >= 0 && index < static_cast<int>(all.size())) onPicked(all[static_cast<size_t>(index)]);
        };
    }
    UltraCanvasThemeFollow::Style(picker, "examples", [](UltraCanvasGalleryPicker& p, const UltraCanvasTheme& theme) {
        const std::vector<TabDesign>& all = AllTabDesigns();
        const std::vector<GalleryPickerItem>& shown = p.GetItems();
        for (size_t i = 0; i < shown.size() && i < all.size(); ++i)
            if (auto* example = dynamic_cast<UltraCanvasTabbedContainer*>(shown[i].picture.get()))
                StyleExample(*example, all[i], theme);
        p.RequestRedraw();
    });
    return picker;
}

TabDesignPage MakeTabDesignPage(const std::string& id, TabDesign current, std::function<void(TabDesign)> onPicked,
                                const TabDesignPickerOptions& options) {
    SettingsPageKit::PageParts parts = SettingsPageKit::MakePage(
            id, Tr("Tab style"),
            options.showUnsavedDot
                ? Tr("How the tabs look. In each example the middle tab is the open one, and the dot marks unsaved changes:")
                : Tr("How the tabs look. In each example the middle tab is the open one:"),
            /*scrolls=*/true);
    parts.notes->SetVisible(false);   // the examples need none, and an empty block is a grey line
    // The words as wide as the examples: a window with less room than the kit's
    // pages have says so in the options.
    if (auto* caption = parts.page->FindChildById(id + "-caption"))
        caption->size.width = CSSLayout::Dimension::Px(static_cast<float>(options.width));
    TabDesignPage made;
    made.page = parts.page;
    made.designs = CreateTabDesignPicker(id + "-designs", current, std::move(onPicked), options);
    parts.body->AddChild(made.designs);
    return made;
}

void SetPickedTabDesign(UltraCanvasGalleryPicker& picker, TabDesign design) {
    const std::vector<TabDesign>& all = AllTabDesigns();
    const auto at = std::find(all.begin(), all.end(), design);
    picker.SetSelectedIndex(at == all.end() ? -1 : static_cast<int>(at - all.begin()));
}

TabDesign GetPickedTabDesign(const UltraCanvasGalleryPicker& picker) {
    const std::vector<TabDesign>& all = AllTabDesigns();
    const int index = picker.GetSelectedIndex();
    return index >= 0 && index < static_cast<int>(all.size()) ? all[static_cast<size_t>(index)] : all.front();
}

} // namespace UltraCanvas
