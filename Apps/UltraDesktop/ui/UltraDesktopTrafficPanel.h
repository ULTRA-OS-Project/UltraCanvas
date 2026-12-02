// Apps/UltraDesktop/ui/UltraDesktopTrafficPanel.h
// The traffic panel: what a click on the info panel's download or upload
// icon opens - the rate in each direction now, a graph of both over the last
// 15, 30, 60 or 120 minutes (chosen on the panel, kept in the settings) and a
// button on to UltraNetMonitor. The history is the desktop's own
// (TrafficHistory, a sample per device poll), so the graph starts where the
// desktop did.
// Version: 0.3.0 - the totals of the span under the two rates
// Version: 0.2.0 - SetSpan
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraDesktopPopupPanel.h"
#include "UltraDesktopTraffic.h"
#include "UltraCanvasTimer.h"

#include <functional>
#include <memory>

namespace UltraCanvas {
    class UltraCanvasLabel;
    class UltraCanvasSegmentedControl;
}

namespace UltraDesktop {

class TrafficGraph;

class UltraDesktopTrafficPanel : public UltraDesktopPopupPanel {
public:
    // `history`: the desktop's samples, asked for at each refresh.
    // `minutes`: the span shown first. `onSpan`: another span was chosen.
    // `onMonitor`: the button on to UltraNetMonitor.
    UltraDesktopTrafficPanel(std::function<const TrafficHistory&()> history, int minutes,
                             std::function<void(int)> onSpan, std::function<void()> onMonitor);
    ~UltraDesktopTrafficPanel() override;

    // A new sample is in: an open panel shows it.
    void Refresh();
    // The span was chosen elsewhere (UOS-Settings): an open panel shows it
    // now, a closed one at its next opening.
    void SetSpan(int minutes);

protected:
    void Build(UltraCanvas::UltraCanvasWindow& window) override;
    void Unbuild() override;

private:
    std::function<const TrafficHistory&()> history_;
    int minutes_;
    std::function<void(int)> onSpan_;
    std::function<void()> onMonitor_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> down_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> up_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> downTotal_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> upTotal_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> peak_;
    std::shared_ptr<TrafficGraph> graph_;
    std::shared_ptr<UltraCanvas::UltraCanvasSegmentedControl> spans_;
};

} // namespace UltraDesktop
