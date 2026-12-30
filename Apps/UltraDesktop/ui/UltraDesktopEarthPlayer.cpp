// Apps/UltraDesktop/ui/UltraDesktopEarthPlayer.cpp
// The picture on the Earth card and what looks back in time under it (UltraDesktopEarthPlayer.h).
// Version: 0.2.0 - the picture in large in UltraViewer (OpenLarge); a hand over it, where the arrows that
//                  move a card looked like a picture to be made larger
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopEarthPlayer.h"
#include "UltraDesktopEarthMovie.h"
#include "UltraDesktopPanelTheme.h"
#include "UltraDesktopWidgetViews.h"   // EarthImage, FormatMoment, FormatDay

#include "UltraCanvasAlert.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasDebug.h"
#include "UltraCanvasConfig.h"         // GetResourcesDir
#include "UltraCanvasDesktopShell.h"   // LaunchProgram
#include "UltraCanvasDiskCache.h"
#include "UltraCanvasFileAssociations.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasImageElement.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasSlider.h"
#include "UltraCanvasUtils.h"          // GetWellKnownUserFolders, NormalizePath
#include "UltraCanvasWindow.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cmath>
#include <utility>

using namespace UltraCanvas;

namespace UltraDesktop {

namespace {

constexpr float kButton = 28;
constexpr float kSliderHeight = 28;
constexpr unsigned int kHideMovieAfterMs = 60 * 1000;   // the line that says the movie is saved
constexpr int kLargePictureBusyMs = 30 * 1000;          // the pointer says it is being fetched, at most so long

void ShowIcon(UltraCanvasButton& button, const char* icon, const std::string& tip) {
    button.SetIcon(NormalizePath(GetResourcesDir() + "media/icons/" + icon));
    button.SetTooltip(tip);
    button.SetAccessibleName(tip);
}

std::shared_ptr<UltraCanvasButton> IconButton(const std::string& id, const char* icon, const std::string& tip) {
    auto button = CreateButton(id, 0, 0, kButton, kButton, std::string());
    button->SetIconSize(16, 16);
    button->SetUseIconAsMask(true);
    button->layoutItem.SetFlexShrink(0.0f);
    ShowIcon(*button, icon, tip);
    return button;
}

std::shared_ptr<UltraCanvasContainer> Row(const std::string& id) {
    auto row = CreateContainer(id, 0, 0, 0, kButton);
    row->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(kButton));
    row->layout.SetFlexRow().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    row->layoutItem.SetFlexShrink(0.0f);
    return row;
}

std::shared_ptr<UltraCanvasLabel> Words(const std::string& id) {
    auto label = CreateLabel(id, 0, 0, 100, kButton, std::string());
    label->SetFontSize(9.0f);
    label->SetMinFontSize(6.5f);
    label->SetPadding(0);
    label->SetWrap(TextWrap::WrapWord);
    label->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    return label;
}

std::string VideosFolder() {
    for (const UserFolderInfo& folder : GetWellKnownUserFolders()) {
        if (folder.kind == UserFolderKind::Videos) return folder.path;
    }
    const std::string home = GetEnvUtf8("HOME");
    return home.empty() ? GetEnvUtf8("USERPROFILE") : home;
}

// "Europe and Africa 2026-12-21 - 2026-12-28.webm": a name every file system takes.
std::string MovieName(const std::string& view, const std::vector<std::string>& times, const std::string& type) {
    const std::string name = EarthNameForFile(EarthViewName(view));
    const std::string first = times.front().substr(0, 10), last = times.back().substr(0, 10);
    return name + " " + first + (last != first ? " - " + last : std::string()) + "." + type;
}

std::string FileNameOf(const std::string& path) { return PathToUtf8(PathFromUtf8(path).filename()); }

} // namespace

UltraDesktopEarthPlayer::UltraDesktopEarthPlayer(const std::string& identifier, EarthArchive archive)
    : UltraCanvasContainer(identifier, 0, 0, 0, 0), archive_(std::move(archive)) {
    layout.SetFlexColumn().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    layoutItem.SetFlexShrink(0.0f);
    Build();
}

UltraDesktopEarthPlayer::~UltraDesktopEarthPlayer() {
    *alive_ = false;
    movie_.reset();   // stopped, before what it tells goes
    if (auto* app = UltraCanvasApplicationBase::GetCurrent()) {
        if (timer_ != InvalidTimerId) app->StopTimer(timer_);
        if (hide_ != InvalidTimerId) app->StopTimer(hide_);
    }
}

