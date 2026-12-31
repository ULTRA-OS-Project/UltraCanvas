// Apps/UltraAlbum/ui/UltraAlbumWindow.cpp
// See UltraAlbumWindow.h.
// Version: 0.3.1 - the scrollbars the person chose (TakeHostShape)
// Version: 0.3.0
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraAlbumWindow.h"

#include "DataFormats/UltraCanvasJSON.h"
#include "UltraCanvasDataFolder.h"
#include "UltraCanvasDebug.h"
#include "UltraCanvasDiskCache.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cmath>
#include <ctime>
#include <filesystem>
#include <system_error>
#include <utility>

#ifndef ULTRAALBUM_VERSION
#error "ULTRAALBUM_VERSION must come from Docs/UltraAlbum/CHANGELOG.md via CMake"
#endif

namespace fs = std::filesystem;
using namespace UltraCanvas;

namespace UltraAlbum {

namespace {

constexpr float kSidePadding   = 16.0f;
constexpr float kButtonHeight  = 44.0f;    // a finger's
constexpr float kActionHeight = 58;      // an icon and its name
constexpr float kSwitchHeight  = 44.0f;
constexpr float kSwitchWidth   = 420.0f;   // at most: on a tablet it does not run from edge to edge
constexpr float kMessageWidth  = 320.0f;
constexpr int   kPhoneWidth    = 600;      // below this a window is a phone's
constexpr int   kPhoneTile     = 105;      // four columns on most phones held upright
constexpr int   kTabletTile    = 150;

const Color kBlue(42, 91, 215);            // the design's accent
const Color kBlueOnDark(120, 160, 255);

int64_t Now() { return static_cast<int64_t>(std::time(nullptr)); }

// Its size is the theme's for its role: see ApplyLook.
std::shared_ptr<UltraCanvasLabel> MakeLabel(const std::string& id, LabelVariant variant,
                                            FontWeight weight = FontWeight::Normal, bool wrap = false) {
    auto label = CreateLabel(id, 0, 0, 0, 20, "");
    label->SetFontWeight(weight);
    label->SetThemeVariant(variant);
    label->SetFollowTheme(true);
    if (wrap) label->SetWrap(TextWrap::WrapWord);
    label->size.height = CSSLayout::Dimension::Auto();
    label->layoutItem.SetFlexShrink(0);
    return label;
}

// As wide as its text, round ends, a finger's height.
std::shared_ptr<UltraCanvasButton> MakePill(const std::string& id, const std::string& text, ButtonVariant variant) {
    auto button = CreateButton(id, 0, 0, 80, kButtonHeight, text);
    button->size.width = CSSLayout::Dimension::Auto();
    button->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    ButtonStyle style = button->GetStyle();
    style.cornerRadius = kButtonHeight / 2.0f;
    style.borderWidth = 0.0f;
    button->SetStyle(style);
    button->SetPadding(0, 18, 0, 18);
    button->SetThemeVariant(variant);
    button->SetFollowTheme(true);
    return button;
}

// An icon over its name, as phones show what can be done with a selection.
std::shared_ptr<UltraCanvasButton> MakeAction(const std::string& id, const std::string& text, const char* icon) {
    auto button = CreateButton(id, 0, 0, 80, kActionHeight, text);
    button->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    button->SetIconPosition(ButtonIconPosition::Top);
    button->SetIcon(NormalizePath(GetResourcesDir() + "media/icons/" + icon));
    button->SetIconSize(22, 22);
    ButtonStyle style = button->GetStyle();
    style.useIconAsMask = true;   // in the text's colour, light or dark
    style.borderWidth = 0.0f;
    style.cornerRadius = 12.0f;
    button->SetStyle(style);
    button->SetThemeVariant(ButtonVariant::Ghost);
    button->SetFollowTheme(true);
    return button;
}

std::string WindowTitle() { return std::string("UltraAlbum ") + ULTRAALBUM_VERSION; }

bool SamePhotos(const std::vector<PhotoLibraryItem>& a, const std::vector<PhotoLibraryItem>& b) {
    return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](const PhotoLibraryItem& x, const PhotoLibraryItem& y) {
        return x.id == y.id && x.modifiedAt == y.modifiedAt && x.takenAt == y.takenAt && x.favourite == y.favourite &&
               x.fileSize == y.fileSize && x.durationMs == y.durationMs;
    });
}

} // namespace

// ===== THE LOOK =====

