// Apps/UltraDesktop/ui/UltraDesktopPanelRow.h
// What the Wi-Fi and the Bluetooth panel build their lists and their foot
// from, so the two stay alike:
// - a row for a network or a device: its name with the row's buttons on
//   one line and, under both at the row's whole width, a line for what
//   there is to say about it (signal, security, state; kind, battery).
//   Beside the buttons that line was cut off where they began;
// - the status line at the panel's foot: as tall as its text, from two
//   lines up to five, so a longer reason is not cut after the second.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <memory>
#include <string>

namespace UltraCanvas {
    class UltraCanvasContainer;
    class UltraCanvasLabel;
}

namespace UltraDesktop {

// The height of a row MakePanelRow builds, and the gap the lists keep
// between two of them.
constexpr int kPanelRowHeight = 52;
constexpr int kPanelRowGap = 4;

struct PanelRow {
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> row;    // goes into the list
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> line;   // the name is in it: add the buttons
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> name;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> detail;
};

// A row with the ids `id`, `id`.line, `id`.name and `id`.detail.
// `highlighted`: the joined network, the connected device - the
// highlighted ground and the name in bold.
PanelRow MakePanelRow(const std::string& id, const std::string& name, const std::string& detail, bool highlighted);

// The status line, `width` wide, empty.
std::shared_ptr<UltraCanvas::UltraCanvasLabel> MakePanelMessage(const std::string& id, int width);
// Its text: muted, or in the error colour. The whole text is also the
// line's tooltip, for one longer than five lines.
void SetPanelMessage(UltraCanvas::UltraCanvasLabel& message, const std::string& text, bool error);

} // namespace UltraDesktop
