// Apps/UOSSettings/ui/UOSSettingsPictureChoice.h
// One setting out of a few, each shown as a picture of what it does: the
// framework's gallery (UltraCanvasGalleryPicker) as a radio group, by the
// value a setting is written with instead of an index. The drawings take the
// theme's colours and are drawn again when it changes; the tiles are as high
// as the longest title in the person's language and font needs.
//
//     auto order = std::make_shared<PictureChoice>("uos-tb-order");
//     order->SetOptions({{"use", Tr("Most used first"), [] { return Pictures::ToolOrder(false); }},
//                        {"fixed", Tr("Fixed"), [] { return Pictures::ToolOrder(true); }}});
//     order->SetValue(settings.toolOrder);
//     order->onChosen = [this](const std::string& value) { ... };
//
// Version: 0.2.0 - PictureOption::picture: a picture made already
// Version: 0.1.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasGalleryPicker.h"
#include "UltraCanvasImage.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace UOSSettings {

struct PictureOption {
    std::string value;                      // what is written to the settings
    std::string title;                      // under the picture, translated
    std::function<std::string()> drawing;   // an SVG (UOSSettingsPictures.h), or
    std::string file;                       // a picture file, or
    std::shared_ptr<UltraCanvas::UCPixmap> picture;   // one made already; none of the three: an empty tile
};

class PictureChoice : public UltraCanvas::UltraCanvasGalleryPicker {
public:
    explicit PictureChoice(const std::string& identifier, int tileWidth = 138, int pictureHeight = 80);

    // The choices, all in one row. The value chosen stays, when it is among
    // them. Nothing happens for the same ones again.
    void SetOptions(std::vector<PictureOption> options);
    // The chosen one; "" and any value that is none of them for no tile.
    // Setting it does not call onChosen.
    void SetValue(const std::string& value);
    std::string GetValue() const;

    // A person chose another one.
    std::function<void(const std::string& value)> onChosen;

    void OnThemeChanged(const UltraCanvas::UltraCanvasTheme& theme) override;

private:
    void Draw();   // the pictures and the size, in the theme there is now

    std::vector<PictureOption> options_;
    int width_ = 0;
    int pictureHeight_ = 0;
};

} // namespace UOSSettings