UltraCanvasTheme ThemeFor(const HostAppearance& host) {
    UltraCanvasTheme theme = host.dark ? UltraCanvasTheme::Dark() : UltraCanvasTheme::Light();
    ThemeRoles& r = theme.roles;
    if (host.dark) {
        theme.name = "UltraAlbum dark";
        r.ground = Color(16, 17, 20);
        r.panel = Color(16, 17, 20);
        r.well = Color(34, 36, 42);
        r.raised = Color(34, 36, 42);
        r.hover = Color(46, 49, 57);
        r.pressed = Color(58, 62, 72);
        r.line = Color(46, 49, 57);
        r.ink = Color(240, 241, 244);
        r.inkMuted = Color(166, 170, 180);
        r.accent = kBlueOnDark;
        r.accentHover = Color(150, 182, 255);
        r.onAccent = Color(12, 20, 44);
    } else {
        theme.name = "UltraAlbum light";
        r.ground = Color(255, 255, 255);
        r.panel = Color(255, 255, 255);
        r.well = Color(241, 242, 245);
        r.raised = Color(241, 242, 245);
        r.hover = Color(232, 234, 239);
        r.pressed = Color(220, 223, 230);
        r.line = Color(227, 227, 232);
        r.ink = Color(23, 23, 28);
        r.inkMuted = Color(94, 94, 104);
        r.accent = kBlue;
        r.accentHover = Color(30, 70, 173);
        r.onAccent = Color(255, 255, 255);
    }
    r.focus = r.accent;
    theme.TakeHostFonts(host);
    theme.TakeHostShape(host);
    return theme;
}

// ===== SETTINGS =====

std::string AlbumSettings::DefaultFolder() {
    const fs::path root = UltraCanvasDataFolderRoot();
    return root.empty() ? std::string() : PathToUtf8(root / "UltraAlbum");
}

AlbumSettings AlbumSettings::Load(const std::string& folder) {
    AlbumSettings settings;
    if (folder.empty()) return settings;
    const fs::path file = PathFromUtf8(folder) / "settings.json";
    std::error_code ec;
    if (!fs::exists(file, ec)) return settings;
    const JSONValue root = JSON::ParseFile(PathToUtf8(file));
    if (!root.IsObject()) return settings;
    const std::string group = root.Get("group").GetString();
    if (group == "years") settings.grouping = Grouping::Years;
    if (group == "months") settings.grouping = Grouping::Months;
    settings.tileWidth = std::clamp(static_cast<int>(root.Get("tileWidth").GetNumber()), 0, 2000);
    return settings;
}

bool AlbumSettings::Save(const std::string& folder) const {
    if (folder.empty()) return false;
    std::error_code ec;
    fs::create_directories(PathFromUtf8(folder), ec);
    JSONValue root = JSONValue::MakeObject();
    root.Set("group", grouping == Grouping::Years ? "years" : grouping == Grouping::Months ? "months" : "days");
    root.Set("tileWidth", tileWidth);
    JSONSerializeOptions options;
    options.pretty = true;
    return JSON::SerializeToFile(PathToUtf8(PathFromUtf8(folder) / "settings.json"), root, options);
}

// ===== THE WINDOW =====

UltraAlbumWindow::UltraAlbumWindow(UltraCanvasApplication& app, const std::vector<std::string>& folders)
    : app_(app), settingsFolder_(AlbumSettings::DefaultFolder()) {
    PhotoLibraryOptions options;
    options.folders = folders;
    library_ = UltraCanvasPhotoLibrary::Open(options);
}

UltraAlbumWindow::~UltraAlbumWindow() {
    *alive_ = false;
    if (themeHandler_) UltraCanvasTheme::RemoveChangeHandler(themeHandler_);
    if (album_) album_->onThumbnailNeeded = nullptr;
    viewer_.Close();
}

void UltraAlbumWindow::UseLibrary(std::unique_ptr<UltraCanvasPhotoLibrary> library, std::string thumbnailFolder,
                                  std::string settingsFolder) {
    library_ = std::move(library);
    thumbnailFolder_ = std::move(thumbnailFolder);
    settingsFolder_ = std::move(settingsFolder);
}

