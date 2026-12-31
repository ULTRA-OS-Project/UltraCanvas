// Apps/FontFinder/ui/FontFinderWindow.cpp
// See FontFinderWindow.h.
// Version: 0.2.1 - the room beside the scrollbar is ScrollbarStyle::Gutter()
// Version: 0.2.0 - Display > Theme under the filters: System, Light or Dark for FontFinder alone
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "FontFinderWindow.h"

#include "FontFinderBuiltin.h"
#include "core/FontPairing.h"

#include "UltraCanvasAppLookChoice.h"
#include "UltraCanvasBadge.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasCard.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasImageElement.h"
#include "UltraCanvasInstalledFonts.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasSidebarNavigation.h"
#include "UltraCanvasSlider.h"
#include "UltraCanvasSwitch.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasDiskCache.h"
#include "UltraCanvasUserFonts.h"
#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

#ifndef FONTFINDER_VERSION
#error "FONTFINDER_VERSION must come from Docs/FontFinder/CHANGELOG.md via CMake"
#endif

using namespace UltraCanvas;
namespace fs = std::filesystem;

namespace FontFinder {

namespace {

constexpr size_t kPageSize = 60;          // cards built at a time
constexpr float kCardWidth = 280.0f;        // a card's least width; the row's room is shared out
constexpr float kCardPadding = 32.0f;       // the card's own padding, either side together
constexpr float kMainPadding = 36.0f;       // the main column's, left and right
constexpr float kGridPadding = 18.0f;       // the grid's: 2 left, 16 right for the scrollbar
constexpr float kDetailWidth = 380.0f;
constexpr float kControlHeight = 30.0f;
constexpr float kGap = 14.0f;
constexpr size_t kMaxCompare = 4;           // families side by side at most
constexpr float kCompareMinWidth = 240.0f;  // a comparison column's least width
// The mirror draws a preview strip's text at this share of the strip's height
// (Server/FontMirror/fontmirror/previews.py, render_preview: int(height * 0.62)).
constexpr float kPreviewEmShare = 0.62f;

const ThemeRoles& Roles() { return UltraCanvasTheme::Current().roles; }
float FontSizeOf(ThemeTextRole role) { return static_cast<float>(UltraCanvasTheme::Current().FontSize(role)); }

std::string Icon(const std::string& name) {
    return NormalizePath(GetResourcesDir() + "media/icons/" + name);
}

std::shared_ptr<UltraCanvasContainer> Row(const std::string& id, float height, float gap = 10.0f) {
    auto row = CreateContainer(id, 0, 0, 0, height);
    row->layout.SetFlexRow().SetFlexGap(gap).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    row->layoutItem.SetFlexShrink(0);
    return row;
}

std::shared_ptr<UltraCanvasContainer> Column(const std::string& id, float gap = 8.0f) {
    auto column = CreateContainer(id, 0, 0, 0, 0);
    column->layout.SetFlexColumn().SetFlexGap(gap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    column->size.height = CSSLayout::Dimension::Auto();
    column->layoutItem.SetFlexShrink(0);
    return column;
}

// A line of interface text in one of the theme's inks, following it.
std::shared_ptr<UltraCanvasLabel> Line(const std::string& id, const std::string& text, float size,
                                       LabelVariant variant = LabelVariant::Body,
                                       FontWeight weight = FontWeight::Normal) {
    auto label = CreateLabel(id, 0, 0, 0, size * 1.6f, text);
    label->SetFontSize(size);
    label->SetFontWeight(weight);
    label->SetThemeVariant(variant);
    label->SetFollowTheme(true);
    label->layoutItem.SetFlexShrink(0);
    return label;
}

std::shared_ptr<UltraCanvasLabel> Wrapped(const std::string& id, const std::string& text, float size,
                                          LabelVariant variant = LabelVariant::Body) {
    auto label = Line(id, text, size, variant);
    label->SetWrap(TextWrap::WrapWord);
    label->size.height = CSSLayout::Dimension::Auto();
    return label;
}

// Text drawn in the family itself; the family's own name says which font.
std::shared_ptr<UltraCanvasLabel> FontLine(const std::string& id, const std::string& text, const std::string& family,
                                           float size, FontWeight weight = FontWeight::Normal, bool italic = false) {
    auto label = CreateLabel(id, 0, 0, 0, std::max(size * 1.5f, 20.0f), text);
    LabelStyle style = label->GetStyle();
    style.fontStyle.fontFamily = family;
    style.fontStyle.fontSize = size;
    style.fontStyle.fontWeight = weight;
    style.fontStyle.fontSlant = italic ? FontSlant::Italic : FontSlant::Normal;
    style.textColor = Roles().ink;
    label->SetStyle(style);
    label->layoutItem.SetFlexShrink(0);
    return label;
}

// Whether the mirror's preview strip has no ink at all: a font made to draw
// nothing (Adobe Blank) gives a transparent strip.
bool PreviewIsBlank(const std::string& path) {
    auto image = UCImage::Load(path, false);
    auto pixmap = image ? image->GetPixmap() : nullptr;
    if (!pixmap || !pixmap->IsValid()) return false;
    for (int y = 0; y < pixmap->GetHeight(); ++y)
        for (int x = 0; x < pixmap->GetWidth(); ++x)
            if ((pixmap->GetPixel(x, y) >> 24) != 0) return false;
    return true;
}

// The cards' grid: once laid out it says how wide its content really came
// out - less the scrollbar when there is one, the whole width when there is
// none - and the cards are fitted to that and laid out again.
class CardGrid : public UltraCanvasContainer {
public:
    using UltraCanvasContainer::UltraCanvasContainer;
    // The content width; true when the cards were resized for it.
    std::function<bool(float)> onArranged;

    void Arrange(const Rect2Df& finalRect, const CSSLayout::LayoutContext& ctx) override {
        UltraCanvasContainer::Arrange(finalRect, ctx);
        // Twice at most: refitted cards can bring the scrollbar once, and
        // narrower cards are only ever taller, so it then stays.
        for (int pass = 0; pass < 2 && onArranged &&
                           onArranged(static_cast<float>(GetContentArea().width)); ++pass)
            UltraCanvasContainer::Arrange(finalRect, ctx);
    }
};

// Scrolls up and down, the bar only when the content is taller. Not
// SetShowHorizontalScrollbar(false): that turns automatic bars off, and the
// vertical one then showed (and took its track) even for a single card.
void VerticalOnly(UltraCanvasContainer& container) {
    ContainerStyle style = container.GetContainerStyle();
    style.autoShowScrollbars = true;
    style.autoShowHorizontalScrollbar = false;
    style.forceShowHorizontalScrollbar = false;
    container.SetContainerStyle(style);
}

std::shared_ptr<UltraCanvasButton> Pill(const std::string& id, const std::string& text, bool primary,
                                        float minWidth = 88.0f) {
    auto button = CreateButton(id, 0, 0, minWidth, kControlHeight, text);
    button->size.width = CSSLayout::Dimension::Auto();
    CSSLayout::BoxConstraints limits = button->boxConstraints.value_or(CSSLayout::BoxConstraints{});
    limits.minWidth = CSSLayout::Dimension::Px(minWidth);
    button->boxConstraints = limits;
    button->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    ButtonStyle style = button->GetStyle();
    style.cornerRadius = kControlHeight / 2.0f;
    button->SetStyle(style);
    button->SetThemeVariant(primary ? ButtonVariant::Primary : ButtonVariant::Standard);
    button->SetFollowTheme(true);
    return button;
}

// The weights a sample is drawn in: those of the four the text engine is
// asked for by name (Light, Regular, Bold, Extra Bold) that the family has.
// What the comparison shows when no text is typed: a sentence with every
// letter, in the reader's language.
std::string ComparisonText() {
    return Tr("The quick brown fox jumps over the lazy dog.");
}

std::vector<std::pair<FontWeight, std::string>> SampleWeights(const FontFamilyEntry& family) {
    std::vector<std::pair<FontWeight, std::string>> out;
    const std::vector<int> weights = family.Weights();
    auto has = [&weights](int low, int high) {
        return std::any_of(weights.begin(), weights.end(), [low, high](int w) { return w >= low && w <= high; });
    };
    if (has(250, 349)) out.emplace_back(FontWeight::Light, WeightLabel(300));
    if (has(350, 449) || out.empty()) out.emplace_back(FontWeight::Normal, WeightLabel(400));
    if (has(650, 749)) out.emplace_back(FontWeight::Bold, WeightLabel(700));
    if (has(750, 949)) out.emplace_back(FontWeight::ExtraBold, WeightLabel(800));
    return out;
}

std::string JoinStrings(const std::vector<std::string>& parts, const std::string& separator) {
    std::string out;
    for (const std::string& part : parts) out += (out.empty() ? "" : separator) + part;
    return out;
}

std::string ReadText(const std::string& path) {
    std::ifstream in(PathFromUtf8(path), std::ios::binary);
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
}

std::string WindowTitle() {
    return std::string("FontFinder ") + FONTFINDER_VERSION;
}

} // namespace

FontFinderWindow::FontFinderWindow(UltraCanvasApplication& app, StartOptions options)
    : app_(app), start_(std::move(options)), dataFolder_(InstallManifest::DefaultFolder()), manifest_(dataFolder_) {}

FontFinderWindow::~FontFinderWindow() {
    if (themeHandler_) UltraCanvasTheme::RemoveChangeHandler(themeHandler_);
    alive_.reset();
}

void FontFinderWindow::OnUiThread(std::function<void()> task) {
    std::weak_ptr<int> alive = alive_;
    if (auto* app = UltraCanvasApplicationBase::GetCurrent()) {
        app->PostToUIThread([alive, task = std::move(task)]() {
            if (alive.lock()) task();
        });
    }
}

// ===========================================================================
// Creating the window
// ===========================================================================
bool FontFinderWindow::Create() {
    settings_ = FontFinderSettings::Load(dataFolder_);
    filter_.sort = settings_.sort;
    filter_.subset = settings_.subset;
    filter_.variableOnly = settings_.variableOnly;
    filter_.hideInstalled = settings_.hideInstalled;
    std::string error;
    if (!manifest_.Load(error)) std::cerr << "FontFinder: " << error << "\n";
    if (manifest_.Prune()) manifest_.Save(error);

    WindowConfig config;
    config.title = WindowTitle();
    config.width = 1240;
    config.height = 820;
    config.minWidth = 760;
    config.minHeight = 480;
    config.backgroundColor = Roles().ground;
    window_ = CreateWindow(config);
    if (!window_) return false;
    UltraCanvasWindow* window = window_.get();
    window->layout.SetFlexRow().SetFlexGap(0).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);

