// Apps/UltraDesktop/ui/UltraDesktopEarthPlayer.h
// The picture on the Earth card with what looks back in time under it: a play
// button, a slider over the kept pictures (UltraDesktopEarthArchive.h) of the
// last day, week or month - its right end is the newest -, and a button that
// saves them as a movie (UltraDesktopEarthMovie.h).
//
// The card plays the pictures themselves, one after the other, so it shows a
// movie on a computer that can play no WebM too. Each is read, decoded and
// scaled on a worker thread, one at a time and always the one wanted now: a
// slow computer leaves pictures out and stays on time. At the end the newest
// stands; a press on play then starts from the oldest.
//
// It is built once and given new pictures in place (Show), so a drag or a
// movie goes on while the hub's next answer comes in.
//
// A click on the picture opens it in large in UltraViewer (OpenLarge). The
// player does not take the press: the board does, which moves the card with
// it, and says so when the press moved nothing (IsOnPicture).
// Version: 0.2.0 - the picture in large in UltraViewer (OpenLarge)
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraDesktopEarthArchive.h"
#include "UltraDesktopPanelWork.h"

#include "UltraCanvasContainer.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasTimer.h"

#include <chrono>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {
    class UltraCanvasButton;
    class UltraCanvasImageElement;
    class UltraCanvasLabel;
    class UltraCanvasSlider;
}

namespace UltraDesktop {

class EarthMovie;

class UltraDesktopEarthPlayer : public UltraCanvas::UltraCanvasContainer {
public:
    UltraDesktopEarthPlayer(const std::string& identifier, EarthArchive archive);
    ~UltraDesktopEarthPlayer() override;

    // What there is to show: the moments kept of `view`, oldest first, its
    // newest picture, the period of the slider (DesktopWidget::period) and the
    // picture's width. Another view starts at its newest picture; the same one
    // stays where it is, or with the newest when that was shown. Cheap when
    // nothing changed.
    void Show(const EarthView& view, const std::vector<std::string>& times, const EarthPicture& newest,
              const std::string& period, float width);

    // The moment of the picture on show; "" before the first is decoded.
    const std::string& ShownTime() const { return shownTime_; }
    bool IsNewestShown() const { return shownTime_ == newestTime_; }
    // A picture is there but cannot be decoded, and no other is on show.
    bool Unreadable() const { return unreadable_; }

    void Play();
    void Pause();
    bool IsPlaying() const { return playing_; }

    // The picture on show in UltraViewer: the large one from the service, or
    // the kept one without it (EarthPictureToOpen). Where there is no
    // UltraViewer, in the program for pictures. One at a time: asked again
    // while a large one is being fetched, it does nothing.
    void OpenLarge();
    // A place in the window is on a picture that can be opened.
    bool IsOnPicture(const UltraCanvas::Point2Df& inWindow) const;

    // Another picture is on show (or the first one turned out unreadable).
    std::function<void()> onShown;

private:
    struct Drawn {
        std::shared_ptr<UltraCanvas::UCPixmap> pixmap;
        std::string view;
        std::string time;
        int width = 0;
    };

    void Build();
    void Go(size_t index);          // the picture wanted now
    void Fetch();                   // decodes it, when no other is being decoded
    void Took(Drawn drawn);
    void Tick();                    // the movie's clock
    void ShowControls();
    void ShowInViewer(const std::filesystem::path& file, const std::string& error);
    void SaveMovie();
    void StartMovie(const std::string& path);
    void MovieChanged();
    void HideMovieLater();
    void ShowMovieLine(const std::string& text, const std::string& button, bool error);

    EarthArchive archive_;
    std::string view_;
    std::vector<std::string> times_;     // the period's, oldest first
    std::string newestTime_;
    std::shared_ptr<const std::string> newestBytes_;   // shown even where nothing can be kept
    std::string period_;
    float width_ = 0;

    size_t index_ = 0;                   // the picture wanted
    std::string shownTime_;
    int shownWidth_ = 0;
    std::string fetching_;               // "" : nothing is being decoded
    std::string unreadableTime_;         // not tried again
    bool unreadable_ = false;
    bool opening_ = false;               // the large picture is being fetched

    bool playing_ = false;
    size_t playedFrom_ = 0;
    std::chrono::steady_clock::time_point playedAt_{};
    UltraCanvas::TimerId timer_ = 0;
    UltraCanvas::TimerId hide_ = 0;
    bool moving_ = false;                // the slider is moved by the movie, not by a person

    std::shared_ptr<UltraCanvas::UltraCanvasImageElement> picture_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> controls_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> play_;
    std::shared_ptr<UltraCanvas::UltraCanvasSlider> slider_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> save_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> hint_;          // in place of the three, until there are two pictures
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> movieLine_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> movieText_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> movieButton_;

    std::unique_ptr<EarthMovie> movie_;
    // False once this is gone: a Save dialog may still be open.
    std::shared_ptr<bool> alive_ = std::make_shared<bool>(true);
    UltraDesktopPanelWork work_;
};

} // namespace UltraDesktop
