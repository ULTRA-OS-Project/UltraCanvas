// Apps/UltraDesktop/ui/UltraDesktopWidgetBoard.h
// The widget board: a page of cards over the work area, in a borderless
// window of its own as the Sticker board is - shown and hidden from the
// organiser's widgets button, from the weather panel and from the desktop's
// menu. A bar across the top adds a card (ULTRA OS News, weather, news, share
// prices, stock indexes, commodities, exchange rates, the radio, the Earth from space, the CO2
// level, a clock, the system monitor, the memory, air quality), reads everything again and closes
// the page; the cards follow each other in rows, as many to a row as the screen is wide.
//
// Each card is an UltraCanvasCard: the weather at the desktop's place, the
// headlines of one feed (a click opens the article in the browser), the
// prices of a list of shares with the day's change, a list of stock indexes
// as values (the level and the day's change) or as graphs (the last month's
// closes as well), switched on the card, commodities in the same two ways,
// each with the unit its price is for, exchange rates in the same two ways
// with a converter (an amount of one currency in each of the others), a picture of the Earth (the sea's
// temperature against normal, which shows El Nino; a day's rain and snow; the
// whole Earth; the Americas), the carbon dioxide in the air with its change
// over a year and ten and the years as a graph, the clock, the system
// monitor (the processor, memory and disk as rings, the processor's load over
// the last two minutes, the network's rates - updated in place every few
// seconds), what the memory is used for (applications, the system and the file
// cache as a line each over the last two minutes, and in figures) or the air
// quality at the weather's place (the index, fine dust, ozone, nitrogen
// dioxide, the UV index and pollen), or ULTRA OS News - the
// project's own posts from the store's server, each with its category and
// day, pinned ones first (a click opens the post) -, or an internet radio: the
// stations of a country or a language or found by name, a click plays one,
// and it goes on playing while the board is hidden, on one card at a time. A stocks card
// changes what it shows in place - a list of symbols -, a news card on a menu
// of feeds by country and language (or by address), an indexes or a
// commodities card on a menu of the best-known ones
// by region or kind (or by symbol), the Earth's on a menu of its pictures, and
// every card can be removed. What the cards show comes from
// the desktop's UltraDesktopWidgetHub; what is on the board is kept in the
// settings (WidgetSettings::board).
//
// The cards follow each other in rows until one is dragged: a press on a
// card's surface (its title, its edges - anywhere a button, a headline or a
// field does not take it) and a move of a few pixels picks the card up, and
// from then on every card stays where it was put (DesktopWidget::x, y),
// overlapping if it is put so. The grip in a card's bottom-right corner sizes
// it (DesktopWidget::width, height); a card given a height scrolls what does
// not fit, and a news card then lists more headlines. A double click on the
// grip gives the card its standard size back; the bar's Arrange puts the
// cards back in rows, at the sizes they have. A card follows the pointer
// freely and settles on a 16 px grid - the board's gap - when it is let go,
// unless Shift is held then. A new card goes to the first free place in sight
// (WidgetSettings::FindPlace), under the others only when there is none.
// Version: 0.13.0 - MakeRoomFor, TakenPlaces: room among the cards for a new one
// Version: 0.12.0 - the Earth card looks back at the pictures kept (UltraDesktopEarthPlayer, SetEarthPeriod)
// Version: 0.11.0 - the radio card (AddRadio, FillRadio, ShowStationMenu)
// Version: 0.10.0 - SetUpFirstBoard; WidgetBoardHooks::setPlace in place of choosePlace: a place is
//                  searched for on the card, and a weather card can have its own (AddPlace);
//                  the clock's designs (ShowClockMenu)
// Version: 0.9.0 - news feeds chosen on a menu by language and country (FeedItems, ShowFeedMenu)
// Version: 0.8.0 - the currencies card (FillCurrencies): exchange rates and a converter
// Version: 0.7.0 - the commodities card (as the stock indexes'), the Earth card (FillEarth) and
//                  the CO2 card (FillCo2)
// Version: 0.6.0 - the stock indexes card (FillIndexes): values or graphs, chosen on a menu
// Version: 0.5.0 - the memory card (BuildMemory, FillMemoryCard)
// Version: 0.4.0 - the ULTRA OS News card (FillUltraNews)
// Version: 0.3.1 - a card moved or sized settles on a 16 px grid on release (Shift: where let go)
// Version: 0.3.0 - the cards dragged to a place of their own and sized at their corner; Arrange
// Version: 0.2.0 - the system monitor and air quality cards; WidgetBoardHooks::traffic
// Version: 0.1.1 - WidgetBoardHooks::openSettings (Add widget > Widget settings)
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasContainer.h"
#include "UltraDesktopPanelWork.h"
#include "UltraDesktopRadio.h"
#include "UltraDesktopSettings.h"
#include "UltraDesktopTraffic.h"

