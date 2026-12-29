// Apps/UltraSnip/ui/UltraSnipScreenChooser.cpp
// See the header.
// Version: 0.2.0 - the screens as what they are, with their names
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraSnipScreenChooser.h"

#include "UltraCanvasButton.h"
#include "UltraCanvasClipboardDib.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasEvent.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasScreenPicture.h"
#include "UltraCanvasSettingsPageKit.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <string>

using namespace UltraCanvas;

namespace UltraSnip {

namespace {
constexpr int kThumbWidth = 200;     // a screen's picture on its panel, at most
constexpr int kThumbHeight = 125;    // without the stand or the keyboard under it
constexpr int kPictureHeight = kThumbHeight + ScreenPicture::kTallestStand;
constexpr int kPanelWidth = kThumbWidth + 16;
constexpr int kPanelHeight = kPictureHeight + 46;   // the picture, its number and name under it
constexpr int kGap = 12;
constexpr int kPadding = 16;
constexpr int kHeadingHeight = 28;
constexpr float kCaptionFontSize = 14.0f;

// `area` fitted into the thumbnail's box
Size2Di Fitted(const Rect2Di& area) {
    const double scale = std::min(static_cast<double>(kThumbWidth) / std::max(1, area.width),
                                  static_cast<double>(kThumbHeight) / std::max(1, area.height));
    return Size2Di(std::max(1, static_cast<int>(area.width * scale)), std::max(1, static_cast<int>(area.height * scale)));
}

// One screen `size` large, showing its part of the capture
std::string ScreenSvg(const DesktopScreenImage& shot, const SnipScreen& screen, const Size2Di& size) {
    return ScreenPicture::Svg(ScreenPicture::ShapeOf(screen.monitor), size.width, size.height,
                              [&](const Size2Di& glass) {
        ClipboardDib::RgbaImage image;
        if (!CropToRgba(shot, screen.pixels, image)) return ScreenPicture::Wallpaper(glass);
        // Twice as fine as it is drawn: sharp on a display with a scale too
        return ScreenPicture::Capture(glass, ShrinkToFit(image, 2 * glass.width, 2 * glass.height));
    });
}

std::shared_ptr<UCImage> FromSvg(const std::string& svg) {
    return UCImage::LoadFromMemory(reinterpret_cast<const uint8_t*>(svg.data()), svg.size());
}

// All of them where they stand beside each other
std::string AllSvg(const DesktopScreenImage& shot, const std::vector<SnipScreen>& screens, const Rect2Di& all) {
    const Size2Di whole = Fitted(all);
    const double scale = static_cast<double>(whole.width) / std::max(1, all.width);
    // The upper ones first: the stand of one is behind the screen under it
    std::vector<const SnipScreen*> order;
    for (const SnipScreen& screen : screens) order.push_back(&screen);
    std::stable_sort(order.begin(), order.end(),
                     [](const SnipScreen* a, const SnipScreen* b) { return a->pixels.y < b->pixels.y; });
    std::string pictures;
    int bottom = 0;
    for (const SnipScreen* screen : order) {
        const Rect2Di& at = screen->pixels;
        const Size2Di size(std::max(16, static_cast<int>(at.width * scale) - 2),
                           std::max(12, static_cast<int>(at.height * scale) - 2));
        const int x = static_cast<int>((at.x - all.x) * scale) + 1;
        const int y = static_cast<int>((at.y - all.y) * scale) + 1;
        pictures += "<g transform=\"translate(" + std::to_string(x) + " " + std::to_string(y) + ")\">" +
                    ScreenSvg(shot, *screen, size) + "</g>";
        bottom = std::max(bottom, y + size.height +
                                  ScreenPicture::StandHeight(ScreenPicture::ShapeOf(screen->monitor), size.height));
    }
    const std::string box = std::to_string(whole.width) + "\" height=\"" + std::to_string(bottom);
    return "<svg xmlns=\"http://www.w3.org/2000/svg\" xmlns:xlink=\"http://www.w3.org/1999/xlink\" width=\"" + box +
           "\">" + pictures + "</svg>";
}
} // namespace

UltraSnipScreenChooser::UltraSnipScreenChooser() = default;

UltraSnipScreenChooser::~UltraSnipScreenChooser() { Close(); }

bool UltraSnipScreenChooser::Open(const DesktopScreenImage& shot, const std::vector<SnipScreen>& screens) {
    Close();
    screens_ = screens;
    all_ = Rect2Di(shot.x, shot.y, shot.width, shot.height);

    const int count = static_cast<int>(screens_.size()) + 1;   // and All
    const int width = kPadding * 2 + count * kPanelWidth + (count - 1) * kGap;
    const int height = kPadding * 2 + kHeadingHeight + kGap + kPanelHeight;
    WindowConfig config;
    config.title = Tr("Which screen?");
    config.width = width;
    config.height = height;
    config.minWidth = width;
    config.minHeight = height;
    config.resizable = false;
    config.minimizable = false;
    config.maximizable = false;
    // Above the dimmed screen, which is above every window
    config.alwaysOnTop = true;
    config.backgroundColor = SettingsPageKit::PageBackground();
    window_ = CreateWindow(config);
    if (!window_) return false;
    window_->SetBackgroundColor(SettingsPageKit::PageBackground());

    UltraCanvasWindow* window = window_.get();
    window->layout.SetFlexColumn().SetFlexGap(kGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    window->SetPadding(kPadding, kPadding, kPadding, kPadding);

    auto heading = SettingsPageKit::MakeLabel("snip.screens.heading",
                                              Tr("More than one screen is connected: which one should be taken?"));
    heading->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    heading->size.height = CSSLayout::Dimension::Px(kHeadingHeight);
    window->AddChild(heading);

    auto row = std::make_shared<UltraCanvasContainer>("snip.screens.panels");
    row->layout.SetFlexRow().SetFlexGap(kGap).SetFlexAlignItems(CSSLayout::AlignItems::Start);
    row->layoutItem.SetFlexGrow(1).SetFlexShrink(0);
    window->AddChild(row);

    // One panel a monitor, its own part of the frozen screen on it, then All
    auto addPanel = [this, &row](int index, const std::shared_ptr<UCImage>& picture, const std::string& caption,
                                 const std::string& tooltip) {
        auto panel = std::make_shared<UltraCanvasButton>("snip.screens.panel" + std::to_string(index + 1),
                                                         kPanelWidth, kPanelHeight, caption);
        if (picture) {
            panel->SetIcon(picture);
            panel->SetIconSize(kThumbWidth, kPictureHeight);
            panel->SetIconPosition(ButtonIconPosition::Top);
        }
        panel->SetFontSize(kCaptionFontSize);
        panel->SetGrowToFitText(false);
        panel->SetTooltip(tooltip);
        panel->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        panel->onClick = [this, index]() { Choose(index); };
        row->AddChild(panel);
        panels_.push_back(panel);
    };
    std::vector<DesktopScreenInfo> monitors;
    for (const SnipScreen& s : screens_) monitors.push_back(s.monitor);
    for (int i = 0; i < static_cast<int>(screens_.size()); ++i) {
        const SnipScreen& s = screens_[i];
        // "2 - DELL U2720Q"
        const std::string name = ScreenPicture::TitleOf(monitors, i).shown;
        addPanel(i, FromSvg(ScreenSvg(shot, s, Fitted(s.pixels))),
                 std::to_string(s.number) + (name.empty() ? "" : " - " + name),
                 TrF("{0} (key {1})", ScreenPicture::LineOf(monitors, i, s.number), s.number));
    }
    addPanel(-1, FromSvg(AllSvg(shot, screens_, all_)), Tr("All"),
             TrF("All screens together: {0} \xC3\x97 {1} px (key A or Enter)", all_.width, all_.height));

    window->InstallEventFilter("ultrasnip-screens-keys", [this](const UCEvent& event) { return OnKey(event); },
                               {UCEventType::KeyDown});
    // Closed from its title bar: no screen taken (the window is going by
    // itself, so it is only let go of here)
    window_->onWindowClosed = [this]() {
        window_.reset();
        panels_.clear();
        if (onCancelled) onCancelled();
    };
    PlaceOnPointerScreen();
    window_->Show();
    PlaceOnPointerScreen();   // again once mapped: a window manager may place a new window itself
    window_->RaiseAndFocus();
    return true;
}

// At the centre of the monitor the pointer is on (the primary, else the
// first, where the platform does not say), in the units of ListScreens,
// which SetWindowPosition takes
void UltraSnipScreenChooser::PlaceOnPointerScreen() {
    if (!window_) return;
    const std::vector<DesktopScreenInfo> screens = UltraCanvasDesktopShell::ListScreens();
    if (screens.empty()) return;
    DesktopScreenInfo screen = screens.front();
    for (const DesktopScreenInfo& s : screens) {
        if (s.primary) {
            screen = s;
            break;
        }
    }
    int px = 0, py = 0;
    if (UltraCanvasDesktopShell::GetPointerPosition(px, py)) {
        for (const DesktopScreenInfo& s : screens) {
            if (px >= s.x && px < s.x + s.width && py >= s.y && py < s.y + s.height) {
                screen = s;
                break;
            }
        }
    }
    int w = 0, h = 0;
    window_->GetNativeWindowSize(w, h);
    window_->SetWindowPosition(screen.x + std::max(0, (screen.width - w) / 2),
                               screen.y + std::max(0, (screen.height - h) / 2));
}

void UltraSnipScreenChooser::Raise() {
    if (window_) window_->RaiseAndFocus();
}

bool UltraSnipScreenChooser::OnKey(const UCEvent& event) {
    if (event.type != UCEventType::KeyDown) return false;
    if (event.virtualKey == UCKeys::Escape) {
        Cancel();
        return true;
    }
    if (event.virtualKey == UCKeys::Enter || event.virtualKey == UCKeys::A) {
        Choose(-1);
        return true;
    }
    int digit = -1;
    if (event.virtualKey >= UCKeys::Key1 && event.virtualKey <= UCKeys::Key9) digit = event.virtualKey - UCKeys::Key1 + 1;
    else if (event.virtualKey >= UCKeys::NumPad1 && event.virtualKey <= UCKeys::NumPad9)
        digit = event.virtualKey - UCKeys::NumPad1 + 1;
    if (digit > 0) {
        for (int i = 0; i < static_cast<int>(screens_.size()); ++i) {
            if (screens_[i].number == digit) {
                Choose(i);
                return true;
            }
        }
    }
    return false;
}

void UltraSnipScreenChooser::Choose(int index) {
    if (!window_) return;
    const Rect2Di area = index >= 0 && index < static_cast<int>(screens_.size()) ? screens_[index].pixels : all_;
    Close();
    if (onChosen) onChosen(area);
}

void UltraSnipScreenChooser::Cancel() {
    if (!window_) return;
    Close();
    if (onCancelled) onCancelled();
}

void UltraSnipScreenChooser::Close() {
    if (!window_) return;
    window_->onWindowClosed = nullptr;
    window_->Close();
    window_.reset();
    panels_.clear();
}

} // namespace UltraSnip
