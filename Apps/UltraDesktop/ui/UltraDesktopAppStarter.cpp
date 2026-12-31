// Apps/UltraDesktop/ui/UltraDesktopAppStarter.cpp
// The Apps window. See the header.
// Version: 0.10.7 - the corners are the theme's
// Version: 0.10.6 - the room beside the scrollbar is ScrollbarStyle::Gutter()
// Version: 0.10.5 - the search ignores capitals in every script; an accent may be left out
// Version: 0.10.4 - added programs among the installed ones: names are in the order of the interface's language, accents with their letter
// Version: 0.10.3 - Open(over): measured and centred on the desktop's monitor, not on whichever
//                   the platform first put the new window on
// Version: 0.10.2 - the boxed cards' sub-category names smaller (8.5 px, was
//                   11) and centred over their boxes
// Version: 0.10.1 - a drop of applications and other files at once says
//                   both in the status: how many were added, which were not
// Version: 0.10.0 - the display switch as icons (cards first, the default),
//                   the group headings smaller (their size a choice, the
//                   card's heading); the settings button at the head's right
//                   end; the cards' "boxed" style - each sub-category in a
//                   box of its own; applications dropped on the window are
//                   added (AddFiles), Remove from Apps window (RemoveApp, the
//                   Delete key), Properties (ShowProperties) and the start
//                   options every start uses
// Version: 0.9.1 - an application's name on its tile in the regular weight,
//                  not bold: bold is the headings'
// Version: 0.9.0 - every tile on one grid of columns: a sub-category takes
//                  its tiles' columns, and the group boxes share the columns
//                  across the window; the icon's plate is a choice, off to
//                  begin with; the page's width counts the scrollbar's track,
//                  and the cards and boxes reach to 6 px of it, not a second
//                  track's width short (kScrollbarGap)
// Version: 0.8.0 - the tree beside a list again, as a third display; a
//                  magnifier in the filter box
// Version: 0.7.0 - group boxes as a second display, the switch to it; the
//                  Pinned and ULTRA OS app suite groups
// Version: 0.6.0 - a card per category, the window fitted to them and centred;
//                  no tree-and-list view
// Version: 0.5.0 - the colours from the theme in force (headings, the status, the
//                  drag label), again when it changes while the window is open
// Version: 0.4.0 - drag an application onto another category; Move to; folder categories
// Version: 0.3.0 - categories, Recent, tiles and tree-and-list, read after the window is open
// Version: 0.2.0 - pin to the taskbar
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopAppStarter.h"
#include "UltraDesktopAppProperties.h"

#include "UltraCanvasButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDebug.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasDesktopShell.h"
#include "UltraCanvasGroupBox.h"
#include "UltraCanvasImageElement.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasListView.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasSegmentedControl.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasTreeView.h"
#include "UltraCanvasUtils.h"
#include "UltraCanvasWindow.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cmath>
#include <map>
#include <mutex>
#include <set>
#include <thread>

using namespace UltraCanvas;

