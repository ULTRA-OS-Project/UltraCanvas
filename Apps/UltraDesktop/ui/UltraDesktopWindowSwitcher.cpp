// Apps/UltraDesktop/ui/UltraDesktopWindowSwitcher.cpp
// The overview Alt+Tab opens. See the header.
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopWindowSwitcher.h"
#include "UltraDesktopPanelTheme.h"

#include "UltraDesktopPanelWork.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasEvent.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasImageElement.h"
#include "UltraCanvasLabel.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <type_traits>
#include <utility>

using namespace UltraCanvas;

namespace UltraDesktop {

namespace {

// Logical pixels.
constexpr int kPictureW = 224;
constexpr int kPictureH = 140;
constexpr int kTitleH = 22;
constexpr int kTilePad = 8;
constexpr int kTileW = kPictureW + 2 * kTilePad;
constexpr int kTileH = kTilePad + kPictureH + 6 + kTitleH + kTilePad;
constexpr int kGap = 10;
constexpr int kPanelPad = 16;
constexpr size_t kTitleChars = 30;

std::string Shorten(const std::string& text, size_t limit) {
    size_t chars = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        if ((static_cast<unsigned char>(text[i]) & 0xC0) == 0x80) continue;
        if (chars == limit) return text.substr(0, i) + "\xE2\x80\xA6";   // …
        ++chars;
    }
    return text;
}

using Captures = std::vector<std::pair<uint64_t, DesktopScreenImage>>;

// The window's native handle as the desktop shell's id: an X11 Window is an
// integer, a HWND a pointer.
template <typename Handle>
uint64_t NativeHandleId(Handle handle) {
    if constexpr (std::is_pointer_v<Handle>) {
        return static_cast<uint64_t>(reinterpret_cast<uintptr_t>(handle));
    } else {
        return static_cast<uint64_t>(handle);
    }
}

} // namespace

UltraDesktopWindowSwitcher::UltraDesktopWindowSwitcher() : work_(std::make_unique<UltraDesktopPanelWork>()) {}

UltraDesktopWindowSwitcher::~UltraDesktopWindowSwitcher() {
    Close();
}