bool UltraAlbumWindow::Create() {
    settings_ = AlbumSettings::Load(settingsFolder_);
    thumbnails_ = std::make_unique<ThumbnailStore>(*library_, thumbnailFolder_);
    thumbnails_->onReady = [this](const std::string& id, const std::string& path, int side) {
        const auto found = indexOf_.find(id);
        if (found != indexOf_.end()) album_->SetItemThumbnail(found->second, path, side);
        if (thumbnails_->Waiting() == 0)
            debugOutput << "UltraAlbum: thumbnails made, " << thumbnails_->Failed() << " failed" << std::endl;
    };

    WindowConfig config;
    config.title = WindowTitle();
    config.width = 420;      // a phone's shape; a phone gives its own size
    config.height = 860;
    config.minWidth = 320;
    config.minHeight = 420;
    config.backgroundColor = UltraCanvasTheme::Current().roles.ground;
    window_ = CreateWindow(config);
    if (!window_) return false;
    for (const PhotoLibraryAction action :
         {PhotoLibraryAction::Share, PhotoLibraryAction::Favourite, PhotoLibraryAction::Trash})
        canSelect_ = canSelect_ || library_->CanPerform(action);
    window_->layout.SetFlexColumn().SetFlexGap(0).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);

    BuildHeader();
    BuildAlbum();
    BuildMessage();
    BuildActions();
    ApplyLook();
    themeHandler_ = UltraCanvasTheme::AddChangeHandler([this](const UltraCanvasTheme&) { ApplyLook(); });

    window_->onWindowResize = [this](int width, int) { LayoutColumns(width); };
    LayoutColumns(window_->GetConfig().width);
    // Back from the system's settings or its picker, or another day.
    window_->onWindowFocus = [this]() {
        thumbnails_->PauseFill(false);
        Refresh();
    };
    window_->onWindowBlur = [this]() { thumbnails_->PauseFill(true); };
    window_->onWindowClosing = [this]() {
        // Android's back key asks the window to close: selecting ends first.
        if (album_->IsSelecting()) {
            album_->EndSelecting();
            return false;
        }
        app_.RequestExit();
        return true;
    };

    library_->onChanged = [this]() {
        thumbnails_->ForgetFailures();
        if (CanReadPhotos(access_)) LoadPhotos();
    };
    ShowPage(Page::Loading);
    Refresh();
    return true;
}

void UltraAlbumWindow::Show() {
    if (window_) window_->Show();
}

void UltraAlbumWindow::Present() {
    if (!window_) return;
    if (window_->IsMinimized()) window_->Restore();
    window_->RaiseAndFocus();
}

void UltraAlbumWindow::BuildHeader() {
    header_ = CreateContainer("ua-header", 0, 0, 0, 0);
    header_->layout.SetFlexColumn().SetFlexGap(12).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    header_->SetPadding(14, kSidePadding, 12, kSidePadding);
    header_->size.height = CSSLayout::Dimension::Auto();
    header_->layoutItem.SetFlexShrink(0);

    titleRow_ = CreateContainer("ua-title-row", 0, 0, 0, 0);
    titleRow_->layout.SetFlexRow().SetFlexGap(12).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    titleRow_->size.height = CSSLayout::Dimension::Auto();
    titleRow_->layoutItem.SetFlexShrink(0);

    auto texts = CreateContainer("ua-title-texts", 0, 0, 0, 0);
    texts->layout.SetFlexColumn().SetFlexGap(2).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    texts->size.height = CSSLayout::Dimension::Auto();
    texts->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    title_ = MakeLabel("ua-title", LabelVariant::Heading, FontWeight::Bold);
    count_ = MakeLabel("ua-count", LabelVariant::Muted);
    texts->AddChild(title_);
    texts->AddChild(count_);
    titleRow_->AddChild(texts);

    select_ = MakePill("ua-select", Tr("Select"), ButtonVariant::Standard);
    select_->onClick = [this]() {
        if (album_->IsSelecting()) album_->EndSelecting();
        else album_->BeginSelecting();
    };
    titleRow_->AddChild(select_);
    header_->AddChild(titleRow_);

    groupingSwitch_ = CreateSegmentedControl("ua-grouping", 0, 0, 0, kSwitchHeight);
    groupingSwitch_->AddSegment(Tr("Years"));
    groupingSwitch_->AddSegment(Tr("Months"));
    groupingSwitch_->AddSegment(Tr("Days"));
    groupingSwitch_->SetSelectedIndex(static_cast<int>(settings_.grouping));
    groupingSwitch_->layoutItem.SetFlexShrink(0);
    CSSLayout::BoxConstraints limits = groupingSwitch_->boxConstraints.value_or(CSSLayout::BoxConstraints{});
    limits.maxWidth = CSSLayout::Dimension::Px(kSwitchWidth);
    groupingSwitch_->boxConstraints = limits;
    groupingSwitch_->onSegmentSelected = [this](int index) {
        if (index >= 0 && index <= 2) SetGrouping(static_cast<Grouping>(index));
    };
    header_->AddChild(groupingSwitch_);
    window_->AddChild(header_);

    // Under the header: what is shown is not everything, or a photo that
    // could not be opened.
    notice_ = CreateContainer("ua-notice", 0, 0, 0, 0);
    notice_->layout.SetFlexRow().SetFlexGap(12).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    notice_->SetPadding(8, kSidePadding, 8, kSidePadding);
    notice_->size.height = CSSLayout::Dimension::Auto();
    notice_->layoutItem.SetFlexShrink(0);
    noticeText_ = MakeLabel("ua-notice-text", LabelVariant::Body, FontWeight::Normal, true);
    noticeText_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    noticeButton_ = MakePill("ua-notice-button", "", ButtonVariant::Primary);
    noticeButton_->onClick = [this]() { AskForAccess(); };
    notice_->AddChild(noticeText_);
    notice_->AddChild(noticeButton_);
    notice_->SetVisible(false);
    window_->AddChild(notice_);
}