    // The left column: the categories, then the filters.
    sidebar_ = BuildSidebar();
    left_ = CreateContainer("ff.left", 0, 0, sidebar_->PreferredWidth(), 0);
    left_->layout.SetFlexColumn().SetFlexGap(0).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    left_->layoutItem.SetFlexShrink(0);
    sidebar_->size.height = CSSLayout::Dimension::Px(sidebar_->ContentHeight());
    sidebar_->layoutItem.SetFlexShrink(0);
    left_->AddChild(sidebar_);
    left_->AddChild(BuildFilters());
    window->AddChild(left_);

    auto main = CreateContainer("ff.main", 0, 0, 0, 0);
    main->layout.SetFlexColumn().SetFlexGap(12).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    main->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    main->SetPadding(18, 18, 0, 18);
    main->AddChild(BuildHeader());
    main->AddChild(BuildControls());
    main->AddChild(BuildNotice());
    main->AddChild(BuildCompareBar());

    auto body = CreateContainer("ff.body", 0, 0, 0, 0);
    body->layout.SetFlexRow().SetFlexGap(kGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    body->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));

    auto grid = std::make_shared<CardGrid>("ff.grid", 0, 0, 0, 0);
    // The cards fill the width the grid really has, scrollbar or none.
    grid->onArranged = [this](float content) { return content > 0.0f && FitCards(CardWidthFor(content)); };
    grid_ = grid;
    // Rows packed at the top: with align-content's default (stretch) a short
    // list shared the empty height out among its rows, opening gaps below them.
    grid_->layout.SetFlexRow().SetFlexWrap(CSSLayout::FlexWrap::Wrap).SetFlexGap(kGap)
        .SetFlexAlignItems(CSSLayout::AlignItems::Start).SetFlexAlignContent(CSSLayout::AlignContent::Start);
    grid_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    VerticalOnly(*grid_);
    grid_->SetPadding(2, 16, 18, 2);   // room for the scrollbar and the cards' borders
    body->AddChild(grid_);

    compareView_ = CreateScrollableContainer("ff.compare", 0, 0, 0, 0);
    compareView_->layout.SetFlexRow().SetFlexGap(kGap).SetFlexAlignItems(CSSLayout::AlignItems::Start);
    compareView_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    compareView_->SetPadding(2, 16, 18, 2);
    VerticalOnly(*compareView_);
    compareView_->SetVisible(false);
    body->AddChild(compareView_);

    detail_ = CreateScrollableContainer("ff.detail", 0, 0, kDetailWidth, 0);
    detail_->layout.SetFlexColumn().SetFlexGap(10).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    detail_->layoutItem.SetFlexShrink(0);
    VerticalOnly(*detail_);
    detail_->SetPadding(16, 18, 18, 16);
    detail_->SetVisible(false);
    body->AddChild(detail_);
    main->AddChild(body);
    window->AddChild(main);

    windowWidth_ = config.width;
    cardWidth_ = CardWidthFor(GridRoom());
    window->onWindowResize = [this](int width, int) {
        windowWidth_ = width;
        LayoutCards();
        if (comparing_) BuildCompare();
    };

    ApplyLook();
    themeHandler_ = UltraCanvasTheme::AddChangeHandler([this](const UltraCanvasTheme&) { ApplyLook(); });
    window->onWindowClosing = [this]() {
        SaveSettings();
        app_.RequestExit();
        return true;
    };

    ReadSystemFonts();
    SetupMirror();
    LoadCatalogue();
    return true;
}

void FontFinderWindow::Show() {
    if (window_) window_->Show();
}

void FontFinderWindow::Present() {
    if (!window_) return;
    if (window_->IsMinimized()) window_->Restore();
    window_->RaiseAndFocus();
}

std::shared_ptr<UltraCanvasSidebarNavigation> FontFinderWindow::BuildSidebar() {
    auto nav = CreateSidebarNavigation("ff.nav");
    nav->AddItem("all", Tr("All fonts"), Icon("fonts/opentype.svg"));
    const int categories = nav->AddSection(Tr("Categories"));
    nav->AddItem(categories, "serif", CategoryLabel("serif"), Icon("h1_bold.svg"));
    nav->AddItem(categories, "sans-serif", CategoryLabel("sans-serif"), Icon("textformat/bold.svg"));
    nav->AddItem(categories, "display", CategoryLabel("display"), Icon("view-icons-small.svg"));
    nav->AddItem(categories, "handwriting", CategoryLabel("handwriting"), Icon("edit.svg"));
    nav->AddItem(categories, "monospace", CategoryLabel("monospace"), Icon("code.svg"));
    const int library = nav->AddSection(Tr("Library"));
    nav->AddItem(library, "installed", Tr("Installed"), Icon("list-check.svg"));
    nav->Select("all", false);
    nav->onSelectionChanged = [this](const std::string& id) {
        filter_.view = id == "installed" ? FontView::Installed : FontView::All;
        filter_.category = (id == "all" || id == "installed") ? std::string() : id;
        ShowComparison(false);
        ApplyFilter();
    };
    return nav;
}

std::shared_ptr<UltraCanvasContainer> FontFinderWindow::BuildHeader() {
    auto row = Row("ff.header", 40, 14);
    auto titles = Row("ff.titles", 40, 12);
    titles->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    heading_ = Line("ff.heading", "FontFinder", FontSizeOf(ThemeTextRole::Title), LabelVariant::Heading,
                    FontWeight::Bold);
    heading_->size.width = CSSLayout::Dimension::Auto();
    titles->AddChild(heading_);
    count_ = Line("ff.count", "", FontSizeOf(ThemeTextRole::Body), LabelVariant::Muted);
    count_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    titles->AddChild(count_);
    row->AddChild(titles);

    search_ = CreateTextInput("ff.search", 0, 0, 300, kControlHeight);
    search_->SetPlaceholder(Tr("Search names and designers"));
    search_->SetLeadingIcon(Icon("search.svg"));
    search_->layoutItem.SetFlexShrink(0);
    search_->onTextChanged = [this](const std::string& text) {
        filter_.search = text;
        ShowComparison(false);
        ApplyFilter();
    };
    row->AddChild(search_);
    return row;
}

std::shared_ptr<UltraCanvasContainer> FontFinderWindow::BuildControls() {
    auto row = Row("ff.controls", kControlHeight + 4, 12);

    sample_ = CreateTextInput("ff.sample", 0, 0, 200, kControlHeight);
    sample_->SetPlaceholder(Tr("Type your own text to see it in every font"));
    sample_->SetText(settings_.sampleText);
    sample_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    sample_->onTextChanged = [this](const std::string& text) {
        settings_.sampleText = text;
        UpdateSampleText();
    };
    row->AddChild(sample_);

    size_ = CreateSlider("ff.size", 0, 0, 130, kControlHeight);
    size_->SetRange(static_cast<float>(kMinSampleSize), static_cast<float>(kMaxSampleSize));
    size_->SetStep(1);
    size_->SetValue(static_cast<float>(settings_.sampleSize));
    size_->SetTooltip(Tr("The size of the samples"));
    size_->layoutItem.SetFlexShrink(0);
    size_->onValueChanging = [this](float value) {
        sizeValue_->SetText(TrF("{0} px", std::to_string(static_cast<int>(value + 0.5f))));
    };
    size_->onValueChanged = [this](float value) {
        settings_.sampleSize = std::clamp(static_cast<int>(value + 0.5f), kMinSampleSize, kMaxSampleSize);
        sizeValue_->SetText(TrF("{0} px", std::to_string(settings_.sampleSize)));
        // The cards' heights follow the size: the page is built again, the
        // family's page and the comparison with it.
        ApplyFilter();
        BuildDetail();
        if (comparing_) BuildCompare();
    };
    row->AddChild(size_);
    sizeValue_ = Line("ff.size.value", TrF("{0} px", std::to_string(settings_.sampleSize)),
                      FontSizeOf(ThemeTextRole::Small), LabelVariant::Muted);
    sizeValue_->size.width = CSSLayout::Dimension::Px(44);
    row->AddChild(sizeValue_);

    return row;
}