#include <chrono>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {
    class UltraCanvasButton;
    class UltraCanvasCard;
    class UltraCanvasGaugeDiagramElement;
    class UltraCanvasImageElement;
    class UltraCanvasLabel;
    class UltraCanvasMenu;
    class UltraCanvasSegmentedControl;
    class UltraCanvasTextInput;
    struct MenuItemData;
}

namespace UltraDesktop {

struct CurrencyRate;
struct StockQuote;
struct WeatherPlace;
class UltraDesktopEarthPlayer;
class UltraDesktopWidgetHub;
class UsageGraph;

struct WidgetBoardHooks {
    std::function<void()> save;           // the settings changed: write them
    std::function<void()> close;          // the board's close button
    std::function<void(const WeatherPlace&)> setPlace;   // the desktop's place was chosen on a card
    std::function<void()> openSettings;   // UOS-Settings' Desktop > Widgets page
    std::function<TrafficSample()> traffic;   // the network's newest rates (the system monitor)
};

class UltraDesktopWidgetBoard : public UltraCanvas::UltraCanvasContainer {
public:
    UltraDesktopWidgetBoard(const std::string& identifier, DesktopSettings& settings, UltraDesktopWidgetHub& hub,
                            WidgetBoardHooks hooks);
    ~UltraDesktopWidgetBoard() override;

    // A board nobody has opened yet: its cards put where they fill a board of
    // this size, and a news feed and currencies chosen for the desktop's
    // language and region. Does nothing to any other board.
    static void SetUpFirstBoard(WidgetSettings& widgets, float width, float height);

    // The cards again from the settings and the hub: a card added or removed
    // elsewhere, the place or the units changed, the theme changed.
    void Sync();

    // A press on a card that no element of it took: a drag of the card, or
    // of its size at the grip.
    bool OnEvent(const UltraCanvas::UCEvent& event) override;

private:
    struct CardView {
        std::shared_ptr<UltraCanvas::UltraCanvasCard> card;
        std::shared_ptr<UltraCanvas::UltraCanvasContainer> data;    // what the hub's answers fill
        std::shared_ptr<UltraCanvas::UltraCanvasContainer> edit;    // the address / symbols row, hidden
        std::shared_ptr<UltraCanvas::UltraCanvasTextInput> input;
        std::shared_ptr<UltraCanvas::UltraCanvasTextInput> amount;   // currencies: how much is converted
        std::shared_ptr<UltraCanvas::UltraCanvasButton> base;        // currencies: of which one, opens its menu
        std::shared_ptr<UltraCanvas::UltraCanvasImageElement> grip;   // the size grip, bottom right
        std::shared_ptr<UltraCanvas::UltraCanvasSegmentedControl> display;   // indexes, commodities: Values | Graphs; co2: 1880-2026 | 2016-2026; news: how the headlines are shown, as icons beside the buttons
        std::shared_ptr<UltraCanvas::UltraCanvasButton> change;   // indexes, commodities, earth, news, clock: opens the card's menu
        std::shared_ptr<UltraCanvas::UltraCanvasButton> addFeed;   // news: opens the menu of feeds for a card beside it
        std::shared_ptr<UltraCanvas::UltraCanvasButton> play;      // radio: plays and stops
        std::shared_ptr<UltraCanvas::UltraCanvasLabel> station;    // radio: its name, and under it what is on
        std::shared_ptr<UltraCanvas::UltraCanvasLabel> onAir;
        bool playShowsStop = false;
        std::shared_ptr<UltraDesktopEarthPlayer> earth;            // earth: its picture, and the past ones; stays while the card is refilled
        std::shared_ptr<UltraCanvas::UltraCanvasLabel> credit;     // earth: when the picture on show was taken, and by whom
        // weather, air: what the search for a place says, and whether the
        // field for it is open because there is no place yet.
        std::string searchNote;
        bool searchFailed = false;
        bool asksPlace = false;
        std::string kind;
        float inner = 0;          // the width the contents are built for
        float systemWidth = 0;    // the width the system monitor's or the memory's parts were built for
        std::string signature;   // what `data` shows, to rebuild only on a change
        // The system monitor's parts, built once and given new values in
        // place: the processor, memory and disk rings, the load graph and
        // the lines under them. The memory card has a graph and, in `lines`,
        // each part's amount and share.
        std::vector<std::shared_ptr<UltraCanvas::UltraCanvasGaugeDiagramElement>> gauges;
        std::shared_ptr<UsageGraph> graph;
        std::vector<std::shared_ptr<UltraCanvas::UltraCanvasLabel>> lines;
    };

