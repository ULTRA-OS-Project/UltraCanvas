// Apps/UltraDesktop/ui/UltraDesktopLiveWallpaper.h
// The Earth from space as the desktop's background, in place of the picture
// in the settings: the newest one of the view DesktopSettings::liveEarth
// names, fetched again every liveEarthMinutes.
//
// UltraDesktopLiveWallpaper fetches the picture on a worker thread, in the
// size of the largest screen (WallpaperEarthFormat), and keeps the last one in
// the cache folder ("UltraDesktop"), so a desktop starting - with or without a
// network - shows it at once and asks for a new one only when it is due. A
// failed fetch keeps the picture at hand and is tried again after five
// minutes. The clock decides, not the time the program ran: after a night's
// sleep the picture is due.
//
// UltraDesktopWallpaper is the element behind the icons and the notes: an
// image element that can write one small line in its bottom right corner - for
// the Earth the moment it shows and who took it, which the services' terms
// ask for.
// Version: 0.2.0 - Fit
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraDesktopPanelWork.h"
#include "UltraDesktopWidgetFeeds.h"

#include "UltraCanvasImage.h"
#include "UltraCanvasImageElement.h"

#include <chrono>
#include <functional>
#include <memory>
#include <string>

namespace UltraDesktop {

struct DesktopSettings;

class UltraDesktopWallpaper : public UltraCanvas::UltraCanvasImageElement {
public:
    using UltraCanvasImageElement::UltraCanvasImageElement;
    // "" for none.
    void SetCaption(const std::string& caption);
    const std::string& GetCaption() const { return caption_; }
    void Render(UltraCanvas::IRenderContext* ctx, const UltraCanvas::Rect2Df& dirtyRect) override;

private:
    std::string caption_;
};

class UltraDesktopLiveWallpaper {
public:
    // `settings` is the desktop's own and outlives this; `changed` runs on the
    // UI thread whenever Image() is another one.
    UltraDesktopLiveWallpaper(const DesktopSettings& settings, std::function<void()> changed);

    // From the desktop's timer, and after a change of the settings: fetches
    // when a picture is due. The size is the largest screen's, in pixels.
    void Tick(int screenWidth, int screenHeight);
    // The next Tick asks for a new picture, due or not.
    void Refresh() { force_ = true; }

    // The picture to show; nullptr while the settings want none, or before the
    // first is there.
    std::shared_ptr<UltraCanvas::UCImage> Image() const;
    // How it meets the screen: DesktopSettings::wallpaperFit, or "whole" for a
    // globe. Without a picture the setting.
    std::string Fit() const;
    // "24.12.2026 18:30 · Picture from EUMETSAT" for it, "" without one.
    std::string Caption() const;
    // The picture's credit in the words its service asks for.
    std::string Credit() const;
    // The last fetch brought nothing; the log says why.
    bool Failed() const { return !failed_.view.empty(); }
    bool Loading() const { return !inFlight_.view.empty(); }

private:
    struct Wanted {
        std::string view;      // EarthView::id
        EarthFormat format;
        bool operator==(const Wanted& other) const { return view == other.view && format == other.format; }
    };
    // A picture with its facts, as a worker thread brings it from the cache
    // folder or the service.
    struct Kept {
        bool ok = false;
        Wanted what;
        std::string time;
        long long looked = 0;
        std::string error;     // ok false: why, for a fetched one
        std::string bytes;     // empty with ok: the picture at hand is still the newest
    };
    static Kept ReadKept();
    static void WriteKept(const Kept& kept);
    void Show(const Kept& picture);
    void Fail(const Wanted& what, const std::string& why);

    const DesktopSettings& settings_;
    std::function<void()> changed_;
    UltraDesktopPanelWork work_;
    bool cacheAsked_ = false;
    bool cacheRead_ = false;       // nothing is fetched before it
    bool force_ = false;
    Wanted shown_;                 // what image_ was asked for as
    std::string time_;             // the moment it shows
    std::shared_ptr<UltraCanvas::UCImage> image_;
    long long looked_ = 0;         // when it was last the newest there is, seconds since 1970
    Wanted inFlight_;              // view "": nothing is
    Wanted failed_;
    std::chrono::steady_clock::time_point failedAt_{};
};

} // namespace UltraDesktop