// The filters, under the categories in the left column: the script, the
// order, and the two switches.
std::shared_ptr<UltraCanvasContainer> FontFinderWindow::BuildFilters() {
    auto column = Column("ff.filters", 8);
    column->SetPadding(6, 16, 16, 16);
    const float smallSize = FontSizeOf(ThemeTextRole::Small);
    column->AddChild(Line("ff.filters.title", Tr("Filters"), smallSize, LabelVariant::Muted, FontWeight::Bold));
    column->AddChild(Line("ff.filters.script", Tr("Script"), smallSize, LabelVariant::Muted));
    script_ = CreateDropdown("ff.script", 0, 0, 0, kControlHeight);
    script_->SetTooltip(Tr("Only fonts for this script"));
    script_->layoutItem.SetFlexShrink(0);
    script_->onSelectionChanged = [this](int index, const DropdownItem&) {
        filter_.subset = index > 0 && index < static_cast<int>(scriptIds_.size()) ? scriptIds_[index] : std::string();
        ApplyFilter();
    };
    column->AddChild(script_);
    column->AddChild(Line("ff.filters.sort", Tr("Order"), smallSize, LabelVariant::Muted));

    sort_ = CreateDropdown("ff.sort", 0, 0, 0, kControlHeight);
    sort_->AddItem(Tr("By name"));
    sort_->AddItem(Tr("Newest first"));
    sort_->SetSelectedIndex(filter_.sort == FontSort::Newest ? 1 : 0, false);
    sort_->layoutItem.SetFlexShrink(0);
    sort_->onSelectionChanged = [this](int index, const DropdownItem&) {
        filter_.sort = index == 1 ? FontSort::Newest : FontSort::Name;
        ApplyFilter();
    };
    column->AddChild(sort_);

    variable_ = UltraCanvasSwitch::Create("ff.variable", 0, 0, Tr("Variable"), filter_.variableOnly);
    variable_->SetTooltip(Tr("Only variable fonts: one file with every weight"));
    variable_->layoutItem.SetFlexShrink(0);
    variable_->onStateChanged = [this](CheckedState, CheckedState) {
        filter_.variableOnly = variable_->IsChecked();
        ApplyFilter();
    };
    column->AddChild(variable_);

    hideInstalled_ = UltraCanvasSwitch::Create("ff.hide", 0, 0, Tr("Hide installed"), filter_.hideInstalled);
    hideInstalled_->SetTooltip(Tr("Leave out the fonts this computer has already"));
    hideInstalled_->layoutItem.SetFlexShrink(0);
    hideInstalled_->onStateChanged = [this](CheckedState, CheckedState) {
        filter_.hideInstalled = hideInstalled_->IsChecked();
        ApplyFilter();
    };
    column->AddChild(hideInstalled_);

    // FontFinder has no settings window: its own look - System, Light or
    // Dark, whatever the desktop shows - is chosen here, under the filters.
    auto displayTitle = Line("ff.display.title", Tr("Display"), smallSize, LabelVariant::Muted, FontWeight::Bold);
    displayTitle->SetMargin(10, 0, 0, 0);
    column->AddChild(displayTitle);
    column->AddChild(Line("ff.display.theme", AppLookCaption(), smallSize, LabelVariant::Muted));
    auto look = CreateAppLookDropdown("ff.theme", 0, kControlHeight);
    look->SetTooltip(AppLookNote());
    column->AddChild(look);

    // What a card shows: the family's name, or the text typed above the list
    // (a family's page shows that text either way).
    column->AddChild(Line("ff.display.cards", Tr("Cards show"), smallSize, LabelVariant::Muted));
    cardText_ = CreateDropdown("ff.cardtext", 0, 0, 0, kControlHeight);
    cardText_->AddItem(Tr("Your text"));
    cardText_->AddItem(Tr("The font's name"));
    cardText_->SetSelectedIndex(settings_.listShowsName ? 1 : 0, false);
    cardText_->SetTooltip(Tr("Your own text, typed above the list, or each font's name. "
                             "A font's page shows your text either way."));
    cardText_->layoutItem.SetFlexShrink(0);
    cardText_->onSelectionChanged = [this](int index, const DropdownItem&) {
        settings_.listShowsName = index == 1;
        UpdateSampleText();
    };
    column->AddChild(cardText_);
    return column;
}

std::shared_ptr<UltraCanvasContainer> FontFinderWindow::BuildNotice() {
    notice_ = Row("ff.notice", 36, 12);
    notice_->SetPadding(4, 12, 4, 14);
    noticeText_ = Wrapped("ff.notice.text", "", FontSizeOf(ThemeTextRole::Body));
    noticeText_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    notice_->AddChild(noticeText_);
    retry_ = Pill("ff.notice.retry", Tr("Try again"), false);
    retry_->onClick = [this]() { StartRefresh(); };
    notice_->AddChild(retry_);
    notice_->SetVisible(false);
    return notice_;
}

void FontFinderWindow::ApplyLook() {
    if (!window_) return;
    window_->SetBackgroundColor(Roles().ground);
    if (left_ && sidebar_) left_->SetBackgroundColor(sidebar_->GetStyle().backgroundColor);
    if (notice_) {
        notice_->SetBackgroundColor(Roles().panel);
        notice_->SetBorders(1.0f, Roles().line, 10.0f);
    }
    if (detail_) {
        detail_->SetBackgroundColor(Roles().panel);
        detail_->SetBorders(1.0f, Roles().line, 14.0f);
    }
    if (compareBar_) {
        compareBar_->SetBackgroundColor(Roles().panel);
        compareBar_->SetBorders(1.0f, Roles().line, 10.0f);
    }
    // The samples are drawn in the ink of the look: the cards are built again.
    if (haveCatalogue_) {
        ApplyFilter();
        BuildDetail();
        if (comparing_) BuildCompare();
    }
}

void FontFinderWindow::SetNotice(const std::string& text, bool offerRetry) {
    noticeText_->SetText(text);
    retry_->SetVisible(offerRetry);
    notice_->SetVisible(!text.empty());
}

void FontFinderWindow::SaveSettings() {
    settings_.sort = filter_.sort;
    settings_.subset = filter_.subset;
    settings_.variableOnly = filter_.variableOnly;
    settings_.hideInstalled = filter_.hideInstalled;
    settings_.Save(dataFolder_);
}

// ===========================================================================
// The catalogue
// ===========================================================================
void FontFinderWindow::SetupMirror() {
    MirrorConfig config;
    for (const std::string& source : start_.mirrors) config.sources.push_back(source);
    for (const std::string& source : settings_.sources) config.sources.push_back(source);
    for (const char* source : std::initializer_list<const char*>{FONTFINDER_BUILTIN_SERVERS})
        config.sources.push_back(source);
    for (const char* hex : std::initializer_list<const char*>{FONTFINDER_BUILTIN_KEYS}) {
        std::vector<uint8_t> key;
        if (ParsePublicKeyHex(hex, key)) config.keys.push_back(key);
    }
    for (const auto& key : start_.extraKeys) config.keys.push_back(key);
    config.cacheDir = DiskCache::Directory("FontFinder");
    if (config.cacheDir.empty()) {
        std::error_code ec;
        config.cacheDir = PathToUtf8(fs::temp_directory_path(ec) / "FontFinder");
    }
    // A mirror given on the command line has its own cache, so a test
    // mirror never stands in for the real one at the next plain start.
    if (!start_.mirrors.empty()) config.cacheDir = PathToUtf8(PathFromUtf8(config.cacheDir) / "command-line");
    mirror_ = std::make_unique<MirrorClient>(std::move(config));
}

void FontFinderWindow::ReadSystemFonts() {
    // Taken once, before this program registers a font of its own: a family
    // tried here is not installed.
    // The fonts UltraCanvas brings along (media/fonts, registered for this
    // program alone) are not installed on the computer: a family counts
    // when one of its files is somewhere else, or the engine does not say.
    installed_.systemFamilies.clear();
    std::error_code ec;
    const fs::path bundled = fs::weakly_canonical(PathFromUtf8(GetResourcesDir() + "media/fonts"), ec);
    auto isBundled = [&bundled](const std::string& file) {
        if (file.empty() || bundled.empty()) return false;
        std::error_code ignored;
        const fs::path path = fs::weakly_canonical(PathFromUtf8(file), ignored);
        const fs::path relative = path.lexically_relative(bundled);
        return !relative.empty() && *relative.begin() != "..";
    };
    if (auto fonts = GetInstalledFontCatalogue()) {
        for (const InstalledFontFamily& family : *fonts) {
            const bool elsewhere = family.styles.empty() ||
                                   std::any_of(family.styles.begin(), family.styles.end(),
                                               [&isBundled](const InstalledFontStyle& s) { return !isBundled(s.file); });
            if (elsewhere) installed_.systemFamilies.insert(LowerAscii(family.name));
        }
    }
    installed_.ownedIds.clear();
    for (const InstalledFamilyRecord& record : manifest_.Families()) {
        installed_.ownedIds.insert(record.id);
        // Its name is in the engine's list because FontFinder put it there;
        // once removed, it is not installed.
        installed_.systemFamilies.erase(LowerAscii(record.name));
        drawable_.insert(record.id);
    }
}