    void BuildBar();
    void StyleBoard();
    CardView MakeCard(const DesktopWidget& widget);
    // True when the card's contents were built again (its size may have changed).
    bool FillCard(const DesktopWidget& widget, CardView& view, bool force);
    // The place under a card's title and what the search for one says; false with none chosen.
    bool FillPlace(const DesktopWidget& widget, CardView& view);
    void FillWeather(const DesktopWidget& widget, CardView& view);
    void FillNews(const DesktopWidget& widget, CardView& view);
    void FillUltraNews(const DesktopWidget& widget, CardView& view);
    void FillStocks(const DesktopWidget& widget, CardView& view);
    // The stock indexes and the commodities cards.
    void FillIndexes(const DesktopWidget& widget, CardView& view);
    void FillCurrencies(const DesktopWidget& widget, CardView& view);
    // The Earth card: its player is built once and given the newest pictures in place.
    bool FillEarth(const DesktopWidget& widget, CardView& view);
    void ShowEarthCredit(const DesktopWidget& widget, CardView& view);
    void EarthShown(const std::string& id);   // its player shows another picture
    void FillCo2(const DesktopWidget& widget, CardView& view);
    // One index or commodity: its name, level and day's change, with the last month under them when `graph`.
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> IndexTile(const std::string& id, const std::string& symbol,
                                                                 float width, bool graph) const;
    // One currency: what the card's amount is in it, the rate and its change of the day.
    CurrencyRate RateOf(const std::string& base, const std::string& code) const;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> CurrencyTile(const std::string& id, const DesktopWidget& widget,
                                                                    const std::string& code, float width,
                                                                    bool graph) const;
    // The converter's line on a new currencies card: the amount and its currency.
    void AddConverter(const DesktopWidget& widget, CardView& view);
    // Where the prices shown came from, as the card's last line.
    void AddPriceSource(CardView& view, const std::vector<std::string>& symbols, const std::string& preferred);
    void FillClock(const DesktopWidget& widget, CardView& view);
    void FillSystem(CardView& view);
    void BuildSystem(CardView& view);
    void FillMemoryCard(CardView& view);
    void BuildMemory(CardView& view);
    void FillAir(const DesktopWidget& widget, CardView& view);
    // The radio card: its player and, in the row of buttons, the volume, the search and the menu.
    void AddRadio(const DesktopWidget& widget, CardView& view);
    void AddRadioActions(const DesktopWidget& widget, CardView& view);
    // The stations it lists (nullptr until they are there), and what its player says.
    const RadioStations* StationsFor(const RadioQuery& query);
    void FillRadio(const DesktopWidget& widget, CardView& view);
    void ShowRadioState(const DesktopWidget& widget, CardView& view);
    void PlayStation(const std::string& id, const RadioStation& station);
    void PlayOrStop(const std::string& id);
    void StopRadio();
    void SetRadioVolume(const std::string& id, float volume, bool save);
    void FindStations(const std::string& id, const std::string& typed);
    void ShowStations(const std::string& id, const std::string& country, const std::string& language,
                      const std::string& search);
    void ShowStationMenu(const std::string& id);
    void ToggleEdit(const std::string& id);
    void ApplyEdit(const std::string& id);
    void AddWidget(const std::string& kind);
    // The card added last, put after the card `after` in the rows.
    void MoveBeside(const std::string& after);
    // Scrolls the board until the card is in view.
    void ShowCard(const std::string& id);
    // A weather card for a place of its own beside the card `after` ("": at the end), open for its name.
    void AddPlace(const std::string& after);
    // Looks for the place typed on a card; one match is taken, of several a menu asks which.
    void SearchPlace(const std::string& id);
    void ShowPlaceMenu(const std::string& id, const std::vector<WeatherPlace>& places);
    void SetPlace(const std::string& id, const WeatherPlace& place);
    // The feeds the board offers: the reader's country and language, every country by its part of the
    // world, every language, and "Other address..." under them. `current` is marked ("": there is
    // none to mark). `choose` is given the feed's address, "" for another one.
    std::vector<UltraCanvas::MenuItemData> FeedItems(const std::string& current,
                                                     std::function<void(const std::string& address)> choose);
    // Those as the menu of a news card: for the card itself, or for `another` beside it.
    void ShowFeedMenu(const std::string& id, bool another);
    void SetFeed(const std::string& id, const std::string& address);
    // A news card of the feed at `address` beside the card `after` ("": at the end); with no address,
    // open for one.
    void AddFeed(const std::string& after, const std::string& address);
    void RemoveWidget(const std::string& id);
    void ShowAddMenu();
    // The indexes and the commodities card's menu: the best-known ones by region or kind, ticked
    // where the card shows them.
    void ShowSymbolMenu(const std::string& id);
    void ShowSymbol(const std::string& id, const std::string& symbol, bool show);
    // The converter's menu: the currency the card's amount is of.
    void ShowBaseMenu(const std::string& id);
    void SetBase(const std::string& id, const std::string& code);
    void SetAmount(const std::string& id, double amount);
    void SaveAmount();
    // The Earth card's menu: its pictures, how far back it looks, and the one shown in a larger size
    // in the browser.
    void ShowEarthMenu(const std::string& id);
    void SetEarthPeriod(const std::string& id, const std::string& period);
    // The clock card's menu: its designs.
    void ShowClockMenu(const std::string& id);
    void SetDisplay(const std::string& id, const std::string& display);
    void Later(std::function<void()> task);

