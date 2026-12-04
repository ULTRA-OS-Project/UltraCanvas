// Apps/UltraDesktop/ui/UltraDesktopWidgetBoard.h
// The widget board: a page of cards over the work area, in a borderless
// window of its own as the Sticker board is - shown and hidden from the
// organiser's widgets button, from the weather panel and from the desktop's
// menu. A bar across the top adds a card (weather, news, share prices, a
// clock), reads everything again and closes the page; the cards follow each
// other in rows, as many to a row as the screen is wide.
//
// Each card is an UltraCanvasCard: the weather at the desktop's place, the
// headlines of one feed (a click opens the article in the browser), the
// prices of a list of shares with the day's change, or the clock. A news and
// a stocks card change what they show in place - an address, a list of
// symbols - and every card can be removed. What the cards show comes from
// the desktop's UltraDesktopWidgetHub; what is on the board is kept in the
// settings (WidgetSettings::board).
// Version: 0.1.1 - WidgetBoardHooks::openSettings (Add widget > Widget settings)
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasContainer.h"

#include <functional>
#include <map>
#include <memory>
#include <string>

namespace UltraCanvas {
    class UltraCanvasButton;
    class UltraCanvasCard;
    class UltraCanvasLabel;
    class UltraCanvasMenu;
    class UltraCanvasTextInput;
}

namespace UltraDesktop {

struct DesktopSettings;
struct DesktopWidget;
class UltraDesktopWidgetHub;

struct WidgetBoardHooks {
    std::function<void()> save;           // the settings changed: write them
    std::function<void()> close;          // the board's close button
    std::function<void()> choosePlace;    // the weather card's Place button
    std::function<void()> openSettings;   // UOS-Settings' Desktop > Widgets page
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
    };

    void BuildBar();
    void StyleBoard();
    CardView MakeCard(const DesktopWidget& widget);
    void FillCard(const DesktopWidget& widget, CardView& view, bool force);
    void FillWeather(CardView& view);
    void FillNews(const DesktopWidget& widget, CardView& view);
    void FillStocks(const DesktopWidget& widget, CardView& view);
    void FillClock(CardView& view);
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
    bool light_ = false;                       // the palette the board was styled for
};

} // namespace UltraDesktop
