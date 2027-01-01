// Apps/UOSSettings/ui/UOSSettingsPictureChoice.cpp
// A setting chosen by its picture. See UOSSettingsPictureChoice.h.
// Version: 0.2.0 - a picture made already (PictureOption::picture)
// Version: 0.1.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework / ULTRA OS

#include "UOSSettingsPictureChoice.h"

#include "UltraCanvasImage.h"
#include "UltraCanvasImageElement.h"

#include <algorithm>
#include <cstdint>
#include <utility>

using namespace UltraCanvas;

namespace UOSSettings {

namespace {
    constexpr int kGap = 10;
    constexpr int kAround = 3;       // the keyboard's focus ring
    constexpr int kTileFrame = 6;    // the gallery's, on each side of a picture
    constexpr float kCorner = 5.0f;
}

PictureChoice::PictureChoice(const std::string& identifier, int tileWidth, int pictureHeight)
    : UltraCanvasGalleryPicker(identifier, 0, 0, 0, 0), width_(tileWidth), pictureHeight_(pictureHeight) {
    SetSpacing(kGap, kAround);
    SetPictureBackground(Colors::Transparent);
    layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetAlignSelf(CSSLayout::AlignSelf::Start);
    // The focus ring's room lies outside the column the texts stand in.
    SetMargin(0, 0, 0, static_cast<float>(-kAround));
    onSelectionChanged = [this](int index) {
        if (onChosen && index >= 0 && static_cast<size_t>(index) < options_.size()) {
            // A copy: what is written may lead to other options here.
            const std::string value = options_[static_cast<size_t>(index)].value;
            onChosen(value);
        }
    };
}

void PictureChoice::SetOptions(std::vector<PictureOption> options) {
    const bool same = std::equal(options.begin(), options.end(), options_.begin(), options_.end(),
                                 [](const PictureOption& a, const PictureOption& b) {
                                     return a.value == b.value && a.title == b.title && a.file == b.file &&
                                            a.picture == b.picture && !a.drawing == !b.drawing;
                                 });
    if (same) return;
    const std::string chosen = GetValue();
    options_ = std::move(options);
    Draw();
    SetValue(chosen);
}

void PictureChoice::SetValue(const std::string& value) {
    const auto at = std::find_if(options_.begin(), options_.end(),
                                 [&value](const PictureOption& option) { return option.value == value; });
    SetSelectedIndex(at == options_.end() ? -1 : static_cast<int>(at - options_.begin()));
}

std::string PictureChoice::GetValue() const {
    const int index = GetSelectedIndex();
    return index >= 0 && static_cast<size_t>(index) < options_.size() ? options_[static_cast<size_t>(index)].value
                                                                      : std::string();
}

void PictureChoice::Draw() {
    std::vector<GalleryPickerItem> tiles;
    for (const PictureOption& option : options_) {
        GalleryPickerItem tile;
        tile.title = option.title;
        auto picture = std::make_shared<UltraCanvasImageElement>(GetIdentifier() + "-" + option.value, 0, 0,
                                                                 static_cast<float>(width_ - 2 * kTileFrame),
                                                                 static_cast<float>(pictureHeight_));
        if (option.drawing) {
            const std::string svg = option.drawing();
            picture->SetFitMode(ImageFitMode::Contain);
            picture->LoadFromImage(UCImage::LoadFromMemory(reinterpret_cast<const uint8_t*>(svg.data()), svg.size()));
        } else if (option.picture) {
            picture->SetFitMode(ImageFitMode::Cover);
            picture->SetBorders(0.0f, Colors::Transparent, kCorner);
            picture->LoadFromPixmap(option.picture);
        } else if (!option.file.empty()) {
            // A photograph fills its tile, with a screen's rounded corners.
            const bool drawn = option.file.size() > 4 && option.file.compare(option.file.size() - 4, 4, ".svg") == 0;
            picture->SetFitMode(drawn ? ImageFitMode::Contain : ImageFitMode::Cover);
            if (!drawn) picture->SetBorders(0.0f, Colors::Transparent, kCorner);
            picture->LoadFromFile(option.file);
        }
        tile.picture = picture;
        tiles.push_back(std::move(tile));
    }
    SetItems(tiles);
    SetTileSize(width_, pictureHeight_ + TitleHeightFor(width_), pictureHeight_);
    const int across = WidthFor(static_cast<int>(options_.size()));
    size.width = CSSLayout::Dimension::Px(static_cast<float>(across));
    size.height = CSSLayout::Dimension::Px(static_cast<float>(ContentHeightFor(across)));
    InvalidateLayout();
}

void PictureChoice::OnThemeChanged(const UltraCanvasTheme& theme) {
    UltraCanvasGalleryPicker::OnThemeChanged(theme);
    Draw();
}

} // namespace UOSSettings