void FontFinderWindow::LoadCatalogue() {
    auto cached = std::make_shared<FontCatalog>();
    std::string error;
    if (mirror_->LoadCached(*cached, error)) TakeCatalogue(cached);
    StartRefresh();
}

void FontFinderWindow::StartRefresh() {
    if (refreshing_) return;
    refreshing_ = true;
    if (!haveCatalogue_) {
        SetNotice(Tr("Loading the list of fonts."), false);
        count_->SetText("");
    }
    MirrorClient* mirror = mirror_.get();
    workJobs_.Post([this, mirror]() {
        auto fresh = std::make_shared<FontCatalog>();
        std::string error;
        bool changed = true;
        const bool ok = mirror->Refresh(*fresh, error, &changed);
        OnUiThread([this, fresh, ok, changed, error]() {
            refreshing_ = false;
            if (ok) {
                SetNotice("", false);
                if (changed || !haveCatalogue_) TakeCatalogue(fresh);
                return;
            }
            if (haveCatalogue_) {
                SetNotice(TrF("The font server could not be reached, so this is the list from {0}. {1}",
                              mirror_->FetchedAt().substr(0, 10), error),
                          true);
            } else {
                SetNotice(error, true);
            }
        });
    });
}

void FontFinderWindow::TakeCatalogue(std::shared_ptr<const FontCatalog> catalog) {
    catalog_ = std::move(catalog);
    haveCatalogue_ = true;
    // Families FontFinder installed that the list no longer has stay in the
    // manifest: Remove still finds them under Installed if the list has them again.
    FillScripts();
    ApplyFilter();
    if (!selected_.empty() && !FindFamily(selected_)) Select("");
    else BuildDetail();
}

void FontFinderWindow::FillScripts() {
    scriptIds_.clear();
    script_->ClearItems();
    scriptIds_.push_back("");
    script_->AddItem(Tr("Every script"));
    int selected = 0;
    if (catalog_) {
        for (const auto& [subset, count] : SubsetsByCount(*catalog_)) {
            if (subset == filter_.subset) selected = static_cast<int>(scriptIds_.size());
            scriptIds_.push_back(subset);
            script_->AddItem(SubsetLabel(subset) + "  (" + std::to_string(count) + ")");
        }
    }
    if (selected == 0) filter_.subset.clear();
    script_->SetSelectedIndex(selected, false);
}

bool FontFinderWindow::NeedsUpdateHere(const FontFamilyEntry& family) const {
    const InstalledFamilyRecord* record = manifest_.Find(family.id);
    return record && UserFontInstallAvailable() && NeedsUpdate(*record, family);
}

const FontFamilyEntry* FontFinderWindow::FindFamily(const std::string& id) const {
    return catalog_ ? catalog_->Find(id) : nullptr;
}

// ===========================================================================
// The grid
// ===========================================================================
void FontFinderWindow::ApplyFilter() {
    if (!catalog_) return;
    results_ = FilterFamilies(*catalog_, filter_, installed_);
    previewJobs_.DropPending();
    previewAsked_.clear();
    cards_.clear();
    DropSampleLabels("ff.card.");
    grid_->ClearChildren();
    more_.reset();
    shown_ = 0;
    if (results_.empty()) {
        auto empty = Wrapped("ff.empty",
                             filter_.view == FontView::Installed
                                 ? Tr("None of the fonts in the list is installed yet. Choose one under All fonts "
                                      "and install it.")
                                 : Tr("No font matches. Try fewer words, or another category or script."),
                             FontSizeOf(ThemeTextRole::Body), LabelVariant::Muted);
        empty->size.width = CSSLayout::Dimension::Px(420);
        grid_->AddChild(empty);
    } else {
        AddCards(0, std::min(kPageSize, results_.size()));
    }
    UpdateCounts();
    // A selected family's page reads its samples' labels anew.
    if (!selected_.empty()) BuildDetail();
}

void FontFinderWindow::ShowMore() {
    AddCards(shown_, std::min(shown_ + kPageSize, results_.size()));
}

void FontFinderWindow::AddCards(size_t from, size_t to) {
    // The "Show more" button of the page before goes; one comes after these.
    if (more_) {
        grid_->RemoveChild(more_);
        more_.reset();
    }
    for (size_t i = from; i < to; ++i) {
        const FontFamilyEntry& family = *results_[i];
        grid_->AddChild(BuildCard(family));
        RequestPreview(family);
    }
    shown_ = to;
    if (shown_ < results_.size()) {
        const size_t next = std::min(kPageSize, results_.size() - shown_);
        more_ = Pill("ff.more", TrN("Show {n} more", "Show {n} more", static_cast<long long>(next)), false, 160);
        more_->onClick = [this]() { ShowMore(); };
        grid_->AddChild(more_);
    }
}

float FontFinderWindow::GridRoom() const {
    float room = static_cast<float>(windowWidth_) - kMainPadding - kGridPadding;
    if (left_) room -= left_->size.width.value;
    if (detail_ && detail_->IsVisible()) room -= kDetailWidth + kGap;
    // A first guess, before the layout: a shown scrollbar takes its track
    // from the content on top of the padding (UltraCanvasContainer::Arrange).
    // CardGrid measures the real width afterwards.
    if (grid_) room -= static_cast<float>(grid_->GetContainerStyle().scrollbarStyle.Gutter());
    return room;
}

float FontFinderWindow::CardWidthFor(float room) {
    const int columns = std::max(1, static_cast<int>((room + kGap) / (kCardWidth + kGap)));
    return std::max(kCardWidth, std::floor((room - kGap * static_cast<float>(columns - 1)) / static_cast<float>(columns)));
}

void FontFinderWindow::LayoutCards() {
    if (FitCards(CardWidthFor(GridRoom()))) grid_->InvalidateLayout();
}

float FontFinderWindow::PreviewScale(const FontFamilyEntry& family, float size) const {
    const int pixels = catalog_ ? catalog_->previewScale : 2;
    // The strip's em in logical pixels, as the mirror rounded it.
    const float em = std::floor(static_cast<float>(family.preview.height * pixels) * kPreviewEmShare) /
                     static_cast<float>(pixels);
    return em > 0.0f ? size / em : 1.0f;
}

float FontFinderWindow::PreviewWidth(const FontFamilyEntry& family, float size) const {
    return static_cast<float>(family.preview.width) * PreviewScale(family, size);
}

bool FontFinderWindow::FitCards(float width) {
    if (std::abs(width - cardWidth_) < 0.5f) return false;
    cardWidth_ = width;
    for (auto& [id, parts] : cards_) {
        parts.card->size.width = CSSLayout::Dimension::Px(width);
        // The sample follows: a label or a strip as wide as the card's inside.
        // A strip no wider than itself.
        const FontFamilyEntry* family = FindFamily(id);
        for (const auto& child : parts.sample->GetChildren()) {
            float inner = width - kCardPadding;
            if (family && dynamic_cast<UltraCanvasImageElement*>(child.get()))
                inner = std::min(inner, PreviewWidth(*family, static_cast<float>(settings_.sampleSize)));
            child->size.width = CSSLayout::Dimension::Px(inner);
        }
        parts.card->InvalidateLayout();
    }
    return true;
}

void FontFinderWindow::UpdateCounts() {
    if (!catalog_) return;
    const long long all = static_cast<long long>(catalog_->families.size());
    const long long found = static_cast<long long>(results_.size());
    if (found == all) count_->SetText(TrN("{n} family", "{n} families", all));
    else count_->SetText(TrF("{0} of {1}", std::to_string(found), TrN("{n} family", "{n} families", all)));
    int installedCount = 0;
    for (const FontFamilyEntry& family : catalog_->families)
        if (installed_.Installed(family)) ++installedCount;
    sidebar_->SetBadge("installed", installedCount);
}

std::shared_ptr<UltraCanvasUIElement> FontFinderWindow::BuildSample(const FontFamilyEntry& family,
                                                                    const std::string& id, float width,
                                                                    float sampleSize) {
    const float size = sampleSize > 0.0f ? sampleSize : static_cast<float>(settings_.sampleSize);
    if (blank_.count(family.id)) {
        // Nothing to see in it: say so, rather than leave the card empty.
        // One line, not wrapped: a wrapped label measures tall before it has
        // its width, and the grid's row kept that height.
        auto note = Line(id, Tr("This font has no visible characters."), FontSizeOf(ThemeTextRole::Small),
                         LabelVariant::Muted);
        note->size.width = CSSLayout::Dimension::Px(width);
        return note;
    }
    if (CanDraw(family)) {
        auto label = FontLine(id, SampleTextFor(id, family), family.name, size);
        label->size.width = CSSLayout::Dimension::Px(width);
        sampleLabels_.push_back(label.get());
        sampleIds_.push_back(family.id);
        return label;
    }
    if (family.preview.present) {
        // The strip is the family's name, drawn at the mirror, in the theme's
        // ink; scaled so its letters are as big as a sample drawn as text at
        // this size. A name too long for the card is cut at the end, as the
        // text's is, not shrunk.
        const float scale = PreviewScale(family, size);
        const float height = static_cast<float>(family.preview.height) * scale;
        auto image = CreateImageElement(id, 0, 0, std::min(width, PreviewWidth(family, size)), height);
        image->SetFitMode(ImageFitMode::Cover);
        image->SetImagePosition({ImageAxisPosition::Fraction(0.0f), ImageAxisPosition::Fraction(0.5f)});
        image->SetMaskColor(Roles().ink);
        image->layoutItem.SetFlexShrink(0);
        const auto cached = previews_.find(family.id);
        if (cached != previews_.end()) image->LoadFromFile(cached->second);
        return image;
    }
    // No preview: the name in the interface's font.
    auto label = Line(id, family.name, std::min(size, 28.0f), LabelVariant::Body, FontWeight::Bold);
    label->size.width = CSSLayout::Dimension::Px(width);
    return label;
}