void UltraDesktopEarthPlayer::Build() {
    const PanelPalette& colors = PanelColors();
    const std::string id = GetIdentifier();
    picture_ = CreateImageElement(id + ".Picture", 0, 0);
    picture_->SetFitMode(ImageFitMode::Contain);
    // A click opens it (the board's, by which the card is still dragged too).
    picture_->SetMouseCursor(UCMouseCursor::Hand);
    picture_->SetTooltip(Tr("Open the large picture"));
    picture_->layoutItem.SetFlexShrink(0.0f);
    AddChild(picture_);

    controls_ = Row(id + ".Controls");
    play_ = IconButton(id + ".Play", "smarthome/play.svg", Tr("Play"));
    play_->onClick = [this]() {
        if (playing_) Pause();
        else Play();
    };
    controls_->AddChild(play_);
    slider_ = CreateHorizontalSlider(id + ".Time", 0.0f, 0.0f, 100.0f, kSliderHeight, 0.0f, 1.0f);
    slider_->SetStep(1.0f);
    slider_->SetValueDisplay(SliderValueDisplay::NoDisplay);
    slider_->SetTooltip(Tr("Which of the past pictures to show"));
    slider_->SetAccessibleName(Tr("Which of the past pictures to show"));
    slider_->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    const auto moved = [this](float value) {
        if (moving_) return;
        Pause();
        Go(static_cast<size_t>(std::max(0L, std::lround(value))));
    };
    slider_->onValueChanging = moved;
    slider_->onValueChanged = moved;
    controls_->AddChild(slider_);
    save_ = IconButton(id + ".Save", "ultravideo/film.svg", Tr("Save as a movie"));
    save_->onClick = [this]() { SaveMovie(); };
    save_->SetVisible(EarthMovie::Available());
    controls_->AddChild(save_);
    hint_ = Words(id + ".Hint");
    hint_->SetText(Tr("New pictures are collected here, to look back at."));
    hint_->SetTextColor(colors.muted);
    controls_->AddChild(hint_);
    AddChild(controls_);

    movieLine_ = Row(id + ".Movie");
    movieText_ = Words(id + ".MovieText");
    movieLine_->AddChild(movieText_);
    movieButton_ = CreateButton(id + ".MovieButton", 0, 0, 80, kButton, std::string());
    movieButton_->layoutItem.SetFlexShrink(0.0f);
    movieButton_->onClick = [this]() {
        if (!movie_) return;
        if (movie_->GetState() == EarthMovie::State::Writing) {
            movie_->Stop();
            return;
        }
        const std::string path = movie_->Path();
        std::string error;
        if (!FileAssociations::OpenWithDefaultApplication({path}, error)) {
            UltraCanvasAlert::Error(error, FileNameOf(path), nullptr, GetWindow());
        }
    };
    movieLine_->AddChild(movieButton_);
    movieLine_->SetVisible(false);
    AddChild(movieLine_);
    ShowControls();
}

void UltraDesktopEarthPlayer::Show(const EarthView& view, const std::vector<std::string>& times,
                                   const EarthPicture& newest, const std::string& period, float width) {
    const bool other = view.id != view_;
    std::vector<std::string> now = EarthTimesOf(times, period);
    if (now.empty()) now.push_back(newest.time);
    if (!other && now == times_ && newest.time == newestTime_ && period == period_ && width == width_) return;
    const bool atNewest = other || times_.empty() || index_ + 1 >= times_.size();
    const std::string wanted = atNewest ? now.back() : times_[index_];
    if (other || newest.time != newestTime_) {
        newestTime_ = newest.time;
        newestBytes_ = std::make_shared<const std::string>(newest.bytes);
    }
    if (other) {
        Pause();
        shownTime_.clear();
        unreadableTime_.clear();
        unreadable_ = false;
        picture_->LoadFromPixmap(nullptr);
    }
    view_ = view.id;
    period_ = period;
    width_ = width;
    times_ = std::move(now);
    const Size2Df size(width, std::round(width * static_cast<float>(view.height) / static_cast<float>(view.width)));
    picture_->SetElementSize(size);
    picture_->SetAccessibleName(EarthViewName(view.id));
    // The slider over the new pictures, at the one it was at - or the next
    // there is after one that is no longer kept.
    const auto at = std::lower_bound(times_.begin(), times_.end(), wanted);
    const size_t index = at == times_.end() ? times_.size() - 1 : static_cast<size_t>(at - times_.begin());
    if (playing_) {
        playedFrom_ = index;
        playedAt_ = std::chrono::steady_clock::now();
    }
    moving_ = true;
    slider_->SetRange(0.0f, static_cast<float>(std::max<size_t>(times_.size(), 2) - 1));
    moving_ = false;
    ShowControls();
    Go(index);
}

void UltraDesktopEarthPlayer::ShowControls() {
    const bool past = times_.size() > 1;
    play_->SetVisible(past);
    slider_->SetVisible(past);
    save_->SetVisible(past && EarthMovie::Available());
    hint_->SetVisible(!past);
}