void UltraAlbumWindow::BuildAlbum() {
    album_ = std::make_shared<UltraCanvasAlbum>("ua-library", 0, 0, 0, 0);
    album_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    AlbumConfig config;
    config.layout = AlbumLayout::UniformGrid;
    config.targetImageWidth = config.targetImageHeight = 100;   // square
    config.gap = 2;
    config.outerPadding = 0;
    config.captionPlacement = AlbumCaptionPlacement::Hidden;
    config.actionDisplay = AlbumActionDisplay::Hidden;
    config.cornerRadius = 0;
    config.showBorder = false;
    config.hoverScrim = false;
    config.videoPosterFrames = false;
    config.sectionInset = static_cast<int>(kSidePadding);
    config.pinchItemsPerRow = true;
    config.pinchMinItemsPerRow = 1;
    config.wholeAtOnePerRow = true;
    config.holdToSelect = canSelect_;
    config.decodeInBackground = true;
    config.fastScrollHandle = true;
    album_->SetConfig(config);

    album_->onThumbnailNeeded = [this](size_t index) {
        // From inside the paint: noted, and asked for once it is over.
        WantThumbnail(index, ThumbnailStore::kSide);
    };
    album_->onSharperThumbnailNeeded = [this](size_t index, int drawn) {
        const int side = ThumbnailStore::SideFor(drawn);
        const AlbumItem* item = album_->GetItem(index);
        if (item && side > item->thumbnailSide) WantThumbnail(index, side);
    };
    album_->fastScrollLabel = [this](size_t index) {
        if (index >= photos_.size()) return std::string();
        return settings_.grouping == Grouping::Years ? GroupTitle(photos_[index].takenAt, Grouping::Years, now_)
                                                     : MonthTitle(photos_[index].takenAt);
    };
    album_->onItemClicked = [this](size_t index) { if (!album_->IsSelecting()) OpenPhoto(index); };
    album_->onSelectionChanged = [this](const std::vector<size_t>&) {
        UpdateHeader();
        UpdateActions();
    };
    album_->onSelectingChanged = [this](bool selecting) {
        UpdateHeader();
        UpdateActions();
        if (!selecting && std::exchange(reloadWhenDone_, false)) LoadPhotos();
    };
    album_->onItemsPerRowPinched = [this](int columns) {
        settings_.tileWidth = std::max(1, static_cast<int>(album_->GetWidth()) / std::max(1, columns));
        SaveSettings();
    };
    window_->AddChild(album_);
}

void UltraAlbumWindow::BuildMessage() {
    message_ = CreateContainer("ua-message", 0, 0, 0, 0);
    message_->layout.SetFlexColumn().SetFlexGap(14).SetFlexAlignItems(CSSLayout::AlignItems::Center)
                    .SetFlexJustifyContent(CSSLayout::JustifyContent::Center);
    message_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    message_->SetPadding(kSidePadding, kSidePadding, 80, kSidePadding);
    messageTitle_ = MakeLabel("ua-message-title", LabelVariant::Heading, FontWeight::Bold, true);
    messageText_ = MakeLabel("ua-message-text", LabelVariant::Muted, FontWeight::Normal, true);
    for (const auto& label : {messageTitle_, messageText_}) {
        label->size.width = CSSLayout::Dimension::Px(kMessageWidth);
        label->SetAlignment(TextAlignment::Center);
        message_->AddChild(label);
    }
    messageButton_ = MakePill("ua-message-button", "", ButtonVariant::Primary);
    messageButton_->onClick = [this]() { PressMessageButton(); };
    message_->AddChild(messageButton_);
    window_->AddChild(message_);
}

// ===== WHAT CAN BE DONE WITH THE SELECTED =====

