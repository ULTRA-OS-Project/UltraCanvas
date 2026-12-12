// Apps/UltraDesktop/ui/UltraDesktopPanelRow.h
// What the Wi-Fi and the Bluetooth panel build their lists and their foot
// from, so the two stay alike:
// - a row for a network or a device: its name with the row's buttons on
//   one line and, under both at the row's whole width, a line for what
//   there is to say about it (signal, security, state; kind, battery).
//   Beside the buttons that line was cut off where they began;
// - the status line at the panel's foot: as tall as its text, from two
//   lines up to five, so a longer reason is not cut after the second.
// Version: 0.3.0 - The signal's bar has five sections
// Version: 0.2.0 - A signal's strength as a bar of four sections under a row's button
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <memory>
#include <string>

namespace UltraCanvas {
    class UltraCanvasContainer;
    class UltraCanvasLabel;
    class UltraCanvasUIElement;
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

// A signal's strength (0..100) as a bar of five sections under a button of
// the row, as wide as the button: how many of the five are lit says how
// good the signal is, at a glance and without reading the percentage.
constexpr int kSignalBarHeight = 4;
constexpr int kSignalBarGap = 2;   // between the button and the bar
// A row with such a bar is taller by it.
constexpr int kSignalRowHeight = kPanelRowHeight + kSignalBarGap + kSignalBarHeight;
// The sections lit: none without a signal, else one for each fifth begun.
int SignalSections(int percent);
// Makes the row kSignalRowHeight tall. The name and the row's other
// buttons keep their place, level with the button over the bar.
void MakeRoomForSignal(const PanelRow& row);
// Adds `button` to the row's line with the bar under it.
void AddButtonOverSignal(const PanelRow& row, const std::string& id,
                         const std::shared_ptr<UltraCanvas::UltraCanvasUIElement>& button, int percent);

// The status line, `width` wide, empty.
std::shared_ptr<UltraCanvas::UltraCanvasLabel> MakePanelMessage(const std::string& id, int width);
// Its text: muted, or in the error colour. The whole text is also the
// line's tooltip, for one longer than five lines.
void SetPanelMessage(UltraCanvas::UltraCanvasLabel& message, const std::string& text, bool error);

} // namespace UltraDesktop