void UltraDesktopEarthPlayer::Go(size_t index) {
    if (times_.empty()) return;
    index_ = std::min(index, times_.size() - 1);
    moving_ = true;
    slider_->SetValue(static_cast<float>(index_));
    moving_ = false;
    Fetch();
}

void UltraDesktopEarthPlayer::Fetch() {
    if (!fetching_.empty() || times_.empty()) return;
    const std::string time = times_[index_];
    if ((time == shownTime_ && width_ == shownWidth_) || time == unreadableTime_) return;
    fetching_ = time;
    // As many pixels as the screen shows of it.
    auto* window = GetWindow();
    const float scale = window ? std::max(1.0f, window->GetDeviceScale()) : 1.0f;
    const float width = width_;
    work_.Run<Drawn>([archive = archive_, view = view_, time, width, scale,
                      newest = time == newestTime_ ? newestBytes_ : nullptr]() {
        Drawn drawn;
        drawn.view = view;
        drawn.time = time;
        drawn.width = static_cast<int>(width);
        const EarthView* area = FindEarthView(view);
        const std::string bytes = newest ? *newest : archive.Read(view, time);
        const auto image = area && !bytes.empty() ? EarthImage(*area, bytes) : nullptr;
        if (!image) return drawn;
        const int across = std::max(1, static_cast<int>(std::lround(width * scale)));
        const int down = std::max(1, static_cast<int>(std::lround(width * scale * area->height / area->width)));
        drawn.pixmap = image->CreatePixmap(across, down, ImageFitMode::Contain);
        return drawn;
    }, [this](Drawn drawn) { Took(std::move(drawn)); });
}

void UltraDesktopEarthPlayer::Took(Drawn drawn) {
    fetching_.clear();
    if (drawn.view == view_) {
        if (drawn.pixmap && drawn.pixmap->IsValid()) {
            picture_->LoadFromPixmap(drawn.pixmap);
            shownTime_ = drawn.time;
            shownWidth_ = drawn.width;
            unreadable_ = false;
            if (onShown) onShown();
        } else {
            // Removed meanwhile or damaged: the one before stays on show.
            unreadableTime_ = drawn.time;
            unreadable_ = shownTime_.empty();
            if (unreadable_ && onShown) onShown();
        }
    }
    Fetch();   // another one is wanted by now
}

void UltraDesktopEarthPlayer::Play() {
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    if (!app || playing_ || times_.size() < 2) return;
    playing_ = true;
    playedFrom_ = index_ + 1 >= times_.size() ? 0 : index_;
    playedAt_ = std::chrono::steady_clock::now();
    ShowIcon(*play_, "pause.svg", Tr("Pause"));
    play_->SetIconSize(12, 12);
    Go(playedFrom_);
    const auto every = static_cast<unsigned int>(std::lround(1000.0 / EarthMovieRate(times_.size())));
    timer_ = app->StartTimer(every, true, [this](TimerId) { Tick(); });
}

void UltraDesktopEarthPlayer::Pause() {
    if (!playing_) return;
    playing_ = false;
    if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->StopTimer(timer_);
    timer_ = InvalidTimerId;
    ShowIcon(*play_, "smarthome/play.svg", Tr("Play"));
    play_->SetIconSize(16, 16);
}

void UltraDesktopEarthPlayer::Tick() {
    if (!playing_) return;
    auto* window = GetWindow();
    if (!window || !window->IsWindowVisible()) {   // the board was put away
        Pause();
        return;
    }
    const std::chrono::duration<double> played = std::chrono::steady_clock::now() - playedAt_;
    const size_t index = playedFrom_ + static_cast<size_t>(played.count() * EarthMovieRate(times_.size()));
    Go(index);
    if (index + 1 >= times_.size()) Pause();
}

// ===== THE LARGE PICTURE =====

bool UltraDesktopEarthPlayer::IsOnPicture(const Point2Df& inWindow) const {
    return !shownTime_.empty() && picture_->GetBoundsInWindow().Contains(inWindow);
}

void UltraDesktopEarthPlayer::OpenLarge() {
    const EarthView* area = FindEarthView(view_);
    if (!area || shownTime_.empty() || opening_) return;
    opening_ = true;
    Pause();   // the one that was clicked stays on show
    // EUMETSAT draws a large picture for some seconds.
    if (auto* window = GetWindow()) window->ShowBusyPointer(300, kLargePictureBusyMs);
    struct Found {
        std::filesystem::path file;
        std::string error;
    };
    work_.Run<Found>([archive = archive_, area, name = EarthViewName(view_), time = shownTime_]() {
        Found found;
        const std::string cache = DiskCache::Directory("UltraDesktop");
        const std::filesystem::path folder = cache.empty() ? std::filesystem::path() : PathFromUtf8(cache) / "Earth";
        found.file = EarthPictureToOpen(archive, folder, *area, name, time, found.error);
        return found;
    }, [this](Found found) {
        opening_ = false;
        if (auto* window = GetWindow()) window->HideBusyPointer();
        ShowInViewer(found.file, found.error);
    });
}