void UltraAlbumWindow::BuildActions() {
    actions_ = CreateContainer("ua-actions", 0, 0, 0, 0);
    actions_->layout.SetFlexRow().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    actions_->SetPadding(6, kSidePadding, 8, kSidePadding);
    actions_->size.height = CSSLayout::Dimension::Auto();
    actions_->layoutItem.SetFlexShrink(0);
    share_ = MakeAction("ua-share", Tr("Share"), "share.svg");
    favourite_ = MakeAction("ua-favourite", Tr("Favourite"), "rating-heart-on.svg");
    delete_ = MakeAction("ua-delete", Tr("Delete"), "delete.svg");
    share_->onClick = [this]() { PerformOnSelected(PhotoLibraryAction::Share); };
    favourite_->onClick = [this]() {
        PerformOnSelected(unfavourite_ ? PhotoLibraryAction::Unfavourite : PhotoLibraryAction::Favourite);
    };
    delete_->onClick = [this]() { PerformOnSelected(PhotoLibraryAction::Trash); };
    share_->SetVisible(library_->CanPerform(PhotoLibraryAction::Share));
    favourite_->SetVisible(library_->CanPerform(PhotoLibraryAction::Favourite));
    delete_->SetVisible(library_->CanPerform(PhotoLibraryAction::Trash));
    for (const auto& button : {share_, favourite_, delete_}) actions_->AddChild(button);
    actions_->SetVisible(false);
    window_->AddChild(actions_);
}

void UltraAlbumWindow::UpdateActions() {
    if (!actions_) return;
    const std::vector<size_t>& selected = album_->GetSelectedIndices();
    unfavourite_ = !selected.empty() && std::all_of(selected.begin(), selected.end(), [this](size_t i) {
        return i < photos_.size() && photos_[i].favourite;
    });
    favourite_->SetText(unfavourite_ ? Tr("Unfavourite") : Tr("Favourite"));
    for (const auto& button : {share_, favourite_, delete_}) button->SetDisabled(selected.empty());
    actions_->SetVisible(album_->IsSelecting());
    if (window_) window_->RequestRedraw();
}

void UltraAlbumWindow::PerformOnSelected(PhotoLibraryAction action) {
    std::vector<PhotoLibraryItem> items;
    for (const size_t index : album_->GetSelectedIndices())
        if (index < photos_.size()) items.push_back(photos_[index]);
    if (items.empty()) return;
    UpdateNotice();
    library_->Perform(action, items, [this, action](PhotoLibraryResult result) {
        switch (result) {
            case PhotoLibraryResult::Done:
                // Read again even where the system says nothing of the change.
                if (action != PhotoLibraryAction::Share) reloadWhenDone_ = true;
                album_->EndSelecting();
                break;
            case PhotoLibraryResult::Cancelled:
                break;   // still selected, to try something else
            case PhotoLibraryResult::TooMany: {
                const auto most = static_cast<long long>(MostPhotoLibraryItems(action));
                ShowNotice(TrN("Select at most 1 photo at a time.", "Select at most {n} photos at a time.", most), "");
                break;
            }
            case PhotoLibraryResult::Failed:
                ShowNotice(Tr("That did not work for the selected photos."), "");
                break;
        }
    });
}

// ===== ACCESS =====

void UltraAlbumWindow::Refresh() {
    const PhotoLibraryAccess before = access_;
    access_ = library_->GetAccess();
    const int64_t earlier = std::exchange(now_, Now());
    switch (access_) {
        case PhotoLibraryAccess::Full:
        case PhotoLibraryAccess::Limited:
            // The chosen photos may be others now; everything else is told
            // by onChanged.
            if (access_ != before || listing_ == 0 || access_ == PhotoLibraryAccess::Limited) LoadPhotos();
            else if (listed_ && GroupTitle(earlier, Grouping::Days, now_) != GroupTitle(now_, Grouping::Days, now_))
                SetGrouping(settings_.grouping);   // midnight passed: "Today" is another day
            break;
        case PhotoLibraryAccess::NotAsked:    ShowPage(Page::Ask); break;
        case PhotoLibraryAccess::Denied:      ShowPage(Page::Denied); break;
        case PhotoLibraryAccess::Blocked:     ShowPage(Page::Blocked); break;
        case PhotoLibraryAccess::Unavailable: ShowPage(Page::Unavailable); break;
    }
}

void UltraAlbumWindow::AskForAccess() {
    // Limited stays Limited while the user picks other photos, so the photos
    // are read again whatever the answer.
    library_->RequestAccess([this](PhotoLibraryAccess) { Refresh(); });
}

void UltraAlbumWindow::PressMessageButton() {
    if (page_ == Page::Blocked) library_->OpenAccessSettings();
    else AskForAccess();
}

