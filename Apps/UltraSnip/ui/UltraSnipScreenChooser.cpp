// Apps/UltraSnip/ui/UltraSnipScreenChooser.cpp
// See the header.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraSnipScreenChooser.h"

#include "UltraCanvasButton.h"
#include "UltraCanvasClipboardDib.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasEvent.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasSettingsPageKit.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <string>

using namespace UltraCanvas;

namespace UltraSnip {

namespace {
constexpr int kThumbWidth = 200;     // a monitor's picture on its panel, at most
constexpr int kThumbHeight = 125;
constexpr int kPanelWidth = kThumbWidth + 16;
constexpr int kPanelHeight = kThumbHeight + 52;   // the picture, its number under it
constexpr int kGap = 12;
constexpr int kPadding = 16;
constexpr int kHeadingHeight = 28;
constexpr float kNumberFontSize = 18.0f;

std::shared_ptr<UCImage> Thumbnail(const DesktopScreenImage& shot, const Rect2Di& area) {
    ClipboardDib::RgbaImage image;
    if (!CropToRgba(shot, area, image)) return nullptr;
    const ClipboardDib::RgbaImage shrunk = ShrinkToFit(image, kThumbWidth, kThumbHeight);
    return UCImage::FromRgba(shrunk.pixels.data(), shrunk.width, shrunk.height);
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
    auto addPanel = [this, &row, &shot](int index, const Rect2Di& area, const std::string& caption,
                                        const std::string& tooltip) {
        auto panel = std::make_shared<UltraCanvasButton>("snip.screens.panel" + std::to_string(index + 1),
                                                         kPanelWidth, kPanelHeight, caption);
        if (std::shared_ptr<UCImage> picture = Thumbnail(shot, area)) {
            panel->SetIcon(picture);
            panel->SetIconSize(kThumbWidth, kThumbHeight);
            panel->SetIconPosition(ButtonIconPosition::Top);
        }
        panel->SetFontSize(kNumberFontSize);
        panel->SetGrowToFitText(false);
        panel->SetTooltip(tooltip);
        panel->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        panel->onClick = [this, index]() { Choose(index); };
        row->AddChild(panel);
        panels_.push_back(panel);
    };
    for (int i = 0; i < static_cast<int>(screens_.size()); ++i) {
        const SnipScreen& s = screens_[i];
        addPanel(i, s.pixels, std::to_string(s.number),
                 TrF("Screen {0}: {1} \xC3\x97 {2} px (key {0})", s.number, s.pixels.width, s.pixels.height));
    }
    addPanel(-1, all_, Tr("All"),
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
