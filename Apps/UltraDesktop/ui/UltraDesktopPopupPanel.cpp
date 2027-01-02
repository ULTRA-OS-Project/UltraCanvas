// Apps/UltraDesktop/ui/UltraDesktopPopupPanel.cpp
// The bars' popup panels' shared window. See the header.
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopPopupPanel.h"
#include "UltraDesktopPanelTheme.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasDesktopShell.h"
#include "UltraCanvasEvent.h"
#include "UltraCanvasModalDialog.h"

#include <algorithm>

using namespace UltraCanvas;

namespace UltraDesktop {

namespace {
} // namespace

UltraDesktopPopupPanel::UltraDesktopPopupPanel(std::string title, int width, int height)
    : title_(std::move(title)), width_(width), height_(height) {}

UltraDesktopPopupPanel::~UltraDesktopPopupPanel() {
    *alive_ = false;
    if (window_) {
        window_->onWindowClosed = nullptr;
        window_->onWindowBlur = nullptr;
        window_->UnInstallWindowEventFilter("popup-panel-keys");
        if (open_) window_->Close();
    }
}

void UltraDesktopPopupPanel::Open(int rightX, int topY) {
    if (IsOpen()) {
        window_->RaiseAndFocus();
        return;
    }
    WindowConfig config;
    config.title = title_;
    config.type = WindowType::Borderless;
#if defined(ULTRACANVAS_DISPLAY_WAYLAND)
    // A child of the desktop window: the one way to be placed on Wayland.
    config.parentWindow = parent_;
#endif
    config.width = width_;
    config.height = height_;
    config.resizable = false;
    config.minimizable = false;
    config.maximizable = false;
    config.minWidth = width_;
    config.minHeight = height_;
    config.backgroundColor = PanelColors().panel;
    int areaX = areaX_, areaY = areaY_, areaW = areaW_, areaH = areaH_;
    if (areaW <= 0 || areaH <= 0) {
        areaX = areaY = 0;
        UltraCanvasDesktopShell::GetScreenSize(areaW, areaH);
    }
    window_ = CreateWindow(config);
    if (!window_) return;
    const int physW = window_->LogicalToPhysical(width_);
    const int physH = window_->LogicalToPhysical(height_);
    int x = rightX - physW;
    int y = topY;
    if (areaW > 0) x = std::clamp(x, areaX, std::max(areaX, areaX + areaW - physW));
    if (areaH > 0) y = std::clamp(y, areaY, std::max(areaY, areaY + areaH - physH));
    window_->SetWindowPosition(x, y);

    window_->SetBackgroundColor(PanelColors().panel);
    Build(*window_);
    open_ = true;
    closing_ = false;
    held_ = false;
    window_->onWindowClosed = [this]() {
        open_ = false;
        Unbuild();
        window_.reset();
    };
    // Gone when something else is chosen, like a menu or another window.
    // Not while a dialog of the panel's own has the focus.
    window_->onWindowBlur = [this]() {
        if (!held_) CloseSoon();
    };
    window_->InstallEventFilter("popup-panel-keys", [this](const UCEvent& event) { return OnKey(event); },
                                {UCEventType::KeyDown});
    window_->Show();
    window_->RaiseAndFocus();
}

void UltraDesktopPopupPanel::SetScreenArea(int x, int y, int width, int height) {
    areaX_ = x;
    areaY_ = y;
    areaW_ = width;
    areaH_ = height;
}

void UltraDesktopPopupPanel::Close() {
    if (!window_) return;
    open_ = false;
    window_->onWindowBlur = nullptr;
    window_->Close();
}

void UltraDesktopPopupPanel::CloseSoon() {
    if (closing_ || !IsOpen()) return;
    closing_ = true;
    UltraCanvasApplication::GetInstance()->StartTimer(1, false, [this, alive = alive_](TimerId) {
        if (!*alive) return;
        closing_ = false;
        Close();
    });
}

void UltraDesktopPopupPanel::HoldOpen(bool hold) {
    if (held_ == hold) return;
    held_ = hold;
    if (!hold && IsOpen()) window_->RaiseAndFocus();
}

void UltraDesktopPopupPanel::Warn(const std::string& text, std::function<void()> after) {
    // The dialog takes the focus, which would close the panel under it.
    HoldOpen(true);
    std::shared_ptr<bool> alive = alive_;
    UltraCanvasDialogManager::ShowMessage(
        text, title_, DialogType::Warning, DialogButtons::OK,
        [this, alive, after = std::move(after)](DialogResult) {
            if (!*alive) return;
            auto* app = UltraCanvasApplicationBase::GetCurrent();
            if (!app) return;
            // Once the dialog has gone: the focus is the panel's again.
            app->PostToUIThread([this, alive, after]() {
                if (!*alive) return;
                HoldOpen(false);
                if (after) after();
            });
        },
        IsOpen() ? window_.get() : parent_);
}

void UltraDesktopPopupPanel::Later(std::function<void()> task) {
    if (auto* app = UltraCanvasApplicationBase::GetCurrent())
        app->PostToUIThread([alive = alive_, task = std::move(task)]() { if (*alive) task(); });
}

bool UltraDesktopPopupPanel::OnKey(const UCEvent& event) {
    if (event.type == UCEventType::KeyDown && event.virtualKey == UCKeys::Escape) {
        CloseSoon();
        return true;
    }
    return false;
}

} // namespace UltraDesktop