void UltraAlbumWindow::ShowPage(Page page) {
    page_ = page;
    std::string title, text, button;
    switch (page) {
        case Page::Photos:
            break;
        case Page::Loading:
            title = Tr("Reading your photos");
            break;
        case Page::Ask:
            title = Tr("See your photos here");
            text = Tr("UltraAlbum shows the photos and videos on this device. They stay on it: nothing is uploaded.");
            button = Tr("Allow access");
            break;
        case Page::Denied:
            title = Tr("No access to your photos");
            text = Tr("UltraAlbum may not read the photos and videos on this device, so there is nothing to show.");
            button = Tr("Ask again");
            break;
        case Page::Blocked:
            title = Tr("No access to your photos");
            text = Tr("Allow photos and videos under Permissions in the settings for UltraAlbum.");
            button = Tr("Open settings");
            break;
        case Page::Unavailable:
            title = Tr("No photos here");
            text = Tr("UltraAlbum cannot read the photos of this device yet.");
            break;
        case Page::Empty:
            title = Tr("No photos yet");
            text = access_ == PhotoLibraryAccess::Limited ? Tr("You have not chosen any photos for UltraAlbum.")
                                                          : Tr("The photos and videos you take appear here.");
            if (access_ == PhotoLibraryAccess::Limited) button = Tr("Choose photos");
            break;
    }
    const bool photos = page == Page::Photos;
    album_->SetVisible(photos);
    message_->SetVisible(!photos);
    messageTitle_->SetText(title);
    messageText_->SetText(text);
    messageText_->SetVisible(!text.empty());
    messageButton_->SetText(button);
    messageButton_->SetVisible(!button.empty());
    groupingSwitch_->SetVisible(photos);
    UpdateNotice();
    UpdateHeader();
#if defined(__ANDROID__)
    // Once the page is laid out.
    app_.StartTimer(500, false, [this, alive = alive_](TimerId) { if (*alive) LogTestPlaces(); });
#endif
}

void UltraAlbumWindow::LogTestPlaces() {
    static const char* const kPages[] = {"photos", "loading", "ask", "denied", "blocked", "unavailable", "empty"};
    debugOutput << "UltraAlbum: page " << kPages[static_cast<int>(page_)]
                << (access_ == PhotoLibraryAccess::Limited ? " limited" : "") << std::endl;
    const auto place = [](const char* id, UltraCanvasUIElement* element) {
        const Rect2Df b = element->GetBoundsInWindow();
        debugOutput << "UltraAlbum: " << id << " at " << static_cast<int>(b.x) << "," << static_cast<int>(b.y) << " "
                    << static_cast<int>(b.width) << "x" << static_cast<int>(b.height) << std::endl;
    };
    if (messageButton_->IsVisible()) place("ua-message-button", messageButton_.get());
    if (page_ == Page::Photos) place("ua-library", album_.get());
}

void UltraAlbumWindow::ShowNotice(const std::string& text, const std::string& button) {
    noticeText_->SetText(text);
    noticeButton_->SetText(button);
    noticeButton_->SetVisible(!button.empty());
    notice_->SetVisible(!text.empty());
    if (window_) window_->RequestRedraw();
}

void UltraAlbumWindow::UpdateNotice() {
    if (page_ == Page::Photos && access_ == PhotoLibraryAccess::Limited)
        ShowNotice(Tr("Only the photos you chose are shown."), Tr("Choose more"));
    else ShowNotice("", "");
}

// ===== THE PHOTOS =====

void UltraAlbumWindow::LoadPhotos() {
    if (album_->IsSelecting()) {
        // Not under the finger that is selecting.
        reloadWhenDone_ = true;
        return;
    }
    if (!listed_) ShowPage(Page::Loading);
    const int listing = ++listing_;
    library_->ListItems([this, listing](std::vector<PhotoLibraryItem> photos) {
        if (listing != listing_) return;   // a later one is on its way
        ShowPhotos(std::move(photos));
    });
}

std::string UltraAlbumWindow::SectionOf(const PhotoLibraryItem& photo) {
    // Every zone's days begin on a quarter of an hour, so photos of one
    // quarter share their header, and a burst or a day out asks once a
    // quarter instead of once a photo.
    const int64_t quarter = photo.takenAt / 900;
    if (quarter != groupQuarter_ || groupTitle_.empty()) {
        groupQuarter_ = quarter;
        groupTitle_ = GroupTitle(photo.takenAt, settings_.grouping, now_);
    }
    return groupTitle_;
}