    // The card's place (in the rows, or its own) and size from its settings.
    void SizeCard(const DesktopWidget& widget, CardView& view);
    // On a board whose cards have places of their own, a card that has none
    // (just added) gets a free spot.
    bool PlaceNewCards();
    // Before a card of `kind` is added: a board in rows whose end is out of
    // sight, but with room for it among the cards in sight, leaves the rows, so
    // that PlaceNewCards puts it there.
    void MakeRoomFor(const std::string& kind);
    // The places of the cards on the board, in the settings' order.
    std::vector<WidgetSettings::CardRect> TakenPlaces() const;
    // Where the rows put a card, on the grid.
    UltraCanvas::Point2Df PlaceInRows(const CardView& view) const;
    // Every card keeps the place the rows gave it: the first drag.
    void FreeCards();
    // The cards back in rows (the bar's Arrange).
    void ArrangeCards();
    // The card under a point in the window, and whether the point is on its grip.
    std::string CardAt(const UltraCanvas::Point2Df& inWindow, bool& onGrip) const;
    // The width the cards can use, inside the board's padding.
    float BoardWidth() const;
    // The height of the board in sight; 0 before it is laid out.
    float BoardHeight() const;

    // A card being dragged or sized.
    struct CardDrag {
        enum class Mode { Idle, Pending, Move, Resize };
        Mode mode = Mode::Idle;
        bool grip = false;              // pressed on the size grip: a Pending press sizes
        std::string id;
        UltraCanvas::Point2Df anchor;   // where the press was, in the window
        UltraCanvas::Rect2Df start;     // the card's place and size then, on the board
    };
    CardDrag drag_;
    int topZ_ = 0;   // the card picked up last is drawn over the others

    DesktopSettings& settings_;
    UltraDesktopWidgetHub& hub_;
    WidgetBoardHooks hooks_;
    UltraDesktopPanelWork work_;   // the search for a place
    int listener_ = 0;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> bar_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> title_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> addButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> cards_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> empty_;
    std::shared_ptr<UltraCanvas::UltraCanvasMenu> menu_;
    std::map<std::string, CardView> views_;   // by DesktopWidget::id
    // The ULTRA OS News covers, decoded once, by their address.
    std::map<std::string, std::shared_ptr<UltraCanvas::UCImage>> newsCovers_;
    std::vector<std::string> order_;          // the ids in the order cards_ holds them
    bool light_ = false;                       // the palette the board was styled for
    bool amountUnsaved_ = false;               // an amount typed since the settings were written
    bool laidOut_ = false;                     // cards_ has been filled once
    // The radio's lists of stations, asked for once each while the board is there.
    struct StationList {
        RadioQuery query;
        bool here = false;                     // the answer has come
        std::chrono::steady_clock::time_point when;
        RadioStations stations;
    };
    std::vector<StationList> stationLists_;
    std::string radioCard_;                    // the card the player plays for
    // False once the board is gone: the player's threads may still have posted something.
    std::shared_ptr<bool> radioAlive_ = std::make_shared<bool>(true);
    std::unique_ptr<RadioPlayer> radio_;       // the last member: its threads end before the others go
};

} // namespace UltraDesktop