std::shared_ptr<UltraCanvasCard> FontFinderWindow::BuildCard(const FontFamilyEntry& family) {
    const std::string id = "ff.card." + family.id;
    std::string subtitle = family.categories.empty() ? std::string() : CategoryLabel(family.categories.front());
    const long long styles = static_cast<long long>(family.files.size());
    subtitle += (subtitle.empty() ? "" : "  ·  ") +
                (family.variable ? Tr("Variable") : TrN("{n} style", "{n} styles", styles));
    auto card = CreateCard(id, family.name, subtitle);
    // Every card of the row equally wide, filling it (CardWidth).
    card->size.width = CSSLayout::Dimension::Px(cardWidth_);
    card->layoutItem.SetFlexShrink(0).SetFlexGrow(0);
    if (selected_ == family.id) card->SetSelected(true);

    auto sampleBox = Column(id + ".samplebox", 0);
    sampleBox->SetPadding(2, 0, 0, 0);
    sampleBox->AddChild(BuildSample(family, id + ".sample", cardWidth_ - kCardPadding));
    card->AddContent(sampleBox);

    // The button and the Installed badge at the header's right, beside the
    // name: no row of its own under the sample, so a card is no taller than
    // its name and its sample.
    auto trailing = Row(id + ".trailing", 28, 8);
    trailing->size.width = CSSLayout::Dimension::Auto();
    auto badge = CreateBadge(id + ".badge", 0, 0, Tr("Installed"), BadgeVariant::Successful);
    badge->SetVisible(false);
    trailing->AddChild(badge);
    auto action = CreateButton(id + ".action", 0, 0, 72, 28, Tr("Install"));
    action->layoutItem.SetFlexShrink(0);
    action->onClick = [this, fid = family.id]() {
        const FontFamilyEntry* f = FindFamily(fid);
        if (!f) return;
        if (installed_.Owned(*f) && !NeedsUpdateHere(*f)) Remove(fid);
        else Install(fid);
    };
    trailing->AddChild(action);
    card->SetTrailing(trailing);
    const std::string fid = family.id;
    card->onClick = [this, fid]() { Select(fid); };

    CardParts parts;
    parts.card = card.get();
    parts.sample = sampleBox.get();
    parts.action = action.get();
    parts.badge = badge.get();
    cards_[family.id] = parts;
    UpdateCardState(family.id);
    return card;
}

void FontFinderWindow::UpdateCardState(const std::string& id) {
    const FontFamilyEntry* family = FindFamily(id);
    if (!family) return;
    auto setAction = [this, family](UltraCanvasButton* button) {
        if (!button) return;
        const auto busy = busy_.find(family->id);
        if (busy != busy_.end()) {
            button->SetText(busy->second);
            button->SetDisabled(true);
        } else if (installed_.Owned(*family)) {
            button->SetText(NeedsUpdateHere(*family) ? Tr("Update") : Tr("Remove"));
            button->SetDisabled(false);
        } else if (installed_.OnSystem(*family)) {
            button->SetText(Tr("Installed"));
            button->SetDisabled(true);
        } else {
            button->SetText(Tr("Install"));
            button->SetDisabled(!UserFontInstallAvailable());
        }
    };
    const auto it = cards_.find(id);
    if (it != cards_.end()) {
        setAction(it->second.action);
        // The badge says Installed where the button does not already.
        if (it->second.badge)
            it->second.badge->SetVisible(installed_.Installed(*family) && installed_.Owned(*family));
    }
    if (id == selected_) {
        setAction(detailAction_.get());
        if (detailCompare_) {
            const bool in = std::count(compare_.begin(), compare_.end(), id) != 0;
            detailCompare_->SetText(in ? Tr("Comparing") : Tr("Compare"));
            detailCompare_->SetThemeVariant(in ? ButtonVariant::Primary : ButtonVariant::Standard);
            detailCompare_->SetDisabled(!in && compare_.size() >= kMaxCompare);
        }
        if (detailStatus_) {
            const auto busy = busy_.find(id);
            std::string status;
            if (busy != busy_.end()) status = busy->second;
            else if (installed_.Owned(*family)) {
                status = NeedsUpdateHere(*family)
                             ? Tr("Installed by FontFinder; the list has a newer version.")
                             : Tr("Installed by FontFinder, for you alone.");
            }
            else if (installed_.OnSystem(*family)) status = Tr("This computer has this font already.");
            else if (!UserFontInstallAvailable()) status = Tr("Fonts cannot be installed on this computer.");
            detailStatus_->SetText(status);
            detailStatus_->SetVisible(!status.empty());
        }
    }
}

std::string FontFinderWindow::SampleTextFor(const std::string& id, const FontFamilyEntry& family) const {
    // A card - in the list, or a suggestion on a family's page - shows the
    // family's name when the setting says so; everything else the user's text.
    const bool card = id.rfind("ff.card.", 0) == 0 || id.rfind("ff.detail.pair.", 0) == 0;
    if (card && settings_.listShowsName) return family.name;
    if (!settings_.sampleText.empty()) return settings_.sampleText;
    return id.rfind("ff.compare.", 0) == 0 ? ComparisonText() : family.name;
}

void FontFinderWindow::UpdateSampleText() {
    for (size_t i = 0; i < sampleLabels_.size(); ++i) {
        const FontFamilyEntry* family = FindFamily(sampleIds_[i]);
        if (!family) continue;
        sampleLabels_[i]->SetText(SampleTextFor(sampleLabels_[i]->GetIdentifier(), *family));
    }
}

void FontFinderWindow::Select(const std::string& id) {
    if (!selected_.empty()) {
        const auto old = cards_.find(selected_);
        if (old != cards_.end()) old->second.card->SetSelected(false);
    }
    selected_ = id;
    const auto now = cards_.find(id);
    if (now != cards_.end()) now->second.card->SetSelected(true);
    BuildDetail();
    LayoutCards();
    if (comparing_) BuildCompare();
    if (const FontFamilyEntry* family = FindFamily(id)) {
        if (!CanDraw(*family)) TryFamily(*family);
    }
}