void UltraDesktopEarthPlayer::ShowInViewer(const std::filesystem::path& file, const std::string& error) {
    if (file.empty()) {
        UltraCanvasAlert::Error(TrF("The picture could not be read: {0}", error), EarthViewName(view_), nullptr,
                                GetWindow());
        return;
    }
    const std::string path = PathToUtf8(file);
    std::string why;
    if (UltraCanvasDesktopShell::LaunchProgram("UltraViewer", {path}, &why)) return;
    debugOutput << "UltraDesktop: UltraViewer: " << why << std::endl;
    if (!FileAssociations::OpenWithDefaultApplication({path}, why)) {
        UltraCanvasAlert::Error(why, FileNameOf(path), nullptr, GetWindow());
    }
}

// ===== THE MOVIE AS A FILE =====

void UltraDesktopEarthPlayer::SaveMovie() {
    if (times_.size() < 2 || (movie_ && movie_->GetState() == EarthMovie::State::Writing)) return;
    Pause();
    const std::string type = EarthMovie::UsualType();
    FileDialogOptions options;
    options.SetTitle(Tr("Save as a movie"))
            .SetParentWindow(GetWindow())
            .SetInitialDirectory(VideosFolder())
            .SetDefaultFileName(MovieName(view_, times_, type))
            .SetDefaultExtension(type)
            .SetSaveSettingsButton(false);
    EarthMovie::AddSaveTypes(options);
    UltraCanvasFileLoader::SaveFileDialog(options, [this, alive = alive_](DialogResult result, const std::string& path) {
        if (*alive && result == DialogResult::OK && !path.empty()) StartMovie(path);
    });
}

void UltraDesktopEarthPlayer::StartMovie(const std::string& path) {
    const EarthView* view = FindEarthView(view_);
    if (!view || times_.empty()) return;
    EarthMovieRequest request;
    request.archive = archive_;
    request.view = view_;
    request.times = times_;
    request.path = path;
    // Written here: the language's words are the UI thread's.
    for (const std::string& time : times_) {
        request.captions.push_back(FormatMoment(time) + " · " + EarthServiceCredit(*view, time));
    }
    movie_.reset();
    movie_ = std::make_unique<EarthMovie>(std::move(request), [this]() { MovieChanged(); });
    MovieChanged();
}

void UltraDesktopEarthPlayer::MovieChanged() {
    if (!movie_) return;
    const std::string file = FileNameOf(movie_->Path());
    switch (movie_->GetState()) {
        case EarthMovie::State::Writing:
            ShowMovieLine(Tr("Saving…") + " " + UltraLocalisation::FormatPercent(movie_->Progress(), 0), Tr("Cancel"),
                          false);
            return;
        case EarthMovie::State::Written:
            ShowMovieLine(TrF("Saved as {0}", file), Tr("Open"), false);
            break;
        case EarthMovie::State::Failed:
            ShowMovieLine(TrF("The movie could not be saved: {0}", movie_->Error()), std::string(), true);
            break;
        case EarthMovie::State::Stopped:
            movieLine_->SetVisible(false);
            movie_.reset();
            InvalidateLayout();
            return;
    }
    HideMovieLater();
}

void UltraDesktopEarthPlayer::ShowMovieLine(const std::string& text, const std::string& button, bool error) {
    if (movieText_->GetText() != text) movieText_->SetText(text);
    movieText_->SetTextColor(error ? PanelColors().error : PanelColors().muted);
    movieText_->SetTooltip(movie_ ? movie_->Path() : std::string());
    if (movieButton_->GetText() != button) movieButton_->SetText(button);
    movieButton_->SetVisible(!button.empty());
    if (!movieLine_->IsVisible()) {
        movieLine_->SetVisible(true);
        InvalidateLayout();
    }
    if (hide_ != InvalidTimerId) {
        if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->StopTimer(hide_);
        hide_ = InvalidTimerId;
    }
}

void UltraDesktopEarthPlayer::HideMovieLater() {
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    if (!app) return;
    hide_ = app->StartTimer(kHideMovieAfterMs, false, [this](TimerId) {
        hide_ = InvalidTimerId;
        if (movie_ && movie_->GetState() == EarthMovie::State::Writing) return;
        movie_.reset();
        movieLine_->SetVisible(false);
        InvalidateLayout();
    });
}

} // namespace UltraDesktop
