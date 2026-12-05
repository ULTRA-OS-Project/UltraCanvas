// Apps/UltraDesktop/ui/UltraDesktopWidgetBoard.h
// The widget board: a page of cards over the work area, in a borderless
// window of its own as the Sticker board is - shown and hidden from the
// organiser's widgets button, from the weather panel and from the desktop's
// menu. A bar across the top adds a card (weather, news, share prices, a
// clock, the system monitor, air quality), reads everything again and closes
// the page; the cards follow each other in rows, as many to a row as the
// screen is wide.
//
// Each card is an UltraCanvasCard: the weather at the desktop's place, the
// headlines of one feed (a click opens the article in the browser), the
// prices of a list of shares with the day's change, the clock, the system
// monitor (the processor, memory and disk as rings, the processor's load over
// the last two minutes, the network's rates - updated in place every few
// seconds) or the air quality at the weather's place (the index, fine dust,
// ozone, nitrogen dioxide, the UV index and pollen). A news and
// a stocks card change what they show in place - an address, a list of
// symbols - and every card can be removed. What the cards show comes from
// the desktop's UltraDesktopWidgetHub; what is on the board is kept in the
// settings (WidgetSettings::board).
// Version: 0.2.0 - the system monitor and air quality cards; WidgetBoardHooks::traffic
// Version: 0.1.1 - WidgetBoardHooks::openSettings (Add widget > Widget settings)
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasContainer.h"
#include "UltraDesktopTraffic.h"

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {
    class UltraCanvasButton;
    class UltraCanvasCard;
    class UltraCanvasGaugeDiagramElement;
    class UltraCanvasLabel;
    class UltraCanvasMenu;
    class UltraCanvasTextInput;
}

namespace UltraDesktop {

struct DesktopSettings;
struct DesktopWidget;
class UltraDesktopWidgetHub;
class UsageGraph;

struct WidgetBoardHooks {
    std::function<void()> save;           // the settings changed: write them
    std::function<void()> close;          // the board's close button
    std::function<void()> choosePlace;    // the weather card's Place button
    std::function<void()> openSettings;   // UOS-Settings' Desktop > Widgets page
    std::function<TrafficSample()> traffic;   // the network's newest rates (the system monitor)
};

class UltraDesktopWidgetBoard : public UltraCanvas::UltraCanvasContainer {
public:
    UltraDesktopWidgetBoard(const std::string& identifier, DesktopSettings& settings, UltraDesktopWidgetHub& hub,
                            WidgetBoardHooks hooks);
    ~UltraDesktopWidgetBoard() override;

    // The cards again from the settings and the hub: a card added or removed
    // elsewhere, the place or the units changed, the theme changed.
    void Sync();

private:
    struct CardView {
        std::shared_ptr<UltraCanvas::UltraCanvasCard> card;
        std::shared_ptr<UltraCanvas::UltraCanvasContainer> data;    // what the hub's answers fill
        std::shared_ptr<UltraCanvas::UltraCanvasContainer> edit;    // the address / symbols row, hidden
        std::shared_ptr<UltraCanvas::UltraCanvasTextInput> input;
        std::string kind;
        std::string signature;   // what `data` shows, to rebuild only on a change
        // The system monitor's parts, built once and given new values in
        // place: the processor, memory and disk rings, the load graph and
        // the lines under them.
        std::vector<std::shared_ptr<UltraCanvas::UltraCanvasGaugeDiagramElement>> gauges;
        std::shared_ptr<UsageGraph> graph;
        std::vector<std::shared_ptr<UltraCanvas::UltraCanvasLabel>> lines;
    };

    void BuildBar();
    void StyleBoard();
    CardView MakeCard(const DesktopWidget& widget);
    // True when the card's contents were built again (its size may have changed).
    bool FillCard(const DesktopWidget& widget, CardView& view, bool force);
    void FillWeather(CardView& view);
    void FillNews(const DesktopWidget& widget, CardView& view);
    void FillStocks(const DesktopWidget& widget, CardView& view);
    void FillClock(CardView& view);
    void FillSystem(CardView& view);
    void BuildSystem(CardView& view);
    void FillAir(CardView& view);
    void ToggleEdit(const std::string& id);
    void ApplyEdit(const std::string& id);
    void AddWidget(const std::string& kind);
    void RemoveWidget(const std::string& id);
    void ShowAddMenu();
    void Later(std::function<void()> task);

    DesktopSettings& settings_;
    UltraDesktopWidgetHub& hub_;
    WidgetBoardHooks hooks_;
    int listener_ = 0;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> bar_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> title_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> addButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> cards_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> empty_;
    std::shared_ptr<UltraCanvas::UltraCanvasMenu> menu_;
    std::map<std::string, CardView> views_;   // by DesktopWidget::id
    std::vector<std::string> order_;          // the ids in the order cards_ holds them
    bool light_ = false;                       // the palette the board was styled for
    bool laidOut_ = false;                     // cards_ has been filled once
};

} // namespace UltraDesktop