// ===========================================================================
// A family's page
// ===========================================================================
void FontFinderWindow::BuildDetail() {
    // The page's sample labels go; the cards' stay.
    DropSampleLabels("ff.detail.");
    detail_->ClearChildren();
    detailAction_.reset();
    detailCompare_.reset();
    detailStatus_.reset();
    const FontFamilyEntry* family = FindFamily(selected_);
    detail_->SetVisible(family != nullptr);
    if (!family) return;
    const float body = FontSizeOf(ThemeTextRole::Body);
    const float smallSize = FontSizeOf(ThemeTextRole::Small);
    // The page's padding, and its scrollbar beside the content.
    const float inner = kDetailWidth - 34.0f - 16.0f;

    auto top = Row("ff.detail.top", 28, 8);
    auto name = Line("ff.detail.name", family->name, FontSizeOf(ThemeTextRole::Title), LabelVariant::Heading,
                     FontWeight::Bold);
    name->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    top->AddChild(name);
    auto close = CreateButton("ff.detail.close", 0, 0, 28, 28, "");
    close->SetIcon(Icon("notification-close.svg"));
    close->SetIconPosition(ButtonIconPosition::Center);
    close->SetIconSize(14, 14);
    close->SetUseIconAsMask(true);
    close->SetTooltip(Tr("Close this page"));
    close->SetThemeVariant(ButtonVariant::Standard);
    close->SetFollowTheme(true);
    close->onClick = [this]() { Select(""); };
    auto info = CreateButton("ff.detail.info", 0, 0, 28, 28, "");
    info->SetIcon(Icon("dialog/information.svg"));
    info->SetIconPosition(ButtonIconPosition::Center);
    info->SetIconSize(16, 16);
    info->SetUseIconAsMask(true);
    info->SetTooltip(Tr("About this font: where it comes from, its files"));
    info->SetThemeVariant(ButtonVariant::Standard);
    info->SetFollowTheme(true);
    info->onClick = [this]() { ShowInfo(selected_); };
    top->AddChild(info);
    top->AddChild(close);
    detail_->AddChild(top);
    if (!family->designers.empty())
        detail_->AddChild(Wrapped("ff.detail.designers", TrF("by {0}", JoinStrings(family->designers, ", ")), body,
                                  LabelVariant::Muted));
    if (blank_.count(family->id))
        detail_->AddChild(Wrapped("ff.detail.blank",
                                  Tr("This font has no visible characters: it draws nothing, by design. "
                                     "Programs use such a font to hold a place for text that is not shown yet."),
                                  smallSize, LabelVariant::Muted));

    auto actions = Row("ff.detail.actions", kControlHeight, 10);
    detailAction_ = Pill("ff.detail.action", Tr("Install"), true, 120);
    detailAction_->onClick = [this]() {
        const FontFamilyEntry* f = FindFamily(selected_);
        if (!f) return;
        if (installed_.Owned(*f) && !NeedsUpdateHere(*f)) Remove(f->id);
        else Install(f->id);
    };
    actions->AddChild(detailAction_);
    detailCompare_ = Pill("ff.detail.compare", Tr("Compare"), false, 96);
    detailCompare_->SetTooltip(Tr("Put this family side by side with others, up to four"));
    detailCompare_->onClick = [this]() { ToggleCompare(selected_); };
    actions->AddChild(detailCompare_);
    auto size = Line("ff.detail.size", SizeLabel(family->size), smallSize, LabelVariant::Muted);
    size->layoutItem.SetFlexGrow(1);
    actions->AddChild(size);
    detail_->AddChild(actions);
    detailStatus_ = Wrapped("ff.detail.status", "", smallSize, LabelVariant::Muted);
    detail_->AddChild(detailStatus_);
    UpdateCardState(family->id);

    // The samples: in the font once it can be drawn here, else the strip;
    // none for a font that draws nothing (the note above says so).
    const bool blank = blank_.count(family->id) != 0;
    if (!blank)
        detail_->AddChild(Line("ff.detail.samples.title", Tr("Samples"), body, LabelVariant::Heading, FontWeight::Bold));
    if (blank) {
    } else if (CanDraw(*family)) {
        const std::string text = settings_.sampleText.empty() ? family->name : settings_.sampleText;
        const float sampleSize = static_cast<float>(std::min(settings_.sampleSize, 48));
        int n = 0;
        auto add = [&](FontWeight weight, bool italic, const std::string& caption) {
            const std::string id = "ff.detail.sample." + std::to_string(n++);
            detail_->AddChild(Line(id + ".caption", caption, smallSize, LabelVariant::Faint));
            auto label = FontLine(id, text, family->name, sampleSize, weight, italic);
            label->size.width = CSSLayout::Dimension::Px(inner);
            sampleLabels_.push_back(label.get());
            sampleIds_.push_back(family->id);
            detail_->AddChild(label);
        };
        for (const auto& [weight, caption] : SampleWeights(*family)) add(weight, false, caption);
        if (family->HasItalic()) add(FontWeight::Normal, true, Tr("Italic"));
        // The letters and figures of the alphabet, as a character set at a glance.
        auto characters = [&](const std::string& id, const std::string& text) {
            auto line = FontLine(id, text, family->name, 18);
            line->SetWrap(TextWrap::WrapWord);
            line->size.width = CSSLayout::Dimension::Px(inner);
            line->size.height = CSSLayout::Dimension::Auto();
            detail_->AddChild(line);
        };
        characters("ff.detail.alphabet", "ABCDEFGHIJKLM NOPQRSTUVWXYZ abcdefghijklm nopqrstuvwxyz");
        // The figures, the punctuation and the signs, each group a line of its own.
        characters("ff.detail.figures", "0123456789 ,;_<>=?");
        characters("ff.detail.symbols", "\xC2\xB0!\"\xC2\xA7$%&/(){}[]+-~\xE2\x82\xAC@|");   // degree, section, euro in UTF-8
    } else {
        detail_->AddChild(BuildSample(*family, "ff.detail.preview", inner));
        detail_->AddChild(Wrapped("ff.detail.trying",
                                  trying_.count(family->id) ? Tr("Downloading the font to show your text in it.")
                                                            : Tr("Your text is shown in this font once it is downloaded."),
                                  smallSize, LabelVariant::Muted));
    }

    BuildPairings(*family, inner);

    // What the family is.
    detail_->AddChild(Line("ff.detail.about.title", Tr("About"), body, LabelVariant::Heading, FontWeight::Bold));
    std::vector<std::string> styles;
    if (family->variable) {
        for (const FontAxis& axis : family->axes) {
            if (axis.tag == "wght")
                styles.push_back(TrF("weight {0} to {1}", std::to_string(static_cast<int>(axis.min)),
                                     std::to_string(static_cast<int>(axis.max))));
            else if (axis.tag == "wdth")
                styles.push_back(TrF("width {0} to {1}", std::to_string(static_cast<int>(axis.min)),
                                     std::to_string(static_cast<int>(axis.max))));
        }
    }
    for (int weight : family->Weights()) {
        if (family->variable) break;
        styles.push_back(WeightLabel(weight));
    }
    if (family->HasItalic()) styles.push_back(Tr("Italic"));
    std::vector<std::string> facts;
    std::vector<std::string> categories;
    for (const std::string& c : family->categories) categories.push_back(CategoryLabel(c));
    if (!categories.empty()) facts.push_back(TrF("Category: {0}", JoinStrings(categories, ", ")));
    facts.push_back(family->variable ? TrF("Variable font: {0}", JoinStrings(styles, ", "))
                                     : TrF("Styles: {0}", JoinStrings(styles, ", ")));
    std::vector<std::string> scripts;
    for (const std::string& s : family->subsets) scripts.push_back(SubsetLabel(s));
    if (!scripts.empty()) facts.push_back(TrF("Scripts: {0}", JoinStrings(scripts, ", ")));
    if (!family->dateAdded.empty()) facts.push_back(TrF("Published: {0}", family->dateAdded));
    int n = 0;
    for (const std::string& fact : facts)
        detail_->AddChild(Wrapped("ff.detail.fact." + std::to_string(n++), fact, smallSize));
    if (!family->description.empty())
        detail_->AddChild(Wrapped("ff.detail.description", family->description, smallSize, LabelVariant::Muted));

    // The licence: the name, and the whole text a click away.
    detail_->AddChild(Line("ff.detail.licence.title", Tr("Licence"), body, LabelVariant::Heading, FontWeight::Bold));
    detail_->AddChild(Wrapped("ff.detail.licence.name", LicenseLabel(family->license), smallSize));
    detail_->AddChild(Wrapped("ff.detail.licence.note",
                              Tr("Free to use, in documents and programs, for personal and commercial work. "
                                 "The font may be shared with its licence, but not sold on its own."),
                              smallSize, LabelVariant::Muted));
    auto licence = Pill("ff.detail.licence.read", Tr("Read the licence"), false, 140);
    licence->onClick = [this]() { ShowLicence(selected_); };
    auto licenceRow = Row("ff.detail.licence.row", kControlHeight);
    licenceRow->AddChild(licence);
    detail_->AddChild(licenceRow);
}

// ===========================================================================
// Downloads and installs
// ===========================================================================
void FontFinderWindow::RequestPreview(const FontFamilyEntry& family) {
    // Fetched for a family drawn as text too: its strip tells a blank font.
    if (!family.preview.present || previews_.count(family.id) ||
        previewAsked_.count(family.id))
        return;
    previewAsked_.insert(family.id);
    const std::string id = family.id, path = family.preview.path, sha = family.preview.sha256;
    const MirrorClient* mirror = mirror_.get();
    previewJobs_.Post([this, mirror, id, path, sha]() {
        std::string local, error;
        if (!mirror->FetchAsset(path, sha, local, error)) {
            std::cerr << "FontFinder: preview of " << id << ": " << error << "\n";
            return;
        }
        OnUiThread([this, id, local]() { OnPreviewReady(id, local); });
    });
}

void FontFinderWindow::OnPreviewReady(const std::string& id, const std::string& path) {
    previews_[id] = path;
    if (PreviewIsBlank(path)) {
        // A font with nothing to draw: its card, its page and a suggestion
        // of it say so instead.
        blank_.insert(id);
        const FontFamilyEntry* family = FindFamily(id);
        const auto card = cards_.find(id);
        if (family && card != cards_.end()) {
            card->second.sample->ClearChildren();
            card->second.sample->AddChild(BuildSample(*family, card->second.card->GetIdentifier() + ".sample",
                                                      cardWidth_ - kCardPadding));
        }
        if (id == selected_ || detail_->FindChildById("ff.detail.pair." + id + ".sample")) BuildDetail();
        return;
    }
    auto load = [&path](UltraCanvasUIElement* element) {
        if (auto* image = dynamic_cast<UltraCanvasImageElement*>(element)) image->LoadFromFile(path);
    };
    const auto it = cards_.find(id);
    if (it != cards_.end() && it->second.sample) {
        for (const auto& child : it->second.sample->GetChildren()) load(child.get());
    }
    if (id == selected_) {
        if (auto* preview = detail_->FindChildById("ff.detail.preview")) load(preview);
    }
    // A partner on the page, a column of the comparison.
    if (auto* partner = detail_->FindChildById("ff.detail.pair." + id + ".sample")) load(partner);
    if (comparing_) {
        if (auto* column = compareView_->FindChildById("ff.compare." + id + ".preview")) load(column);
    }
}