void UltraDesktopWindowSwitcher::Show(const std::vector<SwitcherItem>& items, int selected, int areaX, int areaY,
                                      int areaW, int areaH, float scale) {
    Close();
    if (items.empty()) return;
    if (scale <= 0.0f) scale = 1.0f;
    ++generation_;

    // As many tiles in a row as the monitor holds, and as many rows; the
    // windows past them are left out (the most recently used come first).
    const int logicalW = areaW > 0 ? static_cast<int>(areaW / scale) : 1920;
    const int logicalH = areaH > 0 ? static_cast<int>(areaH / scale) : 1080;
    const int fitColumns = std::max(1, (logicalW - 2 * kPanelPad - 80 + kGap) / (kTileW + kGap));
    const int fitRows = std::max(1, (logicalH - 2 * kPanelPad - 80 + kGap) / (kTileH + kGap));
    const int count = std::min(static_cast<int>(items.size()), fitColumns * fitRows);
    const int columns = std::min(count, fitColumns);
    const int rows = (count + columns - 1) / columns;
    const int width = 2 * kPanelPad + columns * kTileW + (columns - 1) * kGap;
    const int height = 2 * kPanelPad + rows * kTileH + (rows - 1) * kGap;

    WindowConfig config;
    config.title = Tr("Open windows");
    // A window of its own that takes the keyboard focus: the overview must
    // see Alt let go, and Escape.
    config.type = WindowType::Borderless;
    config.width = width;
    config.height = height;
    config.resizable = false;
    config.minimizable = false;
    config.maximizable = false;
    config.minWidth = width;
    config.minHeight = height;
    config.backgroundColor = PanelColors().panel;
    config.alwaysOnTop = true;
    window_ = CreateWindow(config);
    if (!window_) return;
    // In the middle of the monitor.
    const int physW = window_->LogicalToPhysical(width);
    const int physH = window_->LogicalToPhysical(height);
    const int x = areaW > 0 ? areaX + (areaW - physW) / 2 : 0;
    const int y = areaH > 0 ? areaY + (areaH - physH) / 2 : 0;
    window_->SetWindowPosition(x, y);
    window_->SetBackgroundColor(PanelColors().panel);
    window_->SetBorders(1.0f, PanelColors().edge);

    UltraCanvasWindow& window = *window_;
    window.layout.SetFlexColumn().SetFlexGap(kGap).SetFlexAlignItems(CSSLayout::AlignItems::Start);
    window.SetPadding(kPanelPad, kPanelPad, kPanelPad, kPanelPad);

    const CSSLayout::Position fill{CSSLayout::Dimension::Px(0), CSSLayout::Dimension::Px(0),
                                   CSSLayout::Dimension::Px(0), CSSLayout::Dimension::Px(0)};
    for (int row = 0, index = 0; row < rows; ++row) {
        auto line = std::make_shared<UltraCanvasContainer>("switcher.row" + std::to_string(row));
        line->layout.SetFlexRow().SetFlexGap(kGap);
        line->layoutItem.SetFlexShrink(0.0f);
        window.AddChild(line);
        for (int column = 0; column < columns && index < count; ++column, ++index) {
            const SwitcherItem& item = items[static_cast<size_t>(index)];
            Tile tile;
            tile.item = item;
            const std::string id = "switcher.tile" + std::to_string(index);

            tile.box = std::make_shared<UltraCanvasContainer>(id);
            tile.box->SetElementSize(Size2Df(static_cast<float>(kTileW), static_cast<float>(kTileH)));
            tile.box->layout.SetFlexColumn().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
            tile.box->SetPadding(kTilePad, kTilePad, kTilePad, kTilePad);
            tile.box->SetBackgroundColor(PanelColors().tile);
            tile.box->SetBorderRadius(8.0f);
            tile.box->layoutItem.SetFlexShrink(0.0f);

            auto frame = std::make_shared<UltraCanvasContainer>(id + ".frame");
            frame->SetElementSize(Size2Df(static_cast<float>(kPictureW), static_cast<float>(kPictureH)));
            frame->SetBackgroundColor(PanelColors().pictureGround);
            frame->layoutItem.SetFlexShrink(0.0f);
            // Until the picture comes (and for good where none can be had):
            // the application's icon, else its letter.
            tile.picture = CreateImageElement(id + ".picture", 0, 0, kPictureW, kPictureH);
            tile.picture->layoutItem.SetPositionType(CSSLayout::PositionType::Absolute).SetPositionInsets(fill);
            if (!item.iconFile.empty()) {
                tile.picture->SetFitMode(ImageFitMode::ScaleDown);
                tile.picture->LoadFromFile(item.iconFile);
            } else {
                auto letter = CreateLabel(id + ".letter", 0, 0, kPictureW, kPictureH, item.letter);
                letter->layoutItem.SetPositionType(CSSLayout::PositionType::Absolute).SetPositionInsets(fill);
                letter->SetFontSize(40.0f);
                letter->SetFontWeight(FontWeight::Bold);
                letter->SetTextColor(PanelColors().muted);
                letter->SetAlignment(TextAlignment::Center);
                frame->AddChild(letter);
            }
            frame->AddChild(tile.picture);
            tile.frame = frame;
            tile.box->AddChild(frame);

            auto header = std::make_shared<UltraCanvasContainer>(id + ".header");
            header->layout.SetFlexRow().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Center);
            header->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(kTitleH));
            header->layoutItem.SetFlexShrink(0.0f);
            if (!item.iconFile.empty()) {
                auto icon = CreateImageElement(id + ".icon", 0, 0, 18, 18);
                icon->SetFitMode(ImageFitMode::Contain);
                icon->LoadFromFile(item.iconFile);
                icon->layoutItem.SetFlexShrink(0.0f);
                header->AddChild(icon);
            }
            std::string title = item.title.empty() ? item.letter : item.title;
            if (item.minimized) title = TrF("{0} (minimized)", title);
            auto label = CreateLabel(id + ".title", 0, 0, 180, kTitleH, Shorten(title, kTitleChars));
            label->SetFontSize(10.0f);
            label->SetTextColor(PanelColors().text);
            label->SetWrap(TextWrap::WrapNone);
            label->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f);
            header->AddChild(label);
            tile.box->AddChild(header);

            line->AddChild(tile.box);
            tiles_.push_back(std::move(tile));
        }
    }

    window_->onWindowClosed = [this]() {
        HideThumbnails();
        window_.reset();
        tiles_.clear();
        selected_ = -1;
    };
    window_->onWindowFocus = [this]() { focused_ = true; };
    // Another window took the focus (a click elsewhere): nothing chosen.
    window_->onWindowBlur = [this]() {
        if (focused_) Finish(false);
    };
    window_->InstallEventFilter("window-switcher", [this](const UCEvent& event) { return OnEvent(event); },
                                {UCEventType::KeyDown, UCEventType::KeyUp, UCEventType::MouseMove,
                                 UCEventType::MouseDown});
    picturesPlaced_ = false;
    window_->onFrameRendered = [this](const WindowFrameTiming&) {
        if (picturesPlaced_) return;
        picturesPlaced_ = true;
        PlacePictures();
    };
    Select(std::clamp(selected, 0, static_cast<int>(tiles_.size()) - 1));
    window_->Show();
    window_->RaiseAndFocus();
}