void UltraAlbumWindow::ShowPhotos(std::vector<PhotoLibraryItem> photos) {
    if (album_->IsSelecting()) {
        reloadWhenDone_ = true;
        return;
    }
    now_ = Now();
    const bool first = !std::exchange(listed_, true);
    if (first || !SamePhotos(photos, photos_)) {
        photos_ = std::move(photos);
        indexOf_.clear();
        indexOf_.reserve(photos_.size());
        groupTitle_.clear();
        std::vector<AlbumItem> items;
        items.reserve(photos_.size());
        for (size_t i = 0; i < photos_.size(); ++i) {
            const PhotoLibraryItem& photo = photos_[i];
            AlbumItem item;
            item.id = photo.id;
            item.title = photo.name;
            item.thumbnailPath = thumbnails_->Find(photo);
            item.thumbnailSide = ThumbnailStore::kSide;
            item.mediaType = photo.isVideo ? AlbumMediaType::Video : AlbumMediaType::Photo;
            if (photo.isVideo && photo.durationMs > 0) item.badgeText = LengthText(photo.durationMs);
            item.favourite = photo.favourite;
            item.aspectRatio = photo.width > 0 && photo.height > 0 ? static_cast<double>(photo.width) / photo.height : 1.0;
            item.section = SectionOf(photo);
            items.push_back(std::move(item));
            indexOf_[photo.id] = i;
        }
        album_->SetItems(items);
        thumbnails_->Fill(photos_);
    }
    debugOutput << "UltraAlbum: " << photos_.size() << " photos and videos" << std::endl;
    ShowPage(photos_.empty() ? Page::Empty : Page::Photos);
}

void UltraAlbumWindow::SetGrouping(Grouping grouping) {
    const bool changed = grouping != settings_.grouping;
    settings_.grouping = grouping;
    groupTitle_.clear();
    album_->SetItemSections([this](const AlbumItem& item) {
        const auto found = indexOf_.find(item.id);
        return AlbumSection{found == indexOf_.end() ? std::string() : SectionOf(photos_[found->second]), ""};
    });
    if (changed) SaveSettings();
}

void UltraAlbumWindow::LayoutColumns(int width) {
    if (width <= 0 || !album_) return;
    const bool phone = width < kPhoneWidth;
    AlbumConfig config = album_->GetConfig();
    config.pinchMaxItemsPerRow = phone ? 7 : std::max(7, width / 75);
    const int tile = settings_.tileWidth > 0 ? settings_.tileWidth : phone ? kPhoneTile : kTabletTile;
    config.itemsPerRow = std::clamp(static_cast<int>(std::lround(static_cast<double>(width) / tile)),
                                    config.pinchMinItemsPerRow, config.pinchMaxItemsPerRow);
    const AlbumConfig& now = album_->GetConfig();
    if (config.itemsPerRow == now.itemsPerRow && config.pinchMaxItemsPerRow == now.pinchMaxItemsPerRow)
        return;
    album_->SetConfig(config);
}

void UltraAlbumWindow::UpdateHeader() {
    const bool selecting = album_ && album_->IsSelecting();
    if (selecting) {
        const auto count = static_cast<long long>(album_->GetSelectedIndices().size());
        title_->SetText(TrN("1 selected", "{n} selected", count));
    } else {
        title_->SetText(Tr("Library"));
    }
    std::string count;
    if (page_ == Page::Photos) {
        const auto videos = static_cast<long long>(
            std::count_if(photos_.begin(), photos_.end(), [](const PhotoLibraryItem& p) { return p.isVideo; }));
        const long long photos = static_cast<long long>(photos_.size()) - videos;
        if (photos > 0) count = TrN("1 photo", "{n} photos", photos);
        if (videos > 0) count += (count.empty() ? "" : ", ") + TrN("1 video", "{n} videos", videos);
    }
    count_->SetText(count);
    count_->SetVisible(!count.empty());
    select_->SetText(selecting ? Tr("Done") : Tr("Select"));
    select_->SetVisible(page_ == Page::Photos && canSelect_);
    if (window_) window_->RequestRedraw();
}

void UltraAlbumWindow::WantThumbnail(size_t index, int side) {
    wanted_.emplace_back(index, side);
    if (std::exchange(wantedPosted_, true)) return;
    app_.PostToUIThread([this, alive = alive_]() { if (*alive) AskForThumbnails(); });
}

void UltraAlbumWindow::AskForThumbnails() {
    wantedPosted_ = false;
    std::vector<ThumbnailStore::Wanted> items;
    items.reserve(wanted_.size());
    for (const auto& [index, side] : wanted_) {
        if (index >= photos_.size()) continue;
        // A sharper one made earlier. The grid's own size is only asked for
        // when its file is not there, or not to be read, so it is made.
        const std::string made = side > ThumbnailStore::kSide ? thumbnails_->Find(photos_[index], side) : std::string();
        std::error_code ec;
        if (!made.empty() && fs::is_regular_file(PathFromUtf8(made), ec)) album_->SetItemThumbnail(index, made, side);
        else items.push_back({photos_[index], side});
    }
    wanted_.clear();
    thumbnails_->Want(items);
}