void FontFinderWindow::TryFamily(const FontFamilyEntry& family) {
    const FontFileEntry* file = family.RegularFile();
    if (!file || trying_.count(family.id)) return;
    trying_.insert(family.id);
    const std::string id = family.id, path = file->path, sha = file->sha256;
    const MirrorClient* mirror = mirror_.get();
    previewJobs_.Post([this, mirror, id, path, sha]() {
        std::string local, error;
        const bool ok = mirror->FetchAsset(path, sha, local, error);
        OnUiThread([this, id, local, ok, error]() {
            trying_.erase(id);
            // Drawn in this program only: nothing is installed by trying.
            if (ok && app_.RegisterFontFile(local)) {
                drawable_.insert(id);
                const auto card = cards_.find(id);
                const FontFamilyEntry* family = FindFamily(id);
                if (card != cards_.end() && family) {
                    card->second.sample->ClearChildren();
                    card->second.sample->AddChild(BuildSample(*family, card->second.card->GetIdentifier() + ".sample",
                                                              cardWidth_ - kCardPadding));
                }
            } else if (!ok) {
                std::cerr << "FontFinder: " << error << "\n";
            }
            if (id == selected_) BuildDetail();
            if (comparing_ && std::count(compare_.begin(), compare_.end(), id)) BuildCompare();
        });
    });
}

void FontFinderWindow::Install(const std::string& id) {
    const FontFamilyEntry* found = FindFamily(id);
    if (!found || Busy(id)) return;
    const FontFamilyEntry family = *found;   // the job's own copy
    const InstalledFamilyRecord* record = manifest_.Find(id);
    std::shared_ptr<InstalledFamilyRecord> previous =
        record ? std::make_shared<InstalledFamilyRecord>(*record) : nullptr;
    busy_[id] = Tr("Waiting");
    UpdateCardState(id);
    const MirrorClient* mirror = mirror_.get();
    workJobs_.Post([this, mirror, family, previous]() {
        const std::string id = family.id;
        OnUiThread([this, id]() {
            busy_[id] = Tr("Installing");
            UpdateCardState(id);
        });
        const InstallOutcome outcome = InstallFamily(*mirror, family, previous.get(), [this, id](int done, int total) {
            OnUiThread([this, id, done, total]() {
                if (!busy_.count(id)) return;
                busy_[id] = TrF("Installing {0} of {1}", std::to_string(done), std::to_string(total));
                UpdateCardState(id);
            });
        });
        OnUiThread([this, outcome, name = family.name]() {
            const std::string& id = outcome.record.id;
            busy_.erase(id);
            if (!outcome.ok) {
                UpdateCardState(id);
                UltraCanvasDialogManager::ShowError(TrF("{0} could not be installed.", name) + "\n\n" + outcome.error,
                                                    Tr("FontFinder"), nullptr, window_.get());
                return;
            }
            manifest_.Put(outcome.record);
            std::string error;
            if (!manifest_.Save(error)) std::cerr << "FontFinder: " << error << "\n";
            installed_.ownedIds.insert(id);
            for (const std::string& path : outcome.paths) app_.RegisterFontFile(path);
            const bool wasDrawable = drawable_.count(id) != 0;
            drawable_.insert(id);
            UpdateCounts();
            if (!wasDrawable) {
                const auto card = cards_.find(id);
                const FontFamilyEntry* family = FindFamily(id);
                if (card != cards_.end() && family) {
                    card->second.sample->ClearChildren();
                    card->second.sample->AddChild(BuildSample(*family, card->second.card->GetIdentifier() + ".sample",
                                                              cardWidth_ - kCardPadding));
                }
            }
            UpdateCardState(id);
            if (id == selected_) BuildDetail();
            if (comparing_ && std::count(compare_.begin(), compare_.end(), id)) BuildCompare();
        });
    });
}

void FontFinderWindow::Remove(const std::string& id) {
    const InstalledFamilyRecord* record = manifest_.Find(id);
    if (!record || Busy(id)) return;
    const std::string name = record->name;
    UltraCanvasDialogManager::ShowConfirmation(
        TrF("Remove {0} from this computer? Documents that use it show another font until it is installed again.",
            name),
        Tr("FontFinder"),
        [this, id, name](bool confirmed) {
            const InstalledFamilyRecord* record = manifest_.Find(id);
            if (!confirmed || !record) return;
            std::vector<InstalledFontFile> remaining;
            std::string error;
            const bool ok = UninstallFamily(*record, remaining, error);
            if (remaining.empty()) {
                manifest_.Remove(id);
                installed_.ownedIds.erase(id);
            } else {
                InstalledFamilyRecord rest = *record;
                rest.files = remaining;
                manifest_.Put(rest);
            }
            std::string saveError;
            if (!manifest_.Save(saveError)) std::cerr << "FontFinder: " << saveError << "\n";
            UpdateCounts();
            if (filter_.view == FontView::Installed) ApplyFilter();
            else UpdateCardState(id);
            if (id == selected_) BuildDetail();
            if (!ok)
                UltraCanvasDialogManager::ShowError(TrF("{0} could not be removed completely.", name) + "\n\n" + error,
                                                    Tr("FontFinder"), nullptr, window_.get());
        },
        window_.get());
}

void FontFinderWindow::ShowLicence(const std::string& id) {
    const FontFamilyEntry* family = FindFamily(id);
    if (!family || family->licenseFiles.empty()) return;
    const std::vector<FontLicenseFile> files = family->licenseFiles;
    const std::string name = family->name;
    const MirrorClient* mirror = mirror_.get();
    previewJobs_.Post([this, mirror, files, name]() {
        std::string text, error;
        for (const FontLicenseFile& file : files) {
            std::string local;
            if (!mirror->FetchAsset(file.path, file.sha256, local, error)) break;
            text += (text.empty() ? "" : "\n\n") + std::string("===== ") + file.name + " =====\n\n" + ReadText(local);
        }
        OnUiThread([this, text, error, name]() {
            if (text.empty()) {
                UltraCanvasDialogManager::ShowError(error, Tr("FontFinder"), nullptr, window_.get());
                return;
            }
            DialogConfig config;
            config.title = TrF("Licence of {0}", name);
            config.width = 680;
            config.height = 560;
            auto dialog = UltraCanvasDialogManager::CreateDialog(config);
            if (!dialog) return;
            dialog->SetIconVisible(false);
            dialog->SetMessage(TrF("The licence {0} comes with.", name));
            auto area = std::make_shared<UltraCanvasTextArea>("ff.licence.text", 0, 0, 640, 400);
            area->SetText(text, false);
            area->SetWordWrap(true);
            area->SetReadOnly(true);
            dialog->AddDialogElement(area);
            UltraCanvasDialogManager::ShowDialog(dialog, nullptr, window_.get());
        });
    });
}

void FontFinderWindow::ShowInfo(const std::string& id) {
    const FontFamilyEntry* family = FindFamily(id);
    if (!family) return;
    std::string text;
    auto add = [&text](const std::string& caption, const std::string& value) {
        if (value.empty()) return;
        text += caption + ": " + value + "\n";
    };
    add(Tr("Family"), family->name);
    add(Tr("Designers"), JoinStrings(family->designers, ", "));
    add(Tr("Licence"), LicenseLabel(family->license));
    add(Tr("Published"), family->dateAdded);
    add(Tr("Original project"), family->repository);
    add(Tr("Published in"), family->upstream);
    add(Tr("Served by"), Tr("the ULTRA OS font mirror: every file checked against its SHA-256"));
    add(Tr("Size"), SizeLabel(family->size));
    if (!family->files.empty()) {
        text += "\n" + TrN("{n} file", "{n} files", static_cast<long long>(family->files.size())) + "\n";
        for (const FontFileEntry& file : family->files) {
            text += "\n" + (file.fullName.empty() ? file.name : file.fullName) + "\n";
            add("  " + Tr("File"), file.name);
            add("  " + Tr("Outlines"), file.outlines);
            add("  " + Tr("PostScript name"), file.postScriptName);
            add("  " + Tr("Size"), SizeLabel(file.size));
            add("  " + Tr("Original file"), file.upstreamUrl);
            add("  SHA-256", file.sha256);
        }
    }
    DialogConfig config;
    config.title = TrF("About {0}", family->name);
    config.width = 680;
    config.height = 520;
    auto dialog = UltraCanvasDialogManager::CreateDialog(config);
    if (!dialog) return;
    dialog->SetIconVisible(false);
    dialog->SetMessage(TrF("Where {0} comes from, and its files.", family->name));
    auto area = std::make_shared<UltraCanvasTextArea>("ff.info.text", 0, 0, 640, 380);
    area->SetText(text, false);
    area->SetWordWrap(true);
    area->SetReadOnly(true);
    dialog->AddDialogElement(area);
    UltraCanvasDialogManager::ShowDialog(dialog, nullptr, window_.get());
}