void UltraDesktopWindowSwitcher::PlacePictures() {
    if (!window_) return;
    const uint64_t destination = NativeHandleId(window_->GetNativeHandle());
    std::vector<uint64_t> capture;
    for (Tile& tile : tiles_) {
        if (!tile.frame || destination == 0) continue;
        const Rect2Df bounds = tile.frame->GetBoundsInWindow();
        if (bounds.width <= 0 || bounds.height <= 0) continue;
        tile.thumbnail = UltraCanvasDesktopShell::ShowWindowThumbnail(
                destination, tile.item.id,
                window_->LogicalToPhysical(static_cast<int>(bounds.x)),
                window_->LogicalToPhysical(static_cast<int>(bounds.y)),
                window_->LogicalToPhysical(static_cast<int>(bounds.width)),
                window_->LogicalToPhysical(static_cast<int>(bounds.height)));
        // No live picture: a capture, but a minimized window has none.
        if (tile.thumbnail == 0 && !tile.item.minimized) capture.push_back(tile.item.id);
    }
    if (capture.empty()) return;
    const int pictureW = window_->LogicalToPhysical(kPictureW);
    const int pictureH = window_->LogicalToPhysical(kPictureH);
    const uint64_t generation = generation_;
    work_->Run<Captures>(
        [capture, pictureW, pictureH]() {
            Captures captures;
            for (const uint64_t id : capture) {
                DesktopScreenImage image;
                if (UltraCanvasDesktopShell::CaptureWindowImage(id, pictureW, pictureH, image)) {
                    captures.emplace_back(id, std::move(image));
                }
            }
            return captures;
        },
        [this, generation](Captures captures) {
            if (generation != generation_ || !window_) return;
            for (auto& [id, image] : captures) {
                for (Tile& tile : tiles_) {
                    if (tile.item.id != id || !tile.picture) continue;
                    auto picture = UCImage::FromBgra(image.pixels.data(), image.width, image.height, image.stride,
                                                     /*opaque=*/true);
                    if (!picture) break;
                    tile.picture->SetFitMode(ImageFitMode::Contain);
                    tile.picture->LoadFromImage(picture);
                    break;
                }
            }
            window_->RequestRedraw();
        });
}

void UltraDesktopWindowSwitcher::HideThumbnails() {
    for (Tile& tile : tiles_) {
        UltraCanvasDesktopShell::HideWindowThumbnail(tile.thumbnail);
        tile.thumbnail = 0;
    }
}

void UltraDesktopWindowSwitcher::Close() {
    ++generation_;
    HideThumbnails();
    if (window_) {
        window_->UnInstallWindowEventFilter("window-switcher");
        window_->onFrameRendered = nullptr;
        window_->onWindowClosed = nullptr;
        window_->onWindowBlur = nullptr;
        window_->onWindowFocus = nullptr;
        window_->Close();
        window_.reset();
    }
    tiles_.clear();
    selected_ = -1;
    focused_ = false;
    finishing_ = false;
}

