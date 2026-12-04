// Apps/UltraDesktop/ui/UltraDesktopWeatherPanel.h
// The weather panel: what a click on the bar's weather opens. The place and
// the reading now, the week ahead, and what can be set: the place (found by
// name through the weather service's place search), °C or °F, whether the
// weather shows on the bar, and a button on to the widget board.
//
// It shows what the desktop's UltraDesktopWidgetHub holds and is filled
// again whenever the hub has a new answer; the choices go back through the
// hooks, which save the settings.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraDesktopPanelWork.h"
#include "UltraDesktopPopupPanel.h"
#include "UltraDesktopWidgetFeeds.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {
    class UltraCanvasContainer;
    class UltraCanvasLabel;
    class UltraCanvasTextInput;
}

namespace UltraDesktop {

struct DesktopSettings;
class UltraDesktopWidgetHub;

struct WeatherPanelHooks {
    std::function<void(const WeatherPlace&)> setPlace;
    std::function<void(const std::string&)> setUnits;   // "metric" | "imperial"
    std::function<void(bool)> showOnBar;
    std::function<void()> openBoard;
};

class UltraDesktopWeatherPanel : public UltraDesktopPopupPanel {
public:
    UltraDesktopWeatherPanel(const DesktopSettings& settings, UltraDesktopWidgetHub& hub, WeatherPanelHooks hooks);
    ~UltraDesktopWeatherPanel() override;

protected:
    void Build(UltraCanvas::UltraCanvasWindow& window) override;
    void Unbuild() override;

private:
    void Fill();                 // the body again, from the hub
    void StartSearch();
    void ShowResults();
    void Later(std::function<void()> task);

    const DesktopSettings& settings_;
    UltraDesktopWidgetHub& hub_;
    WeatherPanelHooks hooks_;
    UltraDesktopPanelWork work_;
    int listener_ = 0;

    std::shared_ptr<UltraCanvas::UltraCanvasLabel> place_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> searchRow_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> search_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> body_;
    bool searching_ = false;     // the search row is open
    bool searchBusy_ = false;
    std::string searchError_;
    std::vector<WeatherPlace> results_;
    bool haveResults_ = false;
};

} // namespace UltraDesktop