void UltraAlbumWindow::OpenPhoto(size_t index) {
    if (index >= photos_.size()) return;
    UpdateNotice();
    // Where the system gives no path to a photo it is copied here.
    const std::string opened = DiskCache::Directory("ultraalbum-opened");
    // The library as it is now: the viewer walks it in this order, whatever
    // the gallery does meanwhile.
    auto shown = std::make_shared<const std::vector<PhotoLibraryItem>>(photos_);
    library_->RequestFile(photos_[index], opened, [this, shown, index, opened](std::string path) {
        MediaViewerWindowOptions options;
        options.fileCount = shown->size();
        options.fileIndex = index;
        options.requestFile = [this, shown, opened](size_t i, std::function<void(const std::string&)> ready) {
            library_->RequestFile((*shown)[i], opened, [ready = std::move(ready)](std::string file) { ready(file); });
        };
        // A tablet has no other way back on the screen either.
#ifdef __ANDROID__
        options.phoneLayout = true;
#else
        options.phoneLayout = window_->GetWidth() < kPhoneWidth;
#endif
        // The day, and under it the time and the album it is in.
        options.caption = [shown](size_t i) {
            const PhotoLibraryItem& photo = (*shown)[i];
            UltraCanvasMediaViewer::Caption caption{GroupTitle(photo.takenAt, Grouping::Days, Now()),
                                                    UltraLocalisation::FormatTime(static_cast<std::time_t>(photo.takenAt))};
            if (!photo.album.empty()) caption.detail += " \xC2\xB7 " + photo.album;
            return caption;
        };
        if (path.empty() || !viewer_.Show(path, window_.get(), options)) {
            ShowNotice(Tr("This photo cannot be opened. Its file may be gone."), "");
            return;
        }
        debugOutput << "UltraAlbum: opened " << path << std::endl;
        // For scripts/android-emulator-ultraalbum.sh, beside the title.
        UltraCanvasMediaViewer* viewer = viewer_.GetViewer();
        viewer->onCurrentFileChanged = [title = viewer->onCurrentFileChanged](const std::string& file) {
            if (title) title(file);
            debugOutput << "UltraAlbum: showing " << file << std::endl;
        };
        UltraCanvasWindowBase* window = viewer->GetWindow();
        window->onWindowClosed = [closed = window->onWindowClosed] {
            if (closed) closed();
            debugOutput << "UltraAlbum: back in the grid" << std::endl;
        };
    });
}

// ===== LOOK AND SETTINGS =====

void UltraAlbumWindow::ApplyLook() {
    const UltraCanvasTheme& theme = UltraCanvasTheme::Current();
    const ThemeRoles& r = theme.roles;
    window_->SetBackgroundColor(r.ground);
    notice_->SetBackgroundColor(r.well);

    AlbumConfig config = AlbumConfig::FromTheme(theme, album_->GetConfig());
    config.backgroundColor = r.ground;
    config.itemBackgroundColor = r.well;
    config.sectionFontSize = static_cast<float>(theme.FontSize(ThemeTextRole::Body));
    album_->SetConfig(config);

    // The theme's sizes, in points, with the phone's own text size in them.
    const std::pair<UltraCanvasLabel*, ThemeTextRole> texts[] = {
        {title_.get(), ThemeTextRole::Title},          {count_.get(), ThemeTextRole::Small},
        {noticeText_.get(), ThemeTextRole::Caption},   {messageTitle_.get(), ThemeTextRole::Heading},
        {messageText_.get(), ThemeTextRole::Caption}};
    for (const auto& [label, role] : texts) label->SetFontSize(static_cast<float>(theme.FontSize(role)));
    const float control = static_cast<float>(theme.FontSize(ThemeTextRole::Caption));
    for (const auto& button : {select_, noticeButton_, messageButton_}) button->SetFontSize(control);
    for (const auto& button : {share_, favourite_, delete_})
        button->SetFontSize(static_cast<float>(theme.FontSize(ThemeTextRole::Small)));
    actions_->SetBackgroundColor(r.ground);

    // The design's switch: a well with the chosen one raised out of it.
    SegmentedControlStyle style = SegmentedControlStyle::FromTheme(theme, groupingSwitch_->GetStyle());
    style.normalColor = r.well;
    style.hoverColor = r.hover;
    style.selectedColor = theme.dark ? r.pressed : r.ground;
    style.normalTextColor = style.hoverTextColor = r.inkMuted;
    style.selectedTextColor = r.ink;
    style.borderColor = r.well;
    style.borderWidth = 3.0;
    style.separatorWidth = 0.0;
    style.cornerRadius = 11.0;
    style.fontSize = control;
    groupingSwitch_->SetStyle(style);
    window_->RequestRedraw();
}

void UltraAlbumWindow::SaveSettings() {
    if (!settings_.Save(settingsFolder_)) debugOutput << "UltraAlbum: the settings were not saved" << std::endl;
}

} // namespace UltraAlbum