namespace UltraDesktop {
namespace {

// The window as it opens: wide enough for eight tiles beside a category's
// name, and - until the applications are there - this high. FitWindow gives
// it the height its cards need.
constexpr int kWindowWidth = 1140;
constexpr int kWindowHeight = 640;
constexpr int kMinWindowHeight = 320;
constexpr float kPagePadding = 10;
constexpr float kHeadHeight = 30;      // the filter box's row
constexpr float kPageGap = 8;          // between that row and the cards
// Between the cards and the scrolling area's scrollbar: enough for a card's
// own right edge to show. The area keeps the bar's track clear of its
// children itself, so this is no room for the bar (it was 16 px until 0.9.0,
// a second track's width of nothing beside the first).
constexpr float kScrollbarGap = 6;
// A category's card: the bar, the name and the count, the tiles.
constexpr float kCardGap = 8;          // between two cards
constexpr float kCardPadding = 10;     // above and below a card's content
constexpr float kCardRadius = 14;
constexpr float kBarWidth = 4;
constexpr float kTitleWidth = 180;     // the column the name and the count stand in
constexpr float kColumnGap = 14;       // bar - name - tiles
constexpr float kSubHeadingHeight = 20;
constexpr float kSubHeadingIndent = 8;  // a sub-category's heading, in from its tiles' edge
constexpr float kSubHeadingClear = 10;  // at least this far from the next sub-category's heading
// A group box: the caption strip over the tiles, the padding round them.
constexpr float kBoxHeader = 26;
// The cards' "boxed" style: a sub-category's box - its padding at the sides
// and the foot, its name's line on top, the room between two boxes, its
// corners and its name's size; the name is centred over the box.
constexpr float kSubBoxPad = 6;
constexpr float kSubBoxTitle = 17;
constexpr float kSubBoxGap = 8;
constexpr float kSubBoxRadius = 8;
constexpr float kSubBoxTitleSize = 8.5f;   // a quiet caption, a quarter below the tiles' names
constexpr float kBoxPadding = 8;
// A tile: the icon (on its plate, where the person chose one), two lines of
// the name under it. kTileWidth is a card's tile and the narrowest a group
// box's is (TileGrid).
constexpr float kTileWidth = 104;
constexpr float kTileHeight = 110;
constexpr float kPlate = 56;
constexpr float kPlateRadius = 12;
constexpr float kPlateTop = 4;
constexpr int kTileIcon = 44;
constexpr float kGap = 4;
constexpr auto kListFresh = std::chrono::minutes(2);   // a kept list older than this is read again
// The tree display: the tree's width, the list's icons.
constexpr float kTreeWidth = 250;
constexpr int kListIcon = 24;
constexpr int kDragDistance = 6;                       // px the pointer moves before a press is a drag

// The window's colours are the theme's: a card is a panel with a hairline
// round it, an icon's plate a raised surface, a category's name in ink, its
// count, a sub-heading and the status in muted ink.
const ThemeRoles& Roles() { return UltraCanvasTheme::Current().roles; }

// The bar at a card's left edge: one of three colours, by what the category
// is for - what was just used and what work is done with; what talks to the
// network or plays; games, tools and the machine itself (a maker's folder
// with them).
Color CardAccent(AppCategory category) {
    switch (category) {
        case AppCategory::Recent:
        case AppCategory::Pinned:
        case AppCategory::Suite:
        case AppCategory::Office:
        case AppCategory::Graphics:
        case AppCategory::CAD:
            return Color(14, 147, 132, 255);    // teal
        case AppCategory::Internet:
        case AppCategory::Video:
        case AppCategory::Audio:
            return Color(217, 45, 32, 255);     // red
        default:
            return Color(220, 104, 3, 255);     // amber
    }
}

// The columns every tile of a display stands in: `tile` wide, `gap` apart,
// `perLine` of them to a line. A sub-category takes whole columns of it, so
// its tiles stand under the tiles of the line above and beside those of the
// group next to it, however long its heading is.
struct TileGrid {
    float tile = kTileWidth;
    float gap = kGap;
    int perLine = 1;
    float Pitch() const { return tile + gap; }
    // `columns` columns, from the first one's left edge to the last one's right.
    float Span(int columns) const { return static_cast<float>(columns) * Pitch() - gap; }
};

// How many tiles one line of a card holds when the card is `cardWidth` wide.
int TilesPerLine(float cardWidth) {
    const float room = cardWidth - kBarWidth - kTitleWidth - 3 * kColumnGap;
    return std::max(1, static_cast<int>((room + kGap) / (kTileWidth + kGap)));
}

// The cards' columns: every card is as wide as the next and starts its tiles
// at the same place, so one grid of the narrowest tiles serves them all.
TileGrid CardGrid(float cardWidth) {
    TileGrid grid;
    grid.perLine = TilesPerLine(cardWidth);
    return grid;
}

// A name as a tile shows it: a place to break the line wherever a person
// would break it - after a space, a '-', a '.' or a '_', and where a small
// letter is followed by a capital ("Ultra|Clipboard", "SmartHome|Center",
// "UltraNet|Monitor") - so a name too long for one line goes on two at a
// word, not in the middle of one ("UltraClipboa-rd"). The places are
// zero-width spaces: invisible, and the line is broken there only when the
// name does not fit.
std::string TileCaption(const std::string& name) {
    static const std::string kBreak = "\xE2\x80\x8B";   // U+200B ZERO WIDTH SPACE
    std::string caption;
    caption.reserve(name.size() + 8);
    for (size_t i = 0; i < name.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(name[i]);
        caption += name[i];
        if (i + 1 >= name.size()) break;
        const unsigned char next = static_cast<unsigned char>(name[i + 1]);
        if (c == '-' || c == '.' || c == '_') {
            if (next != ' ') caption += kBreak;
        } else if (std::islower(c) && std::isupper(next)) {
            caption += kBreak;
        }
    }
    return caption;
}

// The group boxes' columns, for one of two boxes side by side on a page
// `pageWidth` wide; a box across the page holds twice as many. The columns
// run through the window: between two tiles is what lies between the last
// tile of the left box and the first of the right one - a box's padding and
// hairline twice, and the gap between the boxes - so a tile of a box across
// the page stands over the tiles of the two boxes under it. The tiles take
// what is left of the width: kTileWidth at least, but for a box too narrow
// for one such tile, which has the one column it can.
TileGrid BoxGrid(float pageWidth) {
    const float between = 2 * kBoxPadding + 2 + kCardGap;
    const float half = (pageWidth - kCardGap) / 2;          // one box of two
    const float room = half + kCardGap;                     // perLine columns, gap and all
    TileGrid grid;
    grid.perLine = std::max(1, static_cast<int>(room / (kTileWidth + between)));
    const float pitch = room / static_cast<float>(grid.perLine);
    // A whole number of pixels for the tile and the rest for the gap: the
    // columns stay where they are, and the line is a hair short of the box
    // rather than a hair over it.
    grid.tile = std::max(48.0f, std::floor(pitch - between));
    grid.gap = std::max(0.0f, pitch - grid.tile);
    return grid;
}

std::string IconsDir() {
    return NormalizePath(GetResourcesDir() + "media/icons/appstarter/");
}

// ===== THE KEPT LIST =====
// One list for every Apps window: read once ahead of time by the desktop
// (Preload), shown at once by the next Open and read again behind it.
struct KeptList {
    std::mutex mutex;
    AppList apps;
    std::chrono::steady_clock::time_point read;
    std::atomic<bool> reading{false};
};

KeptList& Kept() {
    static KeptList* kept = new KeptList;   // never destroyed: a reader may outlive main
    return *kept;
}

AppList ReadApplications() {
    auto apps = std::make_shared<const std::vector<UCDesktopEntry>>(
        UltraCanvasDesktopShell::ListApplications(kTileIcon));
    KeptList& kept = Kept();
    std::lock_guard<std::mutex> lock(kept.mutex);
    kept.apps = apps;
    kept.read = std::chrono::steady_clock::now();
    return apps;
}

bool SameApplications(const AppList& a, const AppList& b) {
    if (!a || !b || a->size() != b->size()) return false;
    for (size_t i = 0; i < a->size(); ++i) {
        const UCDesktopEntry& x = (*a)[i];
        const UCDesktopEntry& y = (*b)[i];
        if (x.name != y.name || x.exec != y.exec || x.iconFile != y.iconFile || x.categories != y.categories) {
            return false;
        }
    }
    return true;
}

// A display's name as kept: "groups" or "tree", anything else the default,
// "cards".
std::string ChosenDisplay(const std::string& display) {
    return display == "groups" || display == "tree" ? display : "cards";
}

// A display's segment in the switch: cards, group boxes, the tree.
int DisplayIndex(const std::string& display) {
    return display == "groups" ? 1 : display == "tree" ? 2 : 0;
}

std::shared_ptr<UltraCanvasLabel> MakeHeading(const std::string& id, const std::string& text, float size,
                                              const Color& color) {
    auto label = CreateLabel(id, text);
    label->SetFontSize(size);
    label->SetFontWeight(FontWeight::Bold);
    label->SetTextColor(color);
    label->layoutItem.SetFlexShrink(0.0f);
    return label;
}

} // namespace

UltraDesktopAppStarter::UltraDesktopAppStarter(Hooks hooks) : hooks_(std::move(hooks)) {}

UltraDesktopAppStarter::~UltraDesktopAppStarter() {
    if (themeHandler_ != 0) UltraCanvasTheme::RemoveChangeHandler(themeHandler_);
}

void UltraDesktopAppStarter::Preload() {
    KeptList& kept = Kept();
    if (kept.reading.exchange(true)) return;
    std::thread([]() {
        ReadApplications();
        Kept().reading.store(false);
    }).detach();
}

void UltraDesktopAppStarter::Open(UltraCanvasWindowBase* over) {
    WindowConfig config;
    config.title = Tr("Applications");
    config.width = kWindowWidth;
    config.height = kWindowHeight;
    config.minWidth = 460;
    config.minHeight = kMinWindowHeight;
    window_ = CreateWindow(config);
    if (!window_) return;
    // Onto the desktop's monitor first: the size and the centring below go
    // by the monitor the window is on, which for a new window is wherever
    // the platform put it.
    if (over) window_->CenterOnScreenOfWindow(over);
    open_ = true;
    fitted_ = false;
    {
        // Centred, a bar's thickness from every edge of the screen at least.
        int sx = 0, sy = 0, sw = 0, sh = 0;
        window_->GetScreenBounds(sx, sy, sw, sh);
        if (sw > 0 && sh > 0) {
            const int margin = std::max(0, hooks_.screenMargin);
            const int w = std::max(config.minWidth, std::min(kWindowWidth, sw - 2 * margin));
            const int h = std::max(config.minHeight, std::min(kWindowHeight, sh - 2 * margin));
            if (w != kWindowWidth || h != kWindowHeight) window_->SetWindowSize(w, h);
            window_->CenterOnScreen();
        }
    }
    window_->onWindowClosed = [this]() { open_ = false; };

    auto page = CreateContainer("appsPage", 0, 0, 0, 0);
    page->layout.SetFlexColumn().SetFlexGap(kPageGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    page->SetPadding(kPagePadding);

    // The head: the display, the filter, the count.
    auto head = CreateContainer("appsHead", 0, 0, 0, 0);
    head->layout.SetFlexRow().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    head->layoutItem.SetFlexShrink(0.0f);
    head->size.height = CSSLayout::Dimension::Px(kHeadHeight);
    display_ = ChosenDisplay(hooks_.display);
    // As wide as its captions, in whichever language.
    // An icon per display, each naming itself in its tooltip.
    displaySwitch_ = std::make_shared<UltraCanvasSegmentedControl>("appsDisplay");
    displaySwitch_->SetWidthMode(SegmentWidthMode::FitContent);
    {
        SegmentedControlStyle style = displaySwitch_->GetStyle();
        style.paddingHorizontal = 10;
        style.iconAsMask = true;  // the icons in the segments' text colour
        displaySwitch_->SetStyle(style);
    }
    displaySwitch_->size.height = CSSLayout::Dimension::Px(28);
    // Cards, group boxes, the tree: in this order (DisplayIndex).
    const std::string icons = GetResourcesDir() + "media/icons/menu/";
    displaySwitch_->AddSegment("", NormalizePath(icons + "apps-cards.svg"));
    displaySwitch_->AddSegment("", NormalizePath(icons + "apps-groups.svg"));
    displaySwitch_->AddSegment("", NormalizePath(icons + "apps-tree.svg"));
    displaySwitch_->SetSegmentTooltip(0, Tr("Cards: a card per category"));
    displaySwitch_->SetSegmentTooltip(1, Tr("Group boxes: the groups in titled boxes"));
    displaySwitch_->SetSegmentTooltip(2, Tr("Tree: the categories as a tree beside a list"));
    displaySwitch_->SetSelectedIndex(DisplayIndex(display_));
    displaySwitch_->onSegmentSelected = [this](int index) {
        SetDisplay(index == 1 ? "groups" : index == 2 ? "tree" : "cards");
    };
    displaySwitch_->layoutItem.SetFlexShrink(0.0f);
    head->AddChild(displaySwitch_);
    filterBox_ = CreateTextInput("appsFilter", 0, 0, 260, 28);
    filterBox_->SetPlaceholder(Tr("Find an application…"));
    // The magnifier before the text, in the placeholder's colour.
    filterBox_->SetLeadingIcon(NormalizePath(GetResourcesDir() + "media/icons/menu/search.svg"), 14);
    filterBox_->onTextChanged = [this](const std::string& text) {
        filter_ = text;
        Rebuild();
    };
    filterBox_->layoutItem.SetFlexGrow(1.0f);
    head->AddChild(filterBox_);
    status_ = CreateLabel("appsStatus", Tr("Loading applications…"));
    status_->SetThemeVariant(LabelVariant::Muted);   // muted ink, now and after a theme change
    status_->SetTextColor(Roles().inkMuted);
    status_->layoutItem.SetFlexShrink(0.0f);
    head->AddChild(status_);
    // The launcher's settings (UOS-Settings > Apps > Apps window), at the
    // head's right end: a gear, drawn in the text colour.
    if (hooks_.openSettings) {
        settingsButton_ = std::make_shared<UltraCanvasButton>("appsSettings", 0, 0, 28, 28, "");
        settingsButton_->SetIcon(NormalizePath(GetResourcesDir() + "media/icons/menu/settings.svg"));
        settingsButton_->SetIconSize(18, 18);
        settingsButton_->SetUseIconAsMask(true);
        settingsButton_->SetIconMaskColor(Roles().ink);
        ButtonStyle style = settingsButton_->GetStyle();
        style.normalColor = Colors::Transparent;
        style.hoverColor = Roles().hover;
        style.pressedColor = Roles().pressed;
        style.borderWidth = 0;
        style.cornerRadius = ThemeRadius::Control;
        settingsButton_->SetStyle(style);
        settingsButton_->SetTooltip(Tr("Settings of the Apps window"));
        settingsButton_->layoutItem.SetFlexShrink(0.0f);
        auto open = hooks_.openSettings;
        settingsButton_->onClick = [open]() { open(); };
        head->AddChild(settingsButton_);
    }
    page->AddChild(head);

    body_ = CreateContainer("appsBody", 0, 0, 0, 0);
    body_->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    body_->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    body_->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    page->AddChild(body_);

    window_->AddChild(page);
    {
        // Sized to the window explicitly and on every resize: a percentage
        // would resolve against nothing at the window level.
        auto fit = [page = page.get(), win = window_.get()](int w, int h) {
            page->SetElementAbsolutePosition(Point2Df(0, 0));
            page->SetElementSize(Size2Df(static_cast<float>(std::max(1, w)), static_cast<float>(std::max(1, h))));
            page->InvalidateLayout();
            win->AddDirtyRectangle(Rect2Di(0, 0, w, h));
        };
        int w = 0, h = 0;
        window_->GetWindowSize(w, h);
        fit(w, h);
        // A width that changes how many tiles a line holds - of a card, of a
        // box across the window or of one of two side by side - lays the
        // tiles out again: the suite's box takes another line when its
        // applications no longer fit on one, and gives it back.
        window_->onWindowResize = [this, fit](int w, int h) {
            fit(w, h);
            // At once: the resize is no event of an element the rebuild
            // replaces.
            if (display_ != "tree" && tilesScroll_ && LineLayoutOf(w) != builtLines_) Rebuild();
        };
    }

    // The window first; the applications after it is on screen. A list
    // kept from before is shown as the first thing the UI thread does next,
    // and read again behind it when it is old; without one, the list is
    // read on a thread of its own.
    window_->Show();
    // In front and active, as the desktop's panels are: shown alone, a
    // window from a program Windows does not count as the foreground one
    // (the Win key, caught by a hook; the activation gone elsewhere when
    // this window was last closed) came up under the desktop's own window.
    window_->RaiseAndFocus();
    filterBox_->SetFocus(true);
    // The look changes while the window is open (the desktop's Theme menu,
    // UOS-Settings, the host): the framework re-styles the elements that
    // follow the theme, then ApplyLook rebuilds what this window coloured.
    if (themeHandler_ == 0) {
        themeHandler_ = UltraCanvasTheme::AddChangeHandler([this](const UltraCanvasTheme&) { ApplyLook(); });
    }
    window_->InstallEventFilter("appsDrag", [this](const UCEvent& event) { return OnPointerEvent(event); },
                                {UCEventType::MouseDown, UCEventType::MouseMove, UCEventType::MouseUp});
    // Programs, shortcuts and desktop entries dragged in from a file manager
    // or the desktop are added; the Delete key removes the focused tile's
    // application.
    window_->InstallEventFilter("appsDropIn", [this](const UCEvent& event) { return OnDropEvent(event); },
                                {UCEventType::DragEnter, UCEventType::DragOver, UCEventType::Drop});
    window_->InstallEventFilter("appsKeys", [this](const UCEvent& event) { return OnKeyEvent(event); },
                                {UCEventType::KeyDown});

    // A host that brings its own list (Hooks::applications) is the only
    // source: nothing is read from disk, and the list kept between openings
    // is neither read nor written, so a caller - a test among them - sees
    // exactly what it handed in.
    if (hooks_.applications) {
        auto supplied = hooks_.applications;
        work_.Run<AppList>([supplied]() { return supplied(); },
                           [this](AppList apps) { ShowApps(std::move(apps)); });
        return;
    }

    AppList kept;
    bool fresh = false;
    {
        KeptList& k = Kept();
        std::lock_guard<std::mutex> lock(k.mutex);
        kept = k.apps;
        fresh = kept && std::chrono::steady_clock::now() - k.read < kListFresh;
    }
    if (kept) {
        work_.Run<AppList>([kept]() { return kept; }, [this](AppList apps) { ShowApps(std::move(apps)); });
    }
    if (!fresh) {
        work_.Run<AppList>([]() { return ReadApplications(); }, [this](AppList apps) {
            if (!SameApplications(apps, sourceApps_)) ShowApps(std::move(apps));
        });
    }
}

void UltraDesktopAppStarter::ApplyLook() {
    if (!open_ || !window_) return;
    if (status_) status_->SetTextColor(Roles().inkMuted);
    if (settingsButton_) {
        settingsButton_->SetIconMaskColor(Roles().ink);
        ButtonStyle style = settingsButton_->GetStyle();
        style.hoverColor = Roles().hover;
        style.pressedColor = Roles().pressed;
        settingsButton_->SetStyle(style);
    }
    // The cards, the tiles, the tree's list and the drag label take the
    // theme as they are made: made again.
    HideDragLabel();
    lookChanged_ = true;
    RebuildSoon();
}

void UltraDesktopAppStarter::SetCardLook(const std::string& cardStyle, int headingSize) {
    const std::string style = cardStyle == "boxed" ? "boxed" : "classic";
    if (style == hooks_.cardStyle && headingSize == hooks_.headingSize) return;
    hooks_.cardStyle = style;
    hooks_.headingSize = headingSize;
    // Only the cards show either; the other displays take them when the
    // person switches to the cards.
    if (open_ && window_ && display_ == "cards") Rebuild();
}

void UltraDesktopAppStarter::SetDisplay(const std::string& display) {
    const std::string chosen = ChosenDisplay(display);
    if (chosen == display_) return;
    display_ = chosen;
    if (hooks_.setDisplay) hooks_.setDisplay(display_);
    // From the top: the other display is laid out differently, so the place
    // scrolled to means nothing in it.
    if (tilesScroll_) tilesScroll_->ScrollToVertical(0);
    // Now: the switch is in the head, which a rebuild leaves alone.
    Rebuild();
}

void UltraDesktopAppStarter::SetOptions(const std::string& display, size_t splitAbove, size_t recentShown,
                                        bool iconPlate) {
    const std::string chosen = ChosenDisplay(display);
    const bool displayChanged = chosen != display_;
    if (!displayChanged && splitAbove == hooks_.splitAbove && recentShown == hooks_.recentShown &&
        iconPlate == hooks_.iconPlate) {
        return;
    }
    hooks_.display = chosen;
    hooks_.splitAbove = splitAbove;
    hooks_.recentShown = recentShown;
    hooks_.iconPlate = iconPlate;
    if (!open_ || !window_) return;
    if (displayChanged) {
        // As the window's own switch does it, but for telling the desktop,
        // which is where this comes from.
        display_ = chosen;
        if (displaySwitch_) displaySwitch_->SetSelectedIndex(DisplayIndex(display_));
        if (tilesScroll_) tilesScroll_->ScrollToVertical(0);
    }
    Rebuild();
}

void UltraDesktopAppStarter::Raise(UltraCanvasWindowBase* over) {
    if (!window_) return;
    if (window_->IsMinimized()) window_->Restore();
    window_->MoveToScreenOfWindow(over);
    // Minimised or under other windows, it comes back (RaiseAndFocus
    // restores a minimised window), with the filter box ready to type in.
    window_->RaiseAndFocus();
    if (filterBox_) filterBox_->SetFocus(true);
}

void UltraDesktopAppStarter::Close() {
    if (window_) window_->Close();
}

void UltraDesktopAppStarter::ShowApps(AppList apps) {
    if (!open_ || !window_ || !apps) return;
    sourceApps_ = std::move(apps);
    ComposeApps();
    Rebuild();
}

void UltraDesktopAppStarter::Rebuild() {
    if (!body_) return;
    // What the page holds is thrown away and built again - but for the
    // scrolling area of the cards and the group boxes, which is kept while
    // there is something to show in it (BuildTiles), and with it the place
    // the user scrolled to; and the tree pane, which is kept while the tree
    // is on screen and only has its rows replaced (FillTree). Replacing the
    // elements threw the view away with them: the category the user had
    // chosen, the rows they had opened and where they had scrolled to all
    // went, on every keystroke in the filter box.
    const auto dropThePane = [this]() {
        body_->ClearChildren();
        tilesScroll_.reset();
        tilesArea_ = nullptr;
        tree_.reset();
        list_.reset();
        listModel_.reset();
    };
    // The tiles and the places they can be dropped are made again whichever
    // way the page is built, so they are forgotten here rather than in
    // dropThePane, which a kept pane does not call.
    tileApps_.clear();
    dropZones_.clear();
    nodeGroup_.clear();
    nodeApps_.clear();
    listed_.clear();
    if (!apps_) {
        dropThePane();
        status_->SetText(Tr("Loading applications…"));
        return;
    }

    AppGroupingOptions options;
    options.keyOf = hooks_.keyOf;
    if (hooks_.recent) options.recent = hooks_.recent();
    options.recentShown = hooks_.recentShown;
    options.splitAbove = hooks_.splitAbove;
    options.filter = filter_;
    if (hooks_.moved) options.moved = hooks_.moved();
    options.suite = true;
    if (display_ == "groups" && hooks_.pinned) options.pinned = hooks_.pinned();
    groups_ = GroupApplications(*apps_, options);
    const std::vector<AppGroup>& groups = groups_;

    size_t shown = 0;
    for (const AppGroup& group : groups) {
        if (IsCategoryGroup(group.category)) shown += group.count;
    }
    status_->SetText(TrF("{0} of {1} applications", std::to_string(shown), std::to_string(apps_->size())));
    // What was just added or removed says so, once, in place of the count.
    if (!notice_.empty()) {
        status_->SetText(notice_);
        notice_.clear();
    }

    // A pane is kept only while it is the thing on screen, there is
    // something to show in it and the theme has not changed under it.
    const bool tree = display_ == "tree";
    const bool keepTreePane = !groups.empty() && tree && tree_ && list_ && listModel_ && !lookChanged_;
    const bool keepTilesPane = !groups.empty() && !tree && tilesScroll_;
    lookChanged_ = false;
    if (!keepTreePane && !keepTilesPane) dropThePane();

    if (groups.empty()) {
        auto none = CreateLabel("appsNone", filter_.empty() ? Tr("No applications were found.")
                                                            : TrF("No application matches \"{0}\".", filter_));
        none->SetThemeVariant(LabelVariant::Muted);
        none->SetTextColor(Roles().inkMuted);
        body_->AddChild(none);
    } else if (tree) {
        // The tree keeps the window's height: it scrolls in its own pane.
        if (keepTreePane) FillTree(groups);
        else BuildTreeAndList(groups);
    } else {
        const float cardsHeight = BuildTiles(groups);
        if (!fitted_ && filter_.empty()) FitWindow(cardsHeight);
    }
    body_->InvalidateLayout();
    body_->RequestRedraw();
}

// ===== THE CARDS AND THE GROUP BOXES =====

float UltraDesktopAppStarter::BuildTiles(const std::vector<AppGroup>& groups) {
    // The area is made once and filled again after that, so the user keeps
    // their place in the list while they type in the filter box.
    const bool fresh = !tilesScroll_;
    const int wasAt = fresh ? 0 : tilesScroll_->GetVerticalScrollPosition();
    if (fresh) {
        tilesScroll_ = CreateScrollableContainer("appsTiles", 0, 0, 0, 0, true, false);
        tilesScroll_->layout.SetFlexColumn().SetFlexGap(kCardGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        tilesScroll_->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
        tilesScroll_->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    } else {
        tilesScroll_->ClearChildren();
    }
    UltraCanvasContainer* scroll = tilesScroll_.get();

    // What the groups will need, worked out as they are made: the layout
    // has not run yet, and FitWindow sizes the window before it does.
    int windowWidth = 0, windowHeight = 0;
    if (window_) window_->GetWindowSize(windowWidth, windowHeight);
    const float pageWidth = PageWidthOf(windowWidth);
    builtLines_ = LineLayoutOf(windowWidth);
    tileNo_ = 0;
    const float height = display_ == "groups" ? BuildGroupBoxes(scroll, groups, pageWidth)
                                              : BuildCards(scroll, groups, pageWidth);

    tilesArea_ = scroll;
    if (fresh) body_->AddChild(tilesScroll_);
    scroll->InvalidateLayout();
    // Back where the user was. A filter that shortens the list clamps this
    // to the new end at the next layout, which is what scrolling past the
    // end would do anyway.
    scroll->ScrollToVertical(wasAt);
    return height;
}

float UltraDesktopAppStarter::PageWidthOf(int windowWidth) const {
    // The window less the page's padding, the scrolling area's own track -
    // its vertical scrollbar is always there, and the children are laid out
    // clear of it - and the gap each card and row leaves beside that. (The
    // track was not counted until the grid needed the width to the pixel: a
    // line was reckoned 16 px wider than it was, and a tile too many.)
    const float track = tilesScroll_
            ? static_cast<float>(tilesScroll_->GetContainerStyle().scrollbarStyle.Gutter()) : 0.0f;
    return static_cast<float>(windowWidth) - 2 * kPagePadding - track - kScrollbarGap;
}

int UltraDesktopAppStarter::LineLayoutOf(int windowWidth) const {
    const float pageWidth = PageWidthOf(windowWidth);
    if (display_ != "groups") return TilesPerLine(pageWidth);
    // The group boxes' tiles are as wide as the window lets them be, so
    // every other width is another layout.
    return windowWidth;
}

float UltraDesktopAppStarter::BuildCards(UltraCanvasContainer* scroll, const std::vector<AppGroup>& groups,
                                         float cardWidth) {
    const TileGrid grid = CardGrid(cardWidth);
    float cardsHeight = 0;
    const ThemeRoles& roles = Roles();
    for (const AppGroup& group : groups) {
        auto card = CreateContainer("appsCard:" + group.key, 0, 0, 0, 0);
        card->layout.SetFlexRow().SetFlexGap(kColumnGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        card->layoutItem.SetFlexShrink(0.0f);
        card->SetBackgroundColor(roles.panel);
        card->SetBorders(1, roles.line, kCardRadius);
        card->SetPadding(kCardPadding, kColumnGap, kCardPadding, 0);
        card->SetMargin(0, kScrollbarGap, 0, 0);
        if (IsCategoryGroup(group.category)) dropZones_.push_back({card.get(), group.key});

        // The bar at the left edge, in the category's colour.
        auto bar = CreateContainer("appsBar:" + group.key, 0, 0, 0, 0);
        bar->size.width = CSSLayout::Dimension::Px(kBarWidth);
        bar->layoutItem.SetFlexShrink(0.0f).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        bar->SetBackgroundColor(CardAccent(group.category));
        bar->SetBorderRadius(kBarWidth / 2);
        bar->SetMargin(6, 0);
        card->AddChild(bar);

        // The category's name over how many applications it holds.
        auto titles = CreateContainer("appsTitles:" + group.key, 0, 0, 0, 0);
        titles->layout.SetFlexColumn().SetFlexGap(4).SetFlexAlignItems(CSSLayout::AlignItems::Stretch)
                      .SetFlexJustifyContent(CSSLayout::JustifyContent::Center);
        titles->size.width = CSSLayout::Dimension::Px(kTitleWidth);
        titles->layoutItem.SetFlexShrink(0.0f).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        auto title = MakeHeading("appsTitle:" + group.key, AppGroupDisplayName(group),
                                 static_cast<float>(std::clamp(hooks_.headingSize, 8, 32)), roles.ink);
        title->SetWrap(TextWrap::WrapWord);
        title->SetAlignment(TextAlignment::Left, VerticalAlignment::Middle);
        titles->AddChild(title);
        auto count = CreateLabel("appsCount:" + group.key,
                                 TrN("1 app", "{n} apps", static_cast<long long>(group.count)));
        count->SetFontSize(12);
        count->SetThemeVariant(LabelVariant::Muted);
        count->SetTextColor(roles.inkMuted);
        count->layoutItem.SetFlexShrink(0.0f);
        titles->AddChild(count);
        card->AddChild(titles);

        // Its applications, to the right of the name.
        auto tiles = CreateContainer("appsSections:" + group.key, 0, 0, 0, 0);
        tiles->layout.SetFlexRow().SetFlexWrap(CSSLayout::FlexWrap::Wrap)   // the gaps: AddSections
                     .SetFlexAlignItems(CSSLayout::AlignItems::Start)
                     .SetFlexAlignContent(CSSLayout::AlignContent::Center);
        tiles->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
        const float tilesHeight = AddSections(tiles.get(), group, grid.tile, grid.gap, grid.perLine,
                                              hooks_.cardStyle == "boxed");
        card->AddChild(tiles);
        scroll->AddChild(card);
        if (cardsHeight > 0) cardsHeight += kCardGap;
        cardsHeight += tilesHeight + 2 * kCardPadding + 2;   // and the card's two hairlines
    }
    return cardsHeight;
}

float UltraDesktopAppStarter::BuildGroupBoxes(UltraCanvasContainer* scroll, const std::vector<AppGroup>& groups,
                                              float pageWidth) {
    // The rows: Pinned beside Recent (either alone across the row when the
    // other is not there), the suite across the row, then the categories
    // two by two - the last one alone across its row when they are odd.
    std::vector<std::vector<const AppGroup*>> rows;
    std::vector<const AppGroup*> top;
    const AppGroup* suite = nullptr;
    std::vector<const AppGroup*> categories;
    for (const AppGroup& group : groups) {
        if (group.category == AppCategory::Pinned || group.category == AppCategory::Recent) {
            top.push_back(&group);
        } else if (group.category == AppCategory::Suite) {
            suite = &group;
        } else {
            categories.push_back(&group);
        }
    }
    if (!top.empty()) rows.push_back(top);
    if (suite) rows.push_back({suite});
    for (size_t i = 0; i < categories.size(); i += 2) {
        std::vector<const AppGroup*> row = {categories[i]};
        if (i + 1 < categories.size()) row.push_back(categories[i + 1]);
        rows.push_back(row);
    }

    const UltraCanvasTheme& theme = UltraCanvasTheme::Current();
    GroupBoxVisualStyle look = GroupBoxVisualStyle::FromTheme(theme);
    look.contentPadding = kBoxPadding;
    look.cornerRadius = ThemeRadius::Control;
    look.titleFont.fontSize = 12.0f;

    // One grid of columns for every box: a box across the window holds
    // twice the columns of one of two side by side, at the same places.
    const TileGrid grid = BoxGrid(pageWidth);
    float height = 0;
    for (size_t r = 0; r < rows.size(); ++r) {
        auto row = CreateContainer("appsRow:" + std::to_string(r), 0, 0, 0, 0);
        row->layout.SetFlexRow().SetFlexGap(kCardGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        row->layoutItem.SetFlexShrink(0.0f);
        row->SetMargin(0, kScrollbarGap, 0, 0);
        const int perLine = rows[r].size() > 1 ? grid.perLine : 2 * grid.perLine;
        float rowHeight = 0;
        for (const AppGroup* group : rows[r]) {
            const std::string title = group->category == AppCategory::Recent ? Tr("Recently used apps")
                                                                              : AppGroupDisplayName(*group);
            auto box = std::make_shared<UltraCanvasGroupBox>("appsBox:" + group->key, title);
            box->SetFrameStyle(GroupBoxFrameStyle::Header);
            box->SetVisualStyle(look);
            box->layout.SetFlexRow().SetFlexWrap(CSSLayout::FlexWrap::Wrap)   // the gaps: AddSections
                       .SetFlexAlignItems(CSSLayout::AlignItems::Start)
                       .SetFlexAlignContent(CSSLayout::AlignContent::Start);
            box->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
            box->SetTooltip(TrN("1 app", "{n} apps", static_cast<long long>(group->count)));
            if (IsCategoryGroup(group->category)) dropZones_.push_back({box.get(), group->key});
            const float tilesHeight = AddSections(box.get(), *group, grid.tile, grid.gap, perLine);
            rowHeight = std::max(rowHeight, tilesHeight + kBoxHeader + 2 * kBoxPadding + 2);
            row->AddChild(box);
        }
        scroll->AddChild(row);
        if (height > 0) height += kCardGap;
        height += rowHeight;
    }
    return height;
}

float UltraDesktopAppStarter::AddSections(UltraCanvasContainer* into, const AppGroup& group, float tileWidth,
                                          float gap, int perLine, bool boxed) {
    // A grid of tiles - or, where the category is split, one grid under
    // each sub-category's heading, the sub-categories side by side for as
    // long as a line holds them, so three of one application each take one
    // line and not three. Each takes the columns its tiles stand in and the
    // next one starts a gap after it, on a column again: every tile of the
    // group stands in one of `perLine` columns, whichever sub-category it
    // belongs to. (Each used to be as wide as its heading at least, 140 px,
    // and 12 px from the next, so the tiles of one line stood between those
    // of the line above.) The lines the sub-categories fall into are worked
    // out as the layout will break them: `lineColumns` of the line's columns
    // taken, the line `lineHeight` high.
    //
    // A sub-category's block is wider than its tiles by `reach`, most of the
    // gap to the next column, and the blocks are that much closer together:
    // the next one still starts on a column, and the heading - as wide as
    // its block, less its indent - has the room a name over a single tile
    // needs most, kSubHeadingClear short of the next heading. The block
    // that fills its line reaches no further than its tiles, which is where
    // the card or the box ends.
    const ThemeRoles& roles = Roles();
    TileGrid grid;
    grid.tile = tileWidth;
    grid.gap = gap;
    grid.perLine = std::max(1, perLine);
    if (boxed) return AddBoxedSections(into, group, grid.tile, grid.gap, grid.perLine);
    const float between = std::min(grid.gap, std::max(0.0f, kSubHeadingClear - kSubHeadingIndent));
    const float reach = grid.gap - between;
    into->layout.SetFlexGap(kGap, between);
    float tilesHeight = 0, lineHeight = 0;
    int lineColumns = 0;
    for (size_t s = 0; s < group.sections.size(); ++s) {
        const AppSection& section = group.sections[s];
        const int count = static_cast<int>(section.apps.size());
        const int columns = std::max(1, std::min(grid.perLine, count));
        const int lines = (count + grid.perLine - 1) / grid.perLine;
        const float tilesWidth = grid.Span(columns);
        float sectionHeight = static_cast<float>(lines) * (kTileHeight + kGap) - kGap;
        const bool titled = !section.title.empty();
        if (titled) sectionHeight += kSubHeadingHeight;
        if (lineColumns > 0 && lineColumns + columns > grid.perLine) {
            tilesHeight += lineHeight + kGap;
            lineColumns = 0;
            lineHeight = 0;
        }
        lineColumns += columns;
        lineHeight = std::max(lineHeight, sectionHeight);
        const float sectionWidth = tilesWidth + (lineColumns >= grid.perLine ? 0.0f : reach);

        auto part = CreateContainer("appsSection:" + group.key + ":" + std::to_string(s), 0, 0, 0, 0);
        part->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        // Its tiles' columns wide, and `reach`: the lines are where the
        // window's width puts them, and a resize that changes that builds
        // them again
        // (LineLayoutOf), so a group that no longer fits on one line - the
        // suite's, in a narrow window - takes another.
        part->size.width = CSSLayout::Dimension::Px(sectionWidth);
        part->layoutItem.SetFlexShrink(0.0f);
        if (titled) {
            // Longer than its block the heading ends in an ellipsis, and the
            // tooltip has it whole.
            const std::string title = AppSubcategoryDisplayName(section.title);
            auto sub = MakeHeading("appsSub:" + group.key + ":" + std::to_string(s), title, 12, roles.inkMuted);
            sub->size.height = CSSLayout::Dimension::Px(kSubHeadingHeight);
            sub->SetMargin(0, 0, 0, kSubHeadingIndent);
            sub->SetTooltip(title);
            part->AddChild(sub);
        }
        auto tiles = CreateContainer("appsGrid:" + group.key + ":" + std::to_string(s), 0, 0, 0, 0);
        tiles->layout.SetFlexRow().SetFlexWrap(CSSLayout::FlexWrap::Wrap).SetFlexGap(kGap, grid.gap)
                     .SetFlexAlignItems(CSSLayout::AlignItems::Start);
        tiles->layoutItem.SetFlexShrink(0.0f);
        tiles->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Start);
        tiles->size.width = CSSLayout::Dimension::Px(tilesWidth);
        for (size_t index : section.apps) tiles->AddChild(MakeTile(index, grid.tile));
        part->AddChild(tiles);
        into->AddChild(part);
    }
    return tilesHeight + lineHeight;
}

float UltraDesktopAppStarter::AddBoxedSections(UltraCanvasContainer* into, const AppGroup& group,
                                               float tileWidth, float gap, int perLine) {
    // Each sub-category in a box of its own - the window's ground lifted
    // halfway to the card, so a little lighter than the window around the
    // card and set off from the card itself, with a hairline - its name
    // small on top. A box is its tiles' columns wide and its padding; the
    // boxes stand side by side, kSubBoxGap apart, as many as the width of
    // `perLine` columns holds, and they are not held to the card's columns.
    // A section without a name (a group that is not split) has no box.
    const ThemeRoles& roles = Roles();
    TileGrid grid;
    grid.tile = tileWidth;
    grid.gap = gap;
    grid.perLine = std::max(1, perLine);
    const float room = grid.Span(grid.perLine);
    const float chrome = 2 * kSubBoxPad + 2;   // the padding and the hairlines across a box
    const Color fill = roles.ground.Blend(roles.panel, 0.5f);
    into->layout.SetFlexGap(kSubBoxGap, kSubBoxGap);
    float tilesHeight = 0, lineHeight = 0, lineWidth = 0;
    for (size_t s = 0; s < group.sections.size(); ++s) {
        const AppSection& section = group.sections[s];
        const bool titled = !section.title.empty();
        const int count = static_cast<int>(section.apps.size());
        // As many columns as the line holds with the box around them.
        const int most = titled
                ? std::max(1, static_cast<int>((room - chrome + grid.gap) / grid.Pitch()))
                : grid.perLine;
        const int columns = std::max(1, std::min(most, count));
        const int lines = (count + columns - 1) / columns;
        const float tilesWidth = grid.Span(columns);
        const float width = tilesWidth + (titled ? chrome : 0.0f);
        float height = static_cast<float>(lines) * (kTileHeight + kGap) - kGap;
        if (titled) height += kSubBoxTitle + kSubBoxPad + 2;
        if (lineWidth > 0 && lineWidth + kSubBoxGap + width > room) {
            tilesHeight += lineHeight + kSubBoxGap;
            lineWidth = 0;
            lineHeight = 0;
        }
        lineWidth += (lineWidth > 0 ? kSubBoxGap : 0.0f) + width;
        lineHeight = std::max(lineHeight, height);

        const std::string id = group.key + ":" + std::to_string(s);
        auto part = CreateContainer("appsSection:" + id, 0, 0, 0, 0);
        part->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        part->size.width = CSSLayout::Dimension::Px(width);
        part->layoutItem.SetFlexShrink(0.0f);
        if (titled) {
            part->SetBackgroundColor(fill);
            part->SetBorders(1, roles.line, kSubBoxRadius);
            part->SetPadding(0, kSubBoxPad, kSubBoxPad, kSubBoxPad);
            const std::string title = AppSubcategoryDisplayName(section.title);
            auto sub = CreateLabel("appsSub:" + id, title);
            sub->SetFontSize(kSubBoxTitleSize);
            sub->SetFontWeight(FontWeight::Bold);
            sub->SetTextColor(roles.inkMuted);
            sub->SetAlignment(TextAlignment::Center, VerticalAlignment::Middle);
            sub->size.height = CSSLayout::Dimension::Px(kSubBoxTitle);
            sub->layoutItem.SetFlexShrink(0.0f);
            sub->SetTooltip(title);
            part->AddChild(sub);
        }
        auto tiles = CreateContainer("appsGrid:" + id, 0, 0, 0, 0);
        tiles->layout.SetFlexRow().SetFlexWrap(CSSLayout::FlexWrap::Wrap).SetFlexGap(kGap, grid.gap)
                     .SetFlexAlignItems(CSSLayout::AlignItems::Start);
        tiles->layoutItem.SetFlexShrink(0.0f);
        tiles->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Start);
        tiles->size.width = CSSLayout::Dimension::Px(tilesWidth);
        for (size_t index : section.apps) tiles->AddChild(MakeTile(index, grid.tile));
        part->AddChild(tiles);
        into->AddChild(part);
    }
    return tilesHeight + lineHeight;
}

std::shared_ptr<UltraCanvasContainer> UltraDesktopAppStarter::MakeTile(size_t index, float width) {
    const ThemeRoles& roles = Roles();
    const UCDesktopEntry& entry = (*apps_)[index];
    const std::string no = std::to_string(tileNo_++);
    // A tile is a button the size of the whole tile with no fill of its
    // own, which draws the icon and the name and takes the pointer, the
    // keyboard and the tooltip - and, where the person chose it
    // (Hooks::iconPlate), under the button the plate the icon stands on: a
    // light rounded square, white in the light look. The icon is in the same
    // place either way.
    auto tile = CreateContainer("appTile:" + no, 0, 0, width, kTileHeight);
    tile->layoutItem.SetFlexShrink(0.0f);
    if (hooks_.iconPlate) {
        auto plate = CreateContainer("appPlate:" + no, 0, 0, kPlate, kPlate);
        plate->SetBackgroundColor(roles.raised);
        plate->SetBorders(1, roles.line, kPlateRadius);
        plate->SetElementAbsolutePosition(Point2Df((width - kPlate) / 2, kPlateTop));
        tile->AddChild(plate);
    }

    auto button = std::make_shared<UltraCanvasButton>("app:" + no, 0, 0, width, kTileHeight,
                                                      TileCaption(entry.name));
    if (!entry.iconFile.empty()) {
        button->SetIcon(entry.iconFile);
        button->SetIconSize(kTileIcon, kTileIcon);
        button->SetIconPosition(ButtonIconPosition::Top);
    }
    ButtonStyle style = button->GetStyle();
    style.normalColor = Colors::Transparent;
    // Over the plate where there is one, so a fill that lets it show through.
    style.hoverColor = Color(roles.accent.r, roles.accent.g, roles.accent.b, 36);
    style.pressedColor = Color(roles.accent.r, roles.accent.g, roles.accent.b, 64);
    style.normalTextColor = roles.ink;
    style.hoverTextColor = roles.ink;
    style.pressedTextColor = roles.ink;
    style.borderWidth = 0;
    style.cornerRadius = kPlateRadius;
    style.fontSize = 11;
    // The regular weight: bold is the headings' (a category, a
    // sub-category), and a windowful of bold names read as all headings.
    style.fontWeight = FontWeight::Normal;
    // From the plate's foot to the name.
    style.iconSpacing = static_cast<int>((kPlate - kTileIcon) / 2 + 4);
    // The whole name, on the two lines the tile holds - a long word
    // (UltraNotifications) broken rather than cut short.
    style.wrap = TextWrap::WrapWordChar;
    button->SetStyle(style);
    button->SetGrowToFitText(false);
    // The icon in the middle of the plate.
    button->SetPadding(kPlateTop + (kPlate - kTileIcon) / 2, 2, 2, 2);
    button->SetElementAbsolutePosition(Point2Df(0, 0));
    // The whole name - a long one ends in "…" on the tile - and what the
    // application is for.
    const std::string about = entry.comment.empty() ? entry.genericName : entry.comment;
    button->SetTooltip(about.empty() ? entry.name : entry.name + "\n" + about);
    const UCDesktopEntry launched = entry;
    button->onClick = [this, launched]() {
        if (suppressClick_) {   // the end of a drag, not a click
            suppressClick_ = false;
            return;
        }
        Launch(launched);
    };
    button->onContextMenu = [this, launched](int x, int y) { ShowAppMenu(launched, x, y); };
    tile->AddChild(button);
    tileApps_.push_back({button.get(), index});
    return tile;
}

void UltraDesktopAppStarter::FitWindow(float cardsHeight) {
    if (!window_) return;
    fitted_ = true;
    int width = 0, height = 0;
    window_->GetWindowSize(width, height);
    int sx = 0, sy = 0, sw = 0, sh = 0;
    window_->GetScreenBounds(sx, sy, sw, sh);
    if (width <= 0 || sh <= 0) return;
    const int needed = static_cast<int>(cardsHeight + kHeadHeight + kPageGap + 2 * kPagePadding + 2);
    const int room = sh - 2 * std::max(0, hooks_.screenMargin);
    const int fitted = std::max(kMinWindowHeight, std::min(needed, room));
    if (fitted == height) return;
    window_->SetWindowSize(width, fitted);
    window_->CenterOnScreen();
}

// ===== TREE AND LIST =====

void UltraDesktopAppStarter::BuildTreeAndList(const std::vector<AppGroup>& groups) {
    auto pane = CreateContainer("appsPane", 0, 0, 0, 0);
    pane->layout.SetFlexRow().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    pane->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    pane->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);

    tree_ = std::make_shared<UltraCanvasTreeView>("appsTree");
    tree_->SetRowHeight(28);
    tree_->SetSelectionMode(TreeSelectionMode::Single);
    tree_->SetLineStyle(TreeLineStyle::NoLine);
    tree_->SetShowFirstChildOnExpand(false);
    tree_->size.width = CSSLayout::Dimension::Px(kTreeWidth);
    tree_->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    tree_->SetRootVisible(false);
    tree_->onNodeSelected = [this](TreeNode* node) {
        if (node) ShowListOf(node->data.nodeId);
    };
    // Which rows the user has open, so a rebuild can open them again.
    tree_->onNodeExpanded  = [this](TreeNode* node) {
        if (node) expandedNodes_.insert(node->data.nodeId);
    };
    tree_->onNodeCollapsed = [this](TreeNode* node) {
        if (node) expandedNodes_.erase(node->data.nodeId);
    };
    pane->AddChild(tree_);

    list_ = std::make_shared<UltraCanvasListView>("appsList", 0, 0, 400, 300);
    listModel_ = std::make_shared<UltraCanvasSimpleListModel>();
    list_->SetModel(listModel_);
    auto delegate = std::make_shared<UltraCanvasDefaultListDelegate>();
    delegate->SetFontSize(13.0f);
    delegate->SetIconSize(kListIcon);
    delegate->SetIconSpacing(10);
    delegate->SetTextPadding(8);
    delegate->SetRowHeight(36);
    // The list takes the theme as it is made, but this delegate comes after:
    // its text in the theme's ink (white on the accent when selected).
    delegate->SetTextColor(Roles().ink);
    delegate->SetSelectedTextColor(Roles().onAccent);
    list_->SetDelegate(delegate);
    list_->SetRowHeight(36);
    list_->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    list_->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    // One click starts, as on the tiles - on the release, which the drag
    // filter sees (OnPointerEvent): the list reports a click on the press,
    // and a press may be the start of a drag. Return starts the selected row.
    list_->onItemActivated = [this](int row) {
        if (row >= 0 && static_cast<size_t>(row) < listed_.size()) Launch((*apps_)[listed_[row]]);
    };
    list_->onContextMenu = [this](int row, const UCEvent& event) {
        if (row < 0 || static_cast<size_t>(row) >= listed_.size()) return;
        ShowAppMenu((*apps_)[listed_[row]], event.pointerWindow.x, event.pointerWindow.y);
    };
    pane->AddChild(list_);
    body_->AddChild(pane);

    FillTree(groups);
}

void UltraDesktopAppStarter::FillTree(const std::vector<AppGroup>& groups) {
    if (!tree_) return;
    // Every row is replaced; the scope keeps the view the user had, and the
    // rows they had opened are opened again below (a new row is closed).
    TreeRebuildScope keepTheView(*tree_);
    tree_->SetRootNode(TreeNodeData("apps", Tr("Applications")));
    for (const AppGroup& group : groups) {
        const std::string id = "cat:" + group.key;
        TreeNodeData data(id, AppGroupDisplayName(group) + "  (" + std::to_string(group.count) + ")");
        data.leftIcon = TreeNodeIcon(IconsDir() + group.icon, 18, 18);
        data.showFirstChildOnExpand = false;
        tree_->AddNode("apps", data);
        if (IsCategoryGroup(group.category)) nodeGroup_[id] = group.key;
        std::vector<size_t>& all = nodeApps_[id];
        for (size_t s = 0; s < group.sections.size(); ++s) {
            const AppSection& section = group.sections[s];
            all.insert(all.end(), section.apps.begin(), section.apps.end());
            if (section.title.empty()) continue;
            const std::string subId = id + ":" + std::to_string(s);
            tree_->AddNode(id, TreeNodeData(subId, AppSubcategoryDisplayName(section.title) + "  (" + std::to_string(section.apps.size()) + ")"));
            nodeApps_[subId] = section.apps;
            if (IsCategoryGroup(group.category)) nodeGroup_[subId] = group.key;
        }
        // A split category lists its applications by name.
        if (group.sections.size() > 1) {
            std::sort(all.begin(), all.end());
        }
    }

    // The rows the user had open. A row the filter left out comes back open
    // when it returns, which is what someone narrowing a search expects.
    for (const std::string& nodeId : expandedNodes_) {
        if (TreeNode* node = tree_->FindNode(nodeId); node && !node->children.empty()) {
            node->Expand();
        }
    }

    // Where the window opens: the node chosen before (the filter filled the
    // tree again), else the first group - Recent when there is a history.
    std::string start = nodeApps_.count(selectedNode_) ? selectedNode_ : "cat:" + groups.front().key;
    if (TreeNode* node = tree_->FindNode(start)) {
        tree_->SelectNode(node);
        if (!node->children.empty()) tree_->ExpandNode(node);
    }
    ShowListOf(start);
}

void UltraDesktopAppStarter::ShowListOf(const std::string& nodeId) {
    if (!listModel_ || !apps_) return;
    const auto found = nodeApps_.find(nodeId);
    if (found == nodeApps_.end()) return;
    selectedNode_ = nodeId;
    listed_ = found->second;
    std::vector<ListItem> items;
    items.reserve(listed_.size());
    for (size_t index : listed_) {
        const UCDesktopEntry& entry = (*apps_)[index];
        const std::string about = entry.comment.empty() ? entry.genericName : entry.comment;
        items.emplace_back(entry.name, entry.iconFile, about);
    }
    listModel_->SetItems(items);
    if (list_) {
        list_->InvalidateLayout();
        list_->RequestRedraw();
    }
}

// ===== STARTING =====

void UltraDesktopAppStarter::ShowAppMenu(const UCDesktopEntry& entry, int windowX, int windowY) {
    if (!window_) return;
    menu_ = std::make_shared<UltraCanvasMenu>("appsTileMenu", 0, 0, 220, 0);
    menu_->SetMenuType(MenuType::PopupMenu);
    menu_->AddItem(MenuItemData::Header(entry.name));
    menu_->AddItem(MenuItemData::Action(Tr("Open"), [this, entry]() { Launch(entry); }));
    if (UltraCanvasDesktopShell::CanLaunchAsAdministrator() && entry.appUserModelId.empty()) {
        menu_->AddItem(MenuItemData::Action(Tr("Run as administrator"), [this, entry]() {
            DesktopLaunchOptions options = hooks_.startOptions ? hooks_.startOptions(KeyOf(entry)) : DesktopLaunchOptions();
            options.asAdministrator = true;
            std::string error;
            const bool started = hooks_.launch ? hooks_.launch(entry, options, &error)
                                               : UltraCanvasDesktopShell::LaunchApplication(entry, {}, options, &error);
            if (!started) {
                if (status_) status_->SetText(TrF("Could not start {0}: {1}", entry.name, error));
                return;
            }
            if (hooks_.started) hooks_.started(entry);
            if (window_) window_->Close();
        }));
    }
    if (hooks_.isPinned && hooks_.setPinned) {
        const bool pinned = hooks_.isPinned(entry);
        menu_->AddItem(MenuItemData::Action(pinned ? Tr("Unpin from taskbar") : Tr("Pin to taskbar"),
                                            [this, entry, pinned]() {
                                                hooks_.setPinned(entry, !pinned);
                                                // The group boxes' Pinned group follows.
                                                if (display_ == "groups") RebuildSoon();
                                            }));
    }
    if (hooks_.setMoved && hooks_.keyOf) {
        // The same as dragging it onto a category.
        std::string current;
        for (const AppGroup& group : groups_) {
            if (!IsCategoryGroup(group.category)) continue;
            for (const AppSection& section : group.sections) {
                for (size_t index : section.apps) {
                    if ((*apps_)[index].exec == entry.exec && (*apps_)[index].name == entry.name) current = group.key;
                }
            }
        }
        std::vector<MenuItemData> targets;
        for (const AppGroup& group : groups_) {
            if (!IsCategoryGroup(group.category) || group.key == current) continue;
            const std::string key = group.key;
            targets.push_back(MenuItemData::Action(AppGroupDisplayName(group), IconsDir() + group.icon,
                                                   [this, entry, key]() { MoveApp(entry, key); }));
        }
        // Categories with nothing in them yet are targets too.
        for (const AppCategoryInfo& info : AppCategories()) {
            if (!IsCategoryGroup(info.category) || current == info.key) continue;
            bool listed = false;
            for (const AppGroup& group : groups_) listed = listed || group.key == info.key;
            if (listed) continue;
            const std::string key = info.key;
            targets.push_back(MenuItemData::Action(AppCategoryDisplayName(info.category), IconsDir() + info.icon,
                                                   [this, entry, key]() { MoveApp(entry, key); }));
        }
        menu_->AddItem(MenuItemData::Submenu(Tr("Move to"), targets));
        const std::string natural = NaturalGroupOf(entry);
        const auto moved = hooks_.moved ? hooks_.moved() : std::map<std::string, std::string>();
        if (moved.count(hooks_.keyOf(entry)) && natural != current) {
            std::string title = natural;
            for (const AppCategoryInfo& info : AppCategories()) {
                if (info.key == natural) title = AppCategoryDisplayName(info.category);
            }
            if (natural.rfind(kFolderGroupPrefix, 0) == 0) title = natural.substr(std::string(kFolderGroupPrefix).size());
            menu_->AddItem(MenuItemData::Action(TrF("Back to {0}", title), [this, entry]() { MoveApp(entry, ""); }));
        }
    }
    if (hooks_.hide || hooks_.removeAdded) {
        menu_->AddItem(MenuItemData::Separator());
        menu_->AddItem(MenuItemData::Action(Tr("Remove from Apps window"), [this, entry]() { RemoveApp(entry); }));
    }
    menu_->AddItem(MenuItemData::Separator());
    menu_->AddItem(MenuItemData::Action(Tr("Properties..."), [this, entry]() { ShowProperties(entry); }));
    PopupElementSettings settings;
    menu_->OpenMenu(Point2Di(windowX, windowY), *window_, settings);
}

// ===== DRAGGING TO ANOTHER CATEGORY =====

long UltraDesktopAppStarter::AppAt(const Point2Df& point, int* listRow) const {
    if (listRow) *listRow = -1;
    if (tilesArea_ && tilesArea_->ContainsInWindow(point)) {
        for (const auto& [tile, index] : tileApps_) {
            if (tile->ContainsInWindow(point)) return static_cast<long>(index);
        }
    }
    if (list_ && list_->ContainsInWindow(point) && apps_) {
        const Point2Df local = list_->MapToLocal(point);
        for (size_t row = 0; row < listed_.size(); ++row) {
            const Rect2Di cell = list_->GetCellRect(static_cast<int>(row), 0);
            if (cell.height <= 0) continue;
            if (local.y >= cell.y && local.y < cell.y + cell.height) {
                if (listRow) *listRow = static_cast<int>(row);
                return static_cast<long>(listed_[row]);
            }
        }
    }
    return -1;
}

std::string UltraDesktopAppStarter::GroupAt(const Point2Df& point) const {
    if (tilesArea_ && tilesArea_->ContainsInWindow(point)) {
        for (const auto& [zone, key] : dropZones_) {
            if (zone->ContainsInWindow(point)) return key;
        }
    }
    if (tree_ && tree_->ContainsInWindow(point)) {
        const Point2Df local = tree_->MapToLocal(point);
        if (TreeNode* node = tree_->GetNodeAtY(static_cast<int>(local.y))) {
            const auto found = nodeGroup_.find(node->data.nodeId);
            if (found != nodeGroup_.end()) return found->second;
        }
    }
    return "";
}

std::string UltraDesktopAppStarter::NaturalGroupOf(const UCDesktopEntry& entry) const {
    const std::string folder = AppFolderOf(entry);
    if (!folder.empty() && apps_) {
        size_t inFolder = 0;
        for (const UCDesktopEntry& other : *apps_) inFolder += AppFolderOf(other) == folder ? 1 : 0;
        if (inFolder >= AppGroupingOptions().folderGroupAt) return kFolderGroupPrefix + folder;
    }
    return AppCategoryInfoOf(PlaceApplication(entry).category).key;
}

void UltraDesktopAppStarter::MoveApp(const UCDesktopEntry& entry, const std::string& groupKey) {
    if (!hooks_.setMoved || !hooks_.keyOf) return;
    // Moved back where it belongs: no move to remember.
    const std::string to = groupKey == NaturalGroupOf(entry) ? std::string() : groupKey;
    hooks_.setMoved(hooks_.keyOf(entry), to);
    RebuildSoon();
}

void UltraDesktopAppStarter::RebuildSoon() {
    // Not inside the event that asked for it: the tiles it would replace
    // are the ones handling it.
    std::weak_ptr<int> alive = alive_;
    if (auto* app = UltraCanvasApplicationBase::GetCurrent()) {
        app->PostToUIThread([this, alive]() {
            if (alive.lock() && open_) Rebuild();
        });
    }
}

void UltraDesktopAppStarter::ShowDragLabel(const Point2Di& at, const std::string& text) {
    if (!window_) return;
    if (!dragLabel_) {
        dragLabel_ = CreateLabel("appsDragLabel", text);
        // The accent, with the text that reads on it: a chip that stands
        // out from the tiles in either look.
        dragLabel_->SetBackgroundColor(Roles().accent);
        dragLabel_->SetTextColor(Roles().onAccent);
        dragLabel_->SetPadding(4, 8);
        dragLabel_->SetFontSize(12);
        window_->AddChild(dragLabel_);
    }
    dragLabel_->SetText(text);
    dragLabel_->SetElementSize(Size2Df(260, 24));
    dragLabel_->SetElementAbsolutePosition(Point2Df(static_cast<float>(at.x + 14), static_cast<float>(at.y + 10)));
    window_->RequestRedraw();
}

void UltraDesktopAppStarter::HideDragLabel() {
    if (dragLabel_ && window_) {
        window_->RemoveChild(dragLabel_);
        window_->RequestRedraw();
    }
    dragLabel_.reset();
}

bool UltraDesktopAppStarter::OnPointerEvent(const UCEvent& event) {
    const Point2Df point(static_cast<float>(event.pointerWindow.x), static_cast<float>(event.pointerWindow.y));
    switch (event.type) {
        case UCEventType::MouseDown: {
            suppressClick_ = false;
            drag_ = Drag();
            if (event.button != UCMouseButton::Left || !apps_) return false;
            int row = -1;
            const long app = AppAt(point, &row);
            if (app < 0) return false;
            drag_.pressed = true;
            drag_.app = app;
            drag_.listRow = row;
            drag_.start = event.pointerWindow;
            return false;
        }
        case UCEventType::MouseMove: {
            if (!drag_.pressed) return false;
            const int dx = event.pointerWindow.x - drag_.start.x;
            const int dy = event.pointerWindow.y - drag_.start.y;
            if (!drag_.dragging && dx * dx + dy * dy < kDragDistance * kDragDistance) return false;
            drag_.dragging = true;
            drag_.target = GroupAt(point);
            std::string target = Tr("drop it on a category");
            for (const AppGroup& group : groups_) {
                if (group.key == drag_.target) target = AppGroupDisplayName(group);
            }
            ShowDragLabel(event.pointerWindow, (*apps_)[drag_.app].name + "  \u2192  " + target);
            return false;
        }
        case UCEventType::MouseUp: {
            if (!drag_.pressed) return false;
            const Drag ended = drag_;
            drag_ = Drag();
            if (ended.dragging) {
                HideDragLabel();
                suppressClick_ = true;
                const std::string target = GroupAt(point);
                if (!target.empty()) MoveApp((*apps_)[ended.app], target);
                return false;
            }
            // A click on a list row starts the application, on the release.
            if (ended.listRow >= 0) {
                int row = -1;
                const long app = AppAt(point, &row);
                if (app == ended.app && row == ended.listRow) Launch((*apps_)[app]);
            }
            return false;
        }
        default:
            return false;
    }
}

std::string UltraDesktopAppStarter::KeyOf(const UCDesktopEntry& entry) const {
    return hooks_.keyOf ? hooks_.keyOf(entry) : entry.exec + "|" + entry.name;
}

void UltraDesktopAppStarter::ComposeApps() {
    if (!sourceApps_) return;
    std::set<std::string> hidden;
    if (hooks_.hidden) {
        for (const std::string& key : hooks_.hidden()) hidden.insert(key);
    }
    auto list = std::make_shared<std::vector<UCDesktopEntry>>();
    list->reserve(sourceApps_->size());
    std::set<std::string> keys;
    for (const UCDesktopEntry& entry : *sourceApps_) {
        const std::string key = KeyOf(entry);
        if (hidden.count(key)) continue;
        keys.insert(key);
        list->push_back(entry);
    }
    // The dropped ones: made into entries once (an icon may be read from the
    // file), each listed unless it is installed already or was hidden.
    addedPathOf_.clear();
    bool addedAny = false;
    if (hooks_.added) {
        for (const std::string& path : hooks_.added()) {
            auto made = addedEntries_.find(path);
            if (made == addedEntries_.end()) {
                UCDesktopEntry entry;
                if (!UltraCanvasDesktopShell::ApplicationEntryFromFile(path, entry, kTileIcon)) continue;
                made = addedEntries_.emplace(path, std::move(entry)).first;
            }
            const std::string key = KeyOf(made->second);
            if (hidden.count(key) || !keys.insert(key).second) continue;
            addedPathOf_[key] = path;
            list->push_back(made->second);
            addedAny = true;
        }
    }
    if (addedAny) {
        // Among the installed ones, by name, as they are read.
        std::stable_sort(list->begin(), list->end(), [](const UCDesktopEntry& a, const UCDesktopEntry& b) {
            return UltraLocalisation::CompareText(a.name, b.name) < 0;
        });
    }
    apps_ = list;
}

int UltraDesktopAppStarter::AddFiles(const std::vector<std::string>& paths, const std::string& groupKey) {
    int added = 0;
    std::vector<std::string> refused;
    for (const std::string& path : paths) {
        UCDesktopEntry entry;
        if (!UltraCanvasDesktopShell::ApplicationEntryFromFile(path, entry, kTileIcon)) {
            refused.push_back(PathToUtf8(PathFromUtf8(path).filename()));
            continue;
        }
        addedEntries_[path] = entry;
        if (hooks_.add) hooks_.add(path);
        // Dropped on a category: there, as a drag between categories puts it.
        if (!groupKey.empty() && hooks_.setMoved) hooks_.setMoved(KeyOf(entry), groupKey);
        ++added;
    }
    if (added > 0) {
        ComposeApps();
        RebuildSoon();
    }
    if (status_ && (added > 0 || !refused.empty())) {
        // Both halves of a mixed drop: what was added, and what was not.
        std::string text;
        if (added > 0) text = TrN("1 application added", "{n} applications added", static_cast<long long>(added));
        if (!refused.empty()) {
            std::string names;
            for (const std::string& name : refused) names += (names.empty() ? "" : ", ") + name;
            text += (text.empty() ? "" : " · ") + TrF("Not an application: {0}", names);
        }
        // Kept through the rebuild only when one comes (something added).
        notice_ = added > 0 ? text : std::string();
        status_->SetText(text);
    }
    return added;
}

void UltraDesktopAppStarter::RemoveApp(const UCDesktopEntry& entry) {
    const std::string key = KeyOf(entry);
    const auto added = addedPathOf_.find(key);
    if (added != addedPathOf_.end() && hooks_.removeAdded) {
        hooks_.removeAdded(added->second);
        addedEntries_.erase(added->second);
    } else if (hooks_.hide) {
        hooks_.hide(key);
    } else {
        return;
    }
    ComposeApps();
    RebuildSoon();
    notice_ = TrF("{0} removed from the Apps window", entry.name);
    if (status_) status_->SetText(notice_);
}

void UltraDesktopAppStarter::ShowProperties(const UCDesktopEntry& entry) {
    if (!window_) return;
    if (properties_ && properties_->IsCreated()) properties_->Close();
    AppPropertiesRequest request;
    request.entry = entry;
    const std::string key = KeyOf(entry);
    if (hooks_.startOptions) request.options = hooks_.startOptions(key);
    request.added = addedPathOf_.count(key) > 0;
    if (hooks_.setStartOptions) {
        auto set = hooks_.setStartOptions;
        request.onSave = [set, key](const DesktopLaunchOptions& options) { set(key, options); };
    }
    properties_ = ShowAppProperties(window_.get(), request);
}

bool UltraDesktopAppStarter::OnDropEvent(const UCEvent& event) {
    if (event.type == UCEventType::DragEnter || event.type == UCEventType::DragOver) return true;
    if (event.type != UCEventType::Drop || event.droppedFiles.empty()) return false;
    const Point2Df point(static_cast<float>(event.pointerWindow.x), static_cast<float>(event.pointerWindow.y));
    AddFiles(event.droppedFiles, GroupAt(point));
    return true;
}

bool UltraDesktopAppStarter::OnKeyEvent(const UCEvent& event) {
    if (event.virtualKey != UCKeys::Delete || !window_ || !apps_) return false;
    UltraCanvasUIElement* focused = window_->GetFocusedElement();
    if (!focused) return false;
    for (const auto& [tile, index] : tileApps_) {
        if (focused == tile || focused->GetParentContainer() == tile) {
            RemoveApp((*apps_)[index]);
            return true;
        }
    }
    return false;
}

void UltraDesktopAppStarter::Launch(const UCDesktopEntry& entry) {
    std::string error;
    const DesktopLaunchOptions options = hooks_.startOptions ? hooks_.startOptions(KeyOf(entry)) : DesktopLaunchOptions();
    const bool started = hooks_.launch ? hooks_.launch(entry, options, &error)
                                       : UltraCanvasDesktopShell::LaunchApplication(entry, {}, options, &error);
    if (!started) {
        debugOutput << "UltraDesktop: could not start " << entry.name << ": " << error << std::endl;
        if (status_) status_->SetText(TrF("Could not start {0}: {1}", entry.name, error));
        return;
    }
    if (hooks_.started) hooks_.started(entry);
    if (window_) window_->Close();
}

} // namespace UltraDesktop