void UltraDesktopWindowSwitcher::Select(int index) {
    if (tiles_.empty()) return;
    if (selected_ >= 0 && selected_ < static_cast<int>(tiles_.size())) {
        Tile& old = tiles_[static_cast<size_t>(selected_)];
        old.box->SetBackgroundColor(PanelColors().tile);
        old.box->SetBorders(0.0f, PanelColors().active, 8.0f);
    }
    selected_ = index;
    if (selected_ >= 0 && selected_ < static_cast<int>(tiles_.size())) {
        Tile& now = tiles_[static_cast<size_t>(selected_)];
        now.box->SetBackgroundColor(PanelColors().tileHover);
        now.box->SetBorders(3.0f, PanelColors().active, 8.0f);
    }
    if (window_) window_->RequestRedraw();
}

void UltraDesktopWindowSwitcher::Step(int delta) {
    if (tiles_.empty() || finishing_) return;
    const int count = static_cast<int>(tiles_.size());
    const int from = selected_ < 0 ? 0 : selected_;
    Select(((from + delta) % count + count) % count);
}

int UltraDesktopWindowSwitcher::TileAt(float x, float y) const {
    for (size_t i = 0; i < tiles_.size(); ++i) {
        if (tiles_[i].box && tiles_[i].box->GetBoundsInWindow().Contains(Point2Df(x, y))) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

bool UltraDesktopWindowSwitcher::HoldsOpen(UCKeys key) const {
    if (shortcut_.key.empty()) return false;   // Super alone was let go before this opened
    if (key == UCKeys::LeftAlt || key == UCKeys::RightAlt) return shortcut_.alt;
    if (key == UCKeys::LeftCtrl || key == UCKeys::RightCtrl) return shortcut_.ctrl;
    return IsShortcutMeta(key) && shortcut_.meta;
}

bool UltraDesktopWindowSwitcher::OnEvent(const UCEvent& event) {
    switch (event.type) {
        case UCEventType::KeyUp:
            // Alt let go: the tile chosen is the window wanted.
            if (HoldsOpen(event.virtualKey)) {
                Finish(true);
                return true;
            }
            return false;
        case UCEventType::KeyDown:
            if (!shortcut_.key.empty() && KeyShortcut::KeyName(event.virtualKey) == shortcut_.key) {
                Step(event.shift && !shortcut_.shift ? -1 : 1);
                return true;
            }
            switch (event.virtualKey) {
                case UCKeys::Tab:
                    // Where the shortcut did not take the Tab itself.
                    Step(event.shift ? -1 : 1);
                    return true;
                case UCKeys::Right:
                case UCKeys::Down:
                    Step(1);
                    return true;
                case UCKeys::Left:
                case UCKeys::Up:
                    Step(-1);
                    return true;
                case UCKeys::Return:
                    Finish(true);
                    return true;
                case UCKeys::Escape:
                    Finish(false);
                    return true;
                default:
                    return false;
            }
        case UCEventType::MouseMove: {
            const int index = TileAt(static_cast<float>(event.pointerWindow.x),
                                     static_cast<float>(event.pointerWindow.y));
            if (index >= 0 && index != selected_) Select(index);
            return false;
        }
        case UCEventType::MouseDown: {
            const int index = TileAt(static_cast<float>(event.pointerWindow.x),
                                     static_cast<float>(event.pointerWindow.y));
            if (index >= 0) Select(index);
            Finish(index >= 0);
            return true;
        }
        default:
            return false;
    }
}

void UltraDesktopWindowSwitcher::Finish(bool choose) {
    if (finishing_ || !window_) return;
    finishing_ = true;
    const uint64_t windowId = choose && selected_ >= 0 && selected_ < static_cast<int>(tiles_.size())
                                      ? tiles_[static_cast<size_t>(selected_)].item.id
                                      : 0;
    // Not from inside the overview's own event: the window goes first, then
    // the choice is carried out.
    const uint64_t generation = generation_;
    UltraCanvasApplication::GetInstance()->StartTimer(1, false, [this, alive = std::weak_ptr<bool>(alive_), generation, windowId](TimerId) {
        if (alive.expired() || generation != generation_) return;
        Close();
        if (windowId != 0 && onChoose) onChoose(windowId);
    });
}

} // namespace UltraDesktop