// ===========================================================================
// Goes well with
// ===========================================================================
void FontFinderWindow::BuildPairings(const FontFamilyEntry& family, float width) {
    if (!catalog_) return;
    const std::vector<FontPairing> pairings = SuggestPairings(*catalog_, family, 4);
    if (pairings.empty()) return;
    detail_->AddChild(Line("ff.detail.pairs.title", Tr("Goes well with"), FontSizeOf(ThemeTextRole::Body),
                           LabelVariant::Heading, FontWeight::Bold));
    for (const FontPairing& pairing : pairings) {
        const FontFamilyEntry& partner = *pairing.family;
        const std::string id = "ff.detail.pair." + partner.id;
        std::string note = PairingRoleLabel(pairing.role);
        const std::string reason = PairingReasonLabel(pairing.reason);
        if (!reason.empty()) note += "  ·  " + reason;
        auto card = CreateCard(id, partner.name, note);
        card->size.width = CSSLayout::Dimension::Px(width);
        card->layoutItem.SetFlexShrink(0).SetFlexGrow(0);
        card->AddContent(BuildSample(partner, id + ".sample", width - kCardPadding, 28.0f));
        auto compare = CreateButton(id + ".compare", 0, 0, 72, 28, Tr("Compare"));
        compare->onClick = [this, a = family.id, b = partner.id]() { CompareWith(a, b); };
        card->SetTrailing(compare);   // beside the name, as on the list's cards
        card->onClick = [this, pid = partner.id]() { Select(pid); };
        detail_->AddChild(card);
        RequestPreview(partner);
    }
}

// ===========================================================================
// Side by side
// ===========================================================================
std::shared_ptr<UltraCanvasContainer> FontFinderWindow::BuildCompareBar() {
    compareBar_ = Row("ff.comparebar", 40, 12);
    compareBar_->SetPadding(4, 8, 4, 14);
    compareText_ = Line("ff.comparebar.text", "", FontSizeOf(ThemeTextRole::Body));
    compareText_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    compareBar_->AddChild(compareText_);
    compareShow_ = Pill("ff.comparebar.show", Tr("Show side by side"), true, 150);
    compareShow_->onClick = [this]() { ShowComparison(!comparing_); };
    compareBar_->AddChild(compareShow_);
    auto clear = Pill("ff.comparebar.clear", Tr("Clear"), false, 80);
    clear->SetTooltip(Tr("Take every family out of the comparison"));
    clear->onClick = [this]() {
        compare_.clear();
        ShowComparison(false);
        if (!selected_.empty()) UpdateCardState(selected_);
    };
    compareBar_->AddChild(clear);
    compareBar_->SetVisible(false);
    return compareBar_;
}

void FontFinderWindow::UpdateCompareBar() {
    if (!compareBar_) return;
    compareBar_->SetVisible(!compare_.empty());
    std::vector<std::string> names;
    for (const std::string& id : compare_)
        if (const FontFamilyEntry* family = FindFamily(id)) names.push_back(family->name);
    compareText_->SetText(TrF("Side by side: {0}", JoinStrings(names, ", ")));
    compareShow_->SetText(comparing_ ? Tr("Back to all fonts") : Tr("Show side by side"));
}

void FontFinderWindow::ToggleCompare(const std::string& id) {
    if (id.empty()) return;
    const auto it = std::find(compare_.begin(), compare_.end(), id);
    if (it != compare_.end()) {
        compare_.erase(it);
    } else {
        if (compare_.size() >= kMaxCompare) return;
        compare_.push_back(id);
    }
    if (compare_.empty()) ShowComparison(false);
    else if (comparing_) BuildCompare();
    UpdateCompareBar();
    UpdateCardState(id);
}

void FontFinderWindow::CompareWith(const std::string& a, const std::string& b) {
    compare_ = {a, b};
    ShowComparison(true);
    if (!selected_.empty()) UpdateCardState(selected_);
}

void FontFinderWindow::ShowComparison(bool show) {
    if (compare_.empty()) show = false;
    comparing_ = show;
    grid_->SetVisible(!show);
    compareView_->SetVisible(show);
    if (show) {
        BuildCompare();
    } else {
        DropSampleLabels("ff.compare.");
        compareView_->ClearChildren();
    }
    UpdateCompareBar();
}

void FontFinderWindow::BuildCompare() {
    DropSampleLabels("ff.compare.");
    compareView_->ClearChildren();
    if (!comparing_ || compare_.empty()) return;

    // The grid's room, shared out among the columns, with a little to spare
    // for their borders.
    const float room = GridRoom() - 8.0f;
    const float count = static_cast<float>(compare_.size());
    const float width = std::max(kCompareMinWidth, std::floor((room - kGap * (count - 1.0f)) / count));
    const float inner = width - 32.0f;
    const float sampleSize = static_cast<float>(std::min(settings_.sampleSize, 48));
    const float smallSize = FontSizeOf(ThemeTextRole::Small);

    for (const std::string& fid : compare_) {
        const FontFamilyEntry* family = FindFamily(fid);
        if (!family) continue;
        const std::string id = "ff.compare." + fid;
        auto column = Column(id, 8);
        column->size.width = CSSLayout::Dimension::Px(width);
        column->SetPadding(14, 16, 16, 16);
        column->SetBackgroundColor(Roles().panel);
        column->SetBorders(1.0f, Roles().line, 14.0f);

        auto top = Row(id + ".top", 28, 8);
        auto name = Line(id + ".name", family->name, FontSizeOf(ThemeTextRole::Body), LabelVariant::Heading,
                         FontWeight::Bold);
        name->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
        top->AddChild(name);
        auto remove = CreateButton(id + ".remove", 0, 0, 26, 26, "");
        remove->SetIcon(Icon("notification-close.svg"));
        remove->SetIconPosition(ButtonIconPosition::Center);
        remove->SetIconSize(12, 12);
        remove->SetUseIconAsMask(true);
        remove->SetTooltip(Tr("Take it out of the comparison"));
        remove->SetThemeVariant(ButtonVariant::Standard);
        remove->SetFollowTheme(true);
        remove->onClick = [this, fid]() { ToggleCompare(fid); };
        top->AddChild(remove);
        column->AddChild(top);

        std::string subtitle = family->categories.empty() ? std::string() : CategoryLabel(family->categories.front());
        subtitle += (subtitle.empty() ? "" : "  ·  ") +
                    (family->variable ? Tr("Variable")
                                      : TrN("{n} style", "{n} styles", static_cast<long long>(family->files.size())));
        column->AddChild(Line(id + ".subtitle", subtitle, smallSize, LabelVariant::Muted));

        if (CanDraw(*family)) {
            const std::string text = settings_.sampleText.empty() ? ComparisonText() : settings_.sampleText;
            int n = 0;
            auto add = [&](FontWeight weight, bool italic, const std::string& caption) {
                const std::string sid = id + ".sample." + std::to_string(n++);
                column->AddChild(Line(sid + ".caption", caption, smallSize, LabelVariant::Faint));
                auto label = FontLine(sid, text, family->name, sampleSize, weight, italic);
                label->SetWrap(TextWrap::WrapWord);
                label->size.width = CSSLayout::Dimension::Px(inner);
                label->size.height = CSSLayout::Dimension::Auto();
                sampleLabels_.push_back(label.get());
                sampleIds_.push_back(family->id);
                column->AddChild(label);
            };
            for (const auto& [weight, caption] : SampleWeights(*family)) add(weight, false, caption);
            if (family->HasItalic()) add(FontWeight::Normal, true, Tr("Italic"));
            auto alphabet = FontLine(id + ".alphabet",
                                     "ABCDEFGHIJKLM NOPQRSTUVWXYZ abcdefghijklm nopqrstuvwxyz 0123456789 &?!@",
                                     family->name, 18);
            alphabet->SetWrap(TextWrap::WrapWord);
            alphabet->size.width = CSSLayout::Dimension::Px(inner);
            alphabet->size.height = CSSLayout::Dimension::Auto();
            column->AddChild(alphabet);
        } else {
            column->AddChild(BuildSample(*family, id + ".preview", inner, 28.0f));
            column->AddChild(Wrapped(id + ".trying", Tr("Downloading the font to show your text in it."), smallSize,
                                     LabelVariant::Muted));
            RequestPreview(*family);
            TryFamily(*family);
        }

        auto open = Pill(id + ".open", Tr("Open its page"), false, 120);
        open->onClick = [this, fid]() { Select(fid); };
        auto openRow = Row(id + ".openrow", kControlHeight);
        openRow->AddChild(open);
        column->AddChild(openRow);
        compareView_->AddChild(column);
    }
    if (compare_.size() == 1) {
        auto hint = Wrapped("ff.compare.hint",
                            Tr("Add another family with Compare on its page, or from Goes well with."),
                            FontSizeOf(ThemeTextRole::Body), LabelVariant::Muted);
        hint->size.width = CSSLayout::Dimension::Px(kCompareMinWidth);
        compareView_->AddChild(hint);
    }
    compareView_->InvalidateLayout();
}

void FontFinderWindow::DropSampleLabels(const std::string& prefix) {
    for (size_t i = 0; i < sampleLabels_.size();) {
        if (sampleLabels_[i]->GetIdentifier().rfind(prefix, 0) == 0) {
            sampleLabels_.erase(sampleLabels_.begin() + static_cast<long>(i));
            sampleIds_.erase(sampleIds_.begin() + static_cast<long>(i));
        } else {
            ++i;
        }
    }
}

} // namespace FontFinder
