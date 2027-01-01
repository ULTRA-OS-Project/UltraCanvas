// Apps/UltraDesktop/ui/UltraDesktopWidgetBoard.cpp
// The widget board. See the header.
// Version: 0.18.1 - the corners are the theme's
// Version: 0.18.0 - a new card goes where there is room in sight, on a board in rows too (MakeRoomFor,
//                  WidgetSettings::FindPlace); the radio's stations of a country in one language
// Version: 0.17.2 - a card's scrollbar is the theme's
// Version: 0.17.1 - a click on the Earth card's picture opens the large one in UltraViewer, and so does its
//                  menu, which opened the browser
// Version: 0.17.0 - the Earth card keeps its pictures: a slider over the last day, week or month, played as
//                  a movie on the card and saved as one (UltraDesktopEarthPlayer)
// Version: 0.16.0 - the clock card draws the framework's clock designs (GaugeClockDesign), with or without
//                  the seconds
// Version: 0.15.0 - the radio card (AddRadio, FillRadio): the stations of a country or a language, or found
//                  by name, played on the card; news feeds of every country, chosen by its part of
//                  the world or by language
// Version: 0.14.0 - the first board laid out for the screen, with a news feed of the reader's language and
//                  country; the bar's and the cards' buttons as pictures; a weather card for each
//                  place, searched for on the card; the clock's designs on a menu; the size grip shows
//                  the diagonal pointer over all the corner that sizes the card
// Version: 0.13.0 - news feeds chosen on a menu, by language and country: for a new card, for one
//                  beside another and for the card itself; any other feed by its address
// Version: 0.12.0 - the currencies card: exchange rates as values or graphs, and an amount of one
//                  currency in each of the others, reckoned as it is typed
// Version: 0.11.0 - the news card: the logo of the feed's website at its top, icons that switch between
//                  short headlines, whole ones and whole ones with their text, and Add feed, which puts
//                  another news card beside it; every card is removed with a wastebasket
// Version: 0.10.2 - the space around a globe on the Earth card is black (EarthImage)
// Version: 0.10.1 - the Earth card's credit asks for the view it shows, not for its service
// Version: 0.10.0 - the Earth over Europe and Africa and over Asia and Australia; a text too long for
//                  its place is drawn smaller, not cut
// Version: 0.9.0 - the CO2 card's every year since 1880, or the last years with the seasons
// Version: 0.8.0 - the commodities card, which is the stock indexes' with units; the Earth card: a
//                  picture from NASA chosen on a menu; the CO2 card
// Version: 0.7.0 - the stock indexes card: values or graphs, switched on the card; the indexes
//                  ticked on a menu by region, any other by its symbol
// Version: 0.6.0 - the memory card: what the memory is used for, a line each for applications,
//                  the system and the file cache, and the figures under them
// Version: 0.5.0 - the ULTRA OS News card: a pinned post's cover beside its title
// Version: 0.4.0 - the ULTRA OS News card: the project's posts from the store's server, each with
//                  its category and day, pinned ones first; "All news" opens the news page
// Version: 0.3.1 - a card moved or sized settles on a 16 px grid, the board's gap, when it is
//                  released (Shift held then: where it was let go);
//                  the standard card is 336 px wide, 21 steps of it, so the rows sit on the grid
// Version: 0.3.0 - a card is dragged to a place of its own and sized at its corner grip; the
//                  contents follow the card's width, a card given a height scrolls them; Arrange
// Version: 0.2.1 - the cards' rows packed at the top: with few cards the board shared its
//                  empty height out among the rows, opening gaps between them
// Version: 0.2.0 - the system monitor card (rings, a load graph, updated in place) and the air quality
//                  card; the cards are put back on the board only when their order changed
// Version: 0.1.1 - the stocks card names the source its prices came from (Yahoo Finance, Finnhub)
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopWidgetBoard.h"
#include "UltraDesktopToolbarClock.h"   // TodayInWords
#include "UltraDesktopCountries.h"
#include "UltraDesktopCurrencies.h"
#include "UltraDesktopEarthPlayer.h"
#include "UltraDesktopNewsSources.h"
#include "UltraDesktopPanelTheme.h"
#include "UltraDesktopRadio.h"
#include "UltraDesktopSettings.h"
#include "UltraDesktopWidgetHub.h"
#include "UltraDesktopWidgetViews.h"
#include "UltraDesktopSystemReading.h"

#include "Plugins/Diagrams/UltraCanvasGaugeDiagramElement.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasCard.h"
#include "UltraCanvasImageElement.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasSegmentedControl.h"
#include "UltraCanvasSeparator.h"
#include "UltraCanvasSlider.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasTheme.h"   // Contrast
#include "UltraCanvasConfig.h"  // GetResourcesDir
#include "UltraCanvasUtils.h"   // OpenURL, NormalizePath
#include "UltraCanvasWindow.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <iterator>
#include <optional>
#include <set>
#include <sstream>

using namespace UltraCanvas;

namespace UltraDesktop {

namespace {

// The grid a card is moved and sized on: the board's gap and padding, so a
// card put next to another leaves the gap the rows leave. The standard width
// is a whole number of steps (21), so the rows' cards sit on it too and a
// card made two columns wide (688) lines up with two in a row.
constexpr float kGrid = WidgetSettings::kCardGrid;
constexpr float kCardWidth = WidgetSettings::kCardWidth;
constexpr float kCardPadding = 24;              // CardStyle::padding on both sides
constexpr float kBarHeight = 52;
constexpr float kBoardPadding = 16;
constexpr size_t kHeadlines = 8;
constexpr size_t kHeadlinesWithText = 5;        // each with the text under it
constexpr size_t kHeadlinesTall = 30;           // a card given a height scrolls the rest
constexpr float kSiteLogo = 28;                 // a feed's site's logo, with the tile behind it
// A card's size as it can be dragged: narrow enough for a column of small
// cards, tall enough for its title and its buttons.
constexpr float kMinCardWidth = 240;
constexpr float kMaxCardWidth = 1400;
constexpr float kMinCardHeight = 160;
constexpr float kMaxCardHeight = 2000;
constexpr float kGripReach = 17;                // the size grip: how near the corner a press sizes the card
constexpr float kGripInset = 3;                 // its picture's distance from the card's edges
constexpr float kBarButton = 32;
constexpr float kCardButton = 28;
constexpr float kMemoryShareWidth = 280;        // the memory card's rows leave the share out below it
constexpr float kIndexTileWidth = 280;          // a wider card puts the indexes side by side
constexpr float kIndexGap = 6;
constexpr size_t kMaxIndexes = 30;
constexpr size_t kCountriesInOneMenu = 8;       // a language's feeds: more countries are submenus
constexpr size_t kStations = 8;                 // on a radio card as tall as what it shows
constexpr float kStationRow = 28;
constexpr size_t kLanguagesOfCountry = 6;       // on the radio's menu; the others are in a submenu
constexpr float kPlayButton = 40;
constexpr auto kStationsAgain = std::chrono::seconds(60);   // a list that did not come is asked for again
constexpr float kDragThreshold = 4;             // a press moves this far before the card follows

float Snap(float value) { return std::round(value / kGrid) * kGrid; }

float CardWidthOf(const DesktopWidget& widget) {
    return widget.width > 0 ? std::clamp(widget.width, kMinCardWidth, kMaxCardWidth) : kCardWidth;
}

// The board's ground: a shade off the panels' own, so the cards stand out.
Color BoardGround() { return PanelColors().light ? Color(226, 228, 234) : Color(14, 14, 16); }

std::string KindTitle(const std::string& kind) {
    if (kind == "weather") return Tr("Weather");
    if (kind == "news") return Tr("News");
    if (kind == "stocks") return Tr("Share prices");
    if (kind == "indexes") return Tr("Stock indexes");
    if (kind == "commodities") return Tr("Commodities");
    if (kind == "currencies") return Tr("Exchange rates");
    if (kind == "earth") return Tr("Earth");
    if (kind == "co2") return Tr("CO₂ in the air");
    if (kind == "system") return Tr("System monitor");
    if (kind == "memory") return Tr("Memory");
    if (kind == "air") return Tr("Air quality");
    if (kind == "ultranews") return Tr("ULTRA OS News");
    if (kind == "radio") return Tr("Radio");
    return Tr("Clock");
}

std::shared_ptr<UltraCanvasLabel> Line(const std::string& id, const std::string& text, float width, float height,
                                       float size, const Color& color) {
    auto label = CreateLabel(id, 0, 0, width, height, text);
    label->SetFontSize(size);
    // A text too long for its place in this language is smaller, not cut.
    label->SetMinFontSize(std::max(6.5f, size * 0.7f));
    label->SetTextColor(color);
    label->SetPadding(0);
    label->layoutItem.SetFlexShrink(0.0f);
    return label;
}

std::shared_ptr<UltraCanvasLabel> Note(const std::string& id, const std::string& text, float width,
                                       bool error = false) {
    // As many lines as it takes: an error quotes the network's own words, and a
    // narrow card or another language needs a line more.
    auto label = Line(id, text, width, 34, 9.5f, error ? PanelColors().error : PanelColors().muted);
    label->SetWrap(TextWrap::WrapWord);
    label->size.height = CSSLayout::Dimension::Auto();
    CSSLayout::BoxConstraints limits;
    limits.minHeight = CSSLayout::Dimension::Px(34);
    label->boxConstraints = limits;
    return label;
}

std::shared_ptr<UltraCanvasContainer> Row(const std::string& id, float height) {
    auto row = CreateContainer(id, 0, 0, 0, height);
    row->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(height));
    row->layout.SetFlexRow().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    row->layoutItem.SetFlexShrink(0.0f);
    return row;
}

// A figure behind a reading: what it is, and how much.
std::shared_ptr<UltraCanvasContainer> FigureRow(const std::string& id, const std::string& name,
                                                const std::string& value, const std::string& tip,
                                                const Color& valueColor, float valueWidth = 120) {
    const PanelPalette& colors = PanelColors();
    auto line = Row(id, 24);
    line->SetBackgroundColor(colors.row);
    line->SetBorders(0, Colors::Transparent, ThemeRadius::Control);
    line->SetPadding(2, 8);
    auto label = Line(id + ".Name", name, 180, 18, 9.5f, colors.text);
    label->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f);
    line->AddChild(label);
    auto amount = Line(id + ".Value", value, valueWidth, 18, 9.5f, valueColor);
    amount->SetAlignment(TextAlignment::Right);
    line->AddChild(amount);
    if (!tip.empty()) line->SetTooltip(tip);
    return line;
}

// The cards that show prices as values or as graphs: what differs between
// stock indexes, commodities and currencies is what is on the menu.
bool ShowsMarkets(const std::string& kind) {
    return kind == "indexes" || kind == "commodities" || kind == "currencies";
}

// Where the prices of such a card go, and how wide each is: under each other
// in a standard card, side by side in a wide one.
std::pair<std::shared_ptr<UltraCanvasContainer>, float> MarketTiles(const std::string& id, float inner) {
    // `inner` leaves the card's padding out but not its border: a pixel too
    // many would put the last one of each row on a row of its own.
    const float room = inner - 2;
    const float columns = std::max(1.0f, std::floor((room + kIndexGap) / (kIndexTileWidth + kIndexGap)));
    auto tiles = CreateContainer(id, 0, 0, 0, 0);
    tiles->layout.SetFlexRow()
            .SetFlexWrap(CSSLayout::FlexWrap::Wrap)
            .SetFlexGap(kIndexGap)
            .SetFlexAlignItems(CSSLayout::AlignItems::Start)
            .SetFlexAlignContent(CSSLayout::AlignContent::Start);
    tiles->layoutItem.SetFlexShrink(0.0f);
    return {tiles, std::floor((room - (columns - 1) * kIndexGap) / columns)};
}

// One price on such a card: a tile in the row's colour, under or beside the others.
std::shared_ptr<UltraCanvasContainer> MarketTile(const std::string& id, float width, const std::string& tip) {
    auto tile = CreateContainer(id, 0, 0, 0, 0);
    tile->SetElementSize(CSSLayout::Dimension::Px(width), CSSLayout::Dimension::Auto());
    tile->layout.SetFlexColumn().SetFlexGap(2).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    tile->layoutItem.SetFlexShrink(0.0f);
    tile->SetBackgroundColor(PanelColors().row);
    tile->SetBorders(0, Colors::Transparent, ThemeRadius::Control);
    tile->SetPadding(4, 8);
    tile->SetTooltip(tip);
    return tile;
}

// A line of a tile: a text at each end, the right one `rightWidth` wide (left out when empty).
std::shared_ptr<UltraCanvasLabel> AddPair(UltraCanvasContainer& tile, const std::string& id, float inner,
                                          const std::string& left, const std::string& right, float rightWidth,
                                          float height, float size, const Color& leftColor, const Color& rightColor) {
    auto line = Row(id, height);
    auto first = Line(id + ".Left", left, inner - rightWidth - 8, height, size, leftColor);
    first->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f);
    line->AddChild(first);
    if (!right.empty()) {
        auto second = Line(id + ".Right", right, rightWidth, height, size, rightColor);
        second->SetAlignment(TextAlignment::Right);
        line->AddChild(second);
    }
    tile.AddChild(line);
    return first;
}

// The currency a card's amount is of.
std::string BaseOf(const DesktopWidget& widget) { return widget.base.empty() ? "EUR" : widget.base; }

// "267.60 USD"; and "US dollar (USD)", or the code of one without a name here.
std::string AmountOf(double amount, int places, const std::string& code) {
    return UltraLocalisation::FormatNumber(amount, places) + " " + code;
}
std::string CurrencyWithCode(const std::string& code) {
    const std::string name = CurrencyName(code);
    return name.empty() || name == code ? code : name + " (" + code + ")";
}

// "1880–2026", in any language.
std::string YearSpan(const std::string& first, const std::string& last) { return first + "–" + last; }

// The two ways a card can be shown, switched at its top: what the settings
// call each, and its name; none for a card that has one way, or a menu.
std::vector<std::pair<std::string, std::string>> DisplayChoices(const std::string& kind) {
    if (ShowsMarkets(kind)) return {{"values", Tr("Values")}, {"graphs", Tr("Graphs")}};
    if (kind == "co2") {
        // NOAA's file of the days goes back ten years (FillCo2 says which when it is read).
        const std::chrono::year_month_day today{
                std::chrono::floor<std::chrono::days>(std::chrono::system_clock::now())};
        const int year = static_cast<int>(today.year());
        return {{"history", YearSpan(std::to_string(kCo2FirstYear), std::to_string(year))},
                {"recent", YearSpan(std::to_string(year - 10), std::to_string(year))}};
    }
    return {};
}

// How a news card can show its headlines: what the settings call each, the
// icon that stands for it beside the card's buttons, and what the icon says.
struct NewsDisplay {
    const char* id;
    const char* icon;
    std::string name;
};

std::vector<NewsDisplay> NewsDisplays() {
    return {{"short", "news-short.svg", Tr("Short headlines, two lines at most")},
            {"full", "news-full.svg", Tr("Whole headlines")},
            {"summary", "news-summary.svg", Tr("Whole headlines with the text under them")}};
}

// A picture (media/icons/<icon>) in place of a button's words, which its
// tooltip says.
void ShowIcon(UltraCanvasButton& button, const std::string& icon, int size, const std::string& tip) {
    button.SetIcon(NormalizePath(GetResourcesDir() + "media/icons/" + icon));
    button.SetIconSize(size, size);
    button.SetUseIconAsMask(true);   // in the colour the button's words would have
    button.SetTooltip(tip);
    button.SetAccessibleName(tip.substr(0, tip.find('\n')));
}

std::shared_ptr<UltraCanvasButton> AddIconButton(UltraCanvasCard& card, const std::string& id, const std::string& icon,
                                                 const std::string& tip, std::function<void()> onClick) {
    auto button = card.AddActionButton(id, std::string(), std::move(onClick), kCardButton);
    ShowIcon(*button, icon, 16, tip);
    return button;
}

// The round button that puts another card of the same kind beside this one.
std::shared_ptr<UltraCanvasButton> AddPlusButton(UltraCanvasCard& card, const std::string& id, const std::string& tip,
                                                 std::function<void()> onClick) {
    auto button = AddIconButton(card, id, "smarthome/plus.svg", tip, std::move(onClick));
    ButtonStyle style = button->GetStyle();
    style.cornerRadius = kCardButton / 2;
    button->SetStyle(style);
    button->SetFollowTheme(true);   // the theme's colours, this shape
    return button;
}

// The language a tag means as the radio's directory takes it: "pt-BR" is looked for as it is, then as "pt".
std::string RadioLanguageOf(const std::string& tag) {
    const NewsLanguage* language = FindNewsLanguage(tag);
    return language && IsRadioLanguage(language->tag) ? language->tag : std::string();
}

// What a card shows at first, chosen for who reads it: the feed of the
// desktop's language and country, what is paid with there in the six
// currencies the world trades most (itself left out where it is one), and the
// best-known of the others.
void FillFirstContents(DesktopWidget& widget) {
    const std::string locale = UltraLocalisation::CurrentFormats().tag;
    if (widget.kind == "news" && widget.feed.empty()) {
        widget.feed = FirstNewsSource(UltraLocalisation::CurrentLanguage(), locale).address;
    }
    if (widget.kind == "radio") {
        widget.country = RegionOfLocale(locale);
        if (widget.country.empty()) widget.language = RadioLanguageOf(UltraLocalisation::CurrentLanguage());
    }
    if (!widget.symbols.empty()) return;
    if (widget.kind == "stocks") widget.symbols = {"AAPL", "MSFT"};
    if (widget.kind == "indexes") widget.symbols = {"^GSPC", "^IXIC", "^GDAXI", "^FTSE", "^N225"};
    if (widget.kind == "commodities") widget.symbols = {"GC=F", "SI=F", "PL=F", "HG=F", "CL=F", "BZ=F"};
    if (widget.kind == "currencies") {
        widget.base = CurrencyOfLocale(locale);
        widget.symbols = {"USD", "EUR", "GBP", "CHF", "JPY", "CNY"};
    }
}

// Every country as a menu item, on a submenu for its part of the world.
std::vector<MenuItemData> CountriesByPart(std::function<MenuItemData(const Country&)> item) {
    std::vector<MenuItemData> parts;
    for (const WorldPart part : WorldParts()) {
        parts.push_back(MenuItemData::Submenu(WorldPartName(part), [item, part]() {
            std::vector<MenuItemData> in;
            for (const Country& country : Countries()) {
                if (country.part == part) in.push_back(item(country));
            }
            return in;
        }));
    }
    return parts;
}

// Whether a card reads something of a place, and which: its own, or the desktop's.
bool HasPlace(const std::string& kind) { return kind == "weather" || kind == "air"; }
const std::string& PlaceNameOf(const DesktopWidget& widget, const WidgetSettings& settings) {
    return widget.ownPlace ? widget.placeName : settings.placeName;
}

// A headline is a button: a click opens the article in the browser.
std::shared_ptr<UltraCanvasButton> Headline(const std::string& id, const std::string& title, const std::string& link,
                                            const std::string& tip, float width) {
    const PanelPalette& colors = PanelColors();
    auto headline = CreateButton(id, 0, 0, width, 40, title);
    ButtonStyle style = headline->GetStyle();
    style.normalColor = colors.panel;
    style.hoverColor = colors.raisedHover;
    style.pressedColor = colors.raised;
    style.normalTextColor = colors.link;
    style.hoverTextColor = colors.linkHover;
    style.pressedTextColor = colors.linkHover;
    style.borderWidth = 0;
    style.cornerRadius = ThemeRadius::Control;
    style.fontSize = 10.5f;
    style.textAlign = TextAlignment::Left;
    style.wrap = TextWrap::WrapWord;
    headline->SetStyle(style);
    headline->SetGrowToFitText(false);
    headline->layoutItem.SetFlexShrink(0.0f);
    headline->SetTooltip(tip.empty() ? link : tip);
    headline->onClick = [link]() {
        if (!link.empty()) OpenURL(link);
    };
    headline->SetDisabled(link.empty());
    return headline;
}

// What to put behind a site's logo so that it can be seen on `card`: a dark
// drawing on nothing, made for a white page, gets a light tile on a dark
// card, a white one a dark tile on a light card. Transparent for a logo that
// stands out by itself or brings a ground of its own.
Color LogoTile(UCImage& logo, const Color& card) {
    constexpr int kSample = 32;
    const auto pixels = logo.GetPixmap(kSample, kSample, ImageFitMode::Fill, 1.0f);
    if (!pixels || !pixels->IsValid()) return Colors::Transparent;
    const int width = pixels->GetWidth(), height = pixels->GetHeight();
    uint64_t red = 0, green = 0, blue = 0, alpha = 0;   // the colours are multiplied by their alpha already
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const uint32_t pixel = pixels->GetPixel(x, y);
            alpha += pixel >> 24;
            red += (pixel >> 16) & 0xFF;
            green += (pixel >> 8) & 0xFF;
            blue += pixel & 0xFF;
        }
    }
    const uint64_t whole = uint64_t(255) * width * height;
    if (alpha == 0 || alpha > whole * 95 / 100) return Colors::Transparent;
    const Color drawn(static_cast<uint8_t>(std::min<uint64_t>(red * 255 / alpha, 255)),
                      static_cast<uint8_t>(std::min<uint64_t>(green * 255 / alpha, 255)),
                      static_cast<uint8_t>(std::min<uint64_t>(blue * 255 / alpha, 255)));
    if (UltraCanvasTheme::Contrast(drawn, card) >= 2.5) return Colors::Transparent;
    return UltraCanvasTheme::Luminance(card) < 0.18 ? Color(244, 246, 248) : Color(48, 52, 58);
}

struct SymbolGroup {
    std::string title;
    std::vector<std::pair<std::string, std::string>> entries;   // the symbol and its name
};

std::vector<SymbolGroup> SymbolGroups(const std::string& kind) {
    std::vector<SymbolGroup> groups;
    if (kind == "commodities") {
        using Group = Commodity::Group;
        for (const auto& [group, title] : {std::pair<Group, std::string>{Group::Metals, Tr("Metals")},
                                           std::pair<Group, std::string>{Group::Energy, Tr("Energy")},
                                           std::pair<Group, std::string>{Group::Crops, Tr("Crops")}}) {
            SymbolGroup list{title, {}};
            for (const Commodity& commodity : Commodities()) {
                if (commodity.group == group) list.entries.emplace_back(commodity.symbol, CommodityName(commodity.symbol));
            }
            groups.push_back(std::move(list));
        }
        return groups;
    }
    if (kind == "currencies") {
        using Region = Currency::Region;
        for (const auto& [region, title] :
             {std::pair<Region, std::string>{Region::Americas, Tr("Americas")},
              std::pair<Region, std::string>{Region::Europe, Tr("Europe")},
              std::pair<Region, std::string>{Region::AsiaPacific, Tr("Asia and Pacific")},
              std::pair<Region, std::string>{Region::MiddleEastAfrica, Tr("Middle East and Africa")},
              std::pair<Region, std::string>{Region::Crypto, Tr("Cryptocurrencies")}}) {
            SymbolGroup list{title, {}};
            for (const Currency& currency : Currencies()) {
                if (currency.region == region) list.entries.emplace_back(currency.code, CurrencyWithCode(currency.code));
            }
            groups.push_back(std::move(list));
        }
        return groups;
    }
    using Region = StockIndex::Region;
    for (const auto& [region, title] : {std::pair<Region, std::string>{Region::Americas, Tr("Americas")},
                                        std::pair<Region, std::string>{Region::Europe, Tr("Europe")},
                                        std::pair<Region, std::string>{Region::AsiaPacific, Tr("Asia and Pacific")}}) {
        SymbolGroup list{title, {}};
        for (const StockIndex& index : StockIndexes()) {
            if (index.region == region) list.entries.emplace_back(index.symbol, index.name);
        }
        groups.push_back(std::move(list));
    }
    return groups;
}

// The colour of a share in use: the accent below 70 %, orange to 90 %, red above.
Color LoadColor(double percent) {
    if (percent >= 90) return Color(229, 72, 77);
    if (percent >= 70) return Color(240, 150, 40);
    return Color(64, 156, 255);
}

// The colour of an ULTRA OS News post's category tag: a security notice
// red, a release green, an update blue, an event purple, the rest muted.
Color NewsCategoryColor(const std::string& category) {
    if (category == "security") return Color(225, 60, 60);
    if (category == "release") return Color(64, 185, 110);
    if (category == "update") return Color(64, 156, 255);
    if (category == "event") return Color(170, 100, 220);
    return PanelColors().muted;
}

// The memory card's lines, in the order it lists them: applications blue, the
// system orange, the cache teal. Told apart by people who see no red or no
// green too, on both themes' graph ground, and each named beside its colour.
Color MemoryPartColor(size_t part) {
    static const Color light[] = {Color(37, 125, 224), Color(244, 114, 48), Color(0, 184, 148)};
    static const Color dark[] = {Color(51, 140, 237), Color(231, 102, 36), Color(0, 168, 136)};
    return (PanelColors().light ? light : dark)[std::min<size_t>(part, 2)];
}

// An air quality band's colour, 0 (good) to 5: green, yellow-green, yellow,
// orange, red, purple - the colours the indexes' own charts use.
Color AirBandColor(int band) {
    switch (band) {
        case 0: return Color(64, 185, 110);
        case 1: return Color(150, 200, 60);
        case 2: return Color(230, 190, 40);
        case 3: return Color(240, 130, 40);
        case 4: return Color(225, 60, 60);
        case 5: return Color(150, 70, 170);
        default: return PanelColors().muted;
    }
}

// "12 µg/m³", "0.4 µg/m³", "-" when not given.
std::string Micrograms(double value) {
    if (value < 0) return "-";
    return UltraLocalisation::FormatNumber(value, value < 10 ? 1 : 0) + " µg/m³";   // a unit, not words
}

// The colour of a change: green up, red down, the muted text unchanged.
Color ChangeColor(double change) {
    const bool light = PanelColors().light;
    if (change > 0) return light ? Color(20, 128, 60) : Color(110, 220, 140);
    if (change < 0) return PanelColors().error;
    return PanelColors().muted;
}

} // namespace

UltraDesktopWidgetBoard::UltraDesktopWidgetBoard(const std::string& identifier, DesktopSettings& settings,
                                                 UltraDesktopWidgetHub& hub, WidgetBoardHooks hooks)
    : UltraCanvasContainer(identifier, 0, 0, 0, 0), settings_(settings), hub_(hub), hooks_(std::move(hooks)) {
    layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    BuildBar();
    cards_ = CreateScrollableContainer(identifier + ".Cards", 0, 0, 0, 0, true, false);
    cards_->layout.SetFlexRow()
            .SetFlexWrap(CSSLayout::FlexWrap::Wrap)
            .SetFlexGap(16)
            .SetFlexAlignItems(CSSLayout::AlignItems::Start)
            // Rows at the top: align-content's default (stretch) shares a
            // tall board's free height among the rows, opening gaps.
            .SetFlexAlignContent(CSSLayout::AlignContent::Start);
    cards_->SetPadding(kBoardPadding);
    cards_->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    AddChild(cards_);
    StyleBoard();
    listener_ = hub_.AddListener([this]() { Sync(); });
    Sync();
}

UltraDesktopWidgetBoard::~UltraDesktopWidgetBoard() {
    *radioAlive_ = false;
    if (listener_) hub_.RemoveListener(listener_);
}

void UltraDesktopWidgetBoard::Later(std::function<void()> task) {
    if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->PostToUIThread(std::move(task));
}

void UltraDesktopWidgetBoard::BuildBar() {
    const std::string id = GetIdentifier();
    bar_ = CreateContainer(id + ".Bar", 0, 0, 0, kBarHeight);
    bar_->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(kBarHeight));
    bar_->layout.SetFlexRow().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    bar_->SetPadding(8, 16);
    bar_->layoutItem.SetFlexShrink(0.0f);

    title_ = CreateLabel(id + ".Title", 0, 0, 200, 28, Tr("Widgets"));
    title_->SetFontSize(15.0f);
    title_->SetFontWeight(FontWeight::Bold);
    title_->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f);
    bar_->AddChild(title_);

    // Pictures with their words in the tooltip, and under them what they do.
    const auto add = [&](const char* name, const char* icon, const std::string& words, const std::string& about,
                         std::function<void()> press, int size = 18) {
        auto button = CreateButton(id + name, 0, 0, kBarButton, kBarButton, std::string());
        ShowIcon(*button, icon, size, words + "\n" + about);
        button->layoutItem.SetFlexShrink(0.0f);
        button->onClick = [this, press = std::move(press)]() { Later(press); };
        bar_->AddChild(button);
        return button;
    };
    addButton_ = add(".Add", "smarthome/plus.svg", Tr("Add widget"), Tr("Put another card on the board"),
                     [this]() { ShowAddMenu(); });
    // The one that adds stands out: round, and green under every theme.
    ButtonStyle green = addButton_->GetStyle();
    green.normalColor = Color(31, 136, 61);
    green.hoverColor = Color(26, 115, 52);
    green.pressedColor = Color(20, 92, 42);
    green.normalTextColor = green.hoverTextColor = green.pressedTextColor = Colors::White;
    green.borderWidth = 0;
    green.cornerRadius = kBarButton / 2;
    addButton_->SetStyle(green);
    add(".Refresh", "menu/refresh.svg", Tr("Refresh"),
        Tr("Read the weather, the air quality, the news and the prices again now"), [this]() {
            stationLists_.clear();
            hub_.RefreshAll();
            Sync();
        });
    add(".Arrange", "desktop/arrange.svg", Tr("Arrange"),
        Tr("Put the cards back in rows, as many to a row as the screen is wide (their sizes stay)"),
        [this]() { ArrangeCards(); });
    add(".Close", "desktop/titlebar-close.svg", Tr("Close"),
        Tr("Hide the widget board (the widgets button shows it again)"), [this]() {
            if (hooks_.close) hooks_.close();
        }, 26);   // its cross fills less of the picture than the others do
    AddChild(bar_);
}

void UltraDesktopWidgetBoard::StyleBoard() {
    const PanelPalette& colors = PanelColors();
    light_ = colors.light;
    SetBackgroundColor(BoardGround());
    bar_->SetBackgroundColor(colors.panel);
    title_->SetTextColor(colors.text);
    cards_->SetBackgroundColor(BoardGround());
}

void UltraDesktopWidgetBoard::ShowAddMenu() {
    auto* window = GetWindow();
    if (!window || !addButton_) return;
    menu_ = std::make_shared<UltraCanvasMenu>("WidgetBoard.AddMenu", 0, 0, 220, 0);
    menu_->SetMenuType(MenuType::PopupMenu);
    menu_->AddItem(MenuItemData::Header(Tr("Add widget")));
    for (const char* kind : {"ultranews", "weather", "air", "earth", "co2", "news", "stocks", "indexes", "commodities",
                             "currencies", "radio", "clock", "system", "memory"}) {
        const std::string k = kind;
        if (k == "news") {
            menu_->AddItem(MenuItemData::Submenu(KindTitle(k), FeedItems("", [this](const std::string& address) {
                AddFeed("", address);
            })));
            continue;
        }
        menu_->AddItem(MenuItemData::Action(KindTitle(k), [this, k]() { Later([this, k]() { AddWidget(k); }); }));
    }
    if (hooks_.openSettings) {
        menu_->AddItem(MenuItemData::Separator());
        menu_->AddItem(MenuItemData::Action(Tr("Widget settings..."), [this]() { hooks_.openSettings(); }));
    }
    const Rect2Df at = addButton_->GetBoundsInWindow();
    PopupElementSettings popup;
    menu_->OpenMenu(Point2Di(static_cast<int>(at.x), static_cast<int>(at.y + at.height)), *window, popup);
}

void UltraDesktopWidgetBoard::SetUpFirstBoard(WidgetSettings& widgets, float width, float height) {
    if (!widgets.firstBoard) return;
    widgets.LayOutFirstBoard(width, height - kBarHeight);
    for (DesktopWidget& widget : widgets.board) FillFirstContents(widget);
}

void UltraDesktopWidgetBoard::AddWidget(const std::string& kind) {
    const auto& board = settings_.widgets.board;
    if (kind == "weather" && std::any_of(board.begin(), board.end(), [](const DesktopWidget& w) {
            return w.kind == "weather" && !w.ownPlace;
        })) {
        AddPlace("");   // the desktop's place is on the board: this one is for another
        return;
    }
    MakeRoomFor(kind);
    DesktopWidget& widget = settings_.widgets.AddWidget(kind);
    FillFirstContents(widget);
    const std::string id = widget.id;
    if (hooks_.save) hooks_.save();
    Sync();
    if (kind == "stocks") ToggleEdit(id);   // a new share card opens on its symbols
    ShowCard(id);
    hub_.Tick();
}

void UltraDesktopWidgetBoard::MoveBeside(const std::string& after) {
    auto& board = settings_.widgets.board;
    const auto from = std::find_if(board.begin(), board.end(), [&](const DesktopWidget& w) { return w.id == after; });
    if (from != board.end()) std::rotate(from + 1, board.end() - 1, board.end());
}

void UltraDesktopWidgetBoard::ShowCard(const std::string& id) {
    // Once the board is laid out with it: on a full one it is below the others.
    Later([this, id]() {
        const auto found = views_.find(id);
        if (found == views_.end()) return;
        const Rect2Df card = found->second.card->GetBounds();
        const float top = static_cast<float>(cards_->GetVerticalScrollPosition()), room = cards_->GetHeight();
        if (card.y >= top && card.y + card.height <= top + room) return;
        // All of it, or its top where it is taller than the board.
        const float last = card.y + card.height + kBoardPadding - room;
        cards_->ScrollToVertical(static_cast<int>(std::max(0.0f, std::min(card.y - kBoardPadding, last))));
        RequestRedraw();
    });
}

// ===== THE WEATHER'S PLACES =====

void UltraDesktopWidgetBoard::AddPlace(const std::string& after) {
    if (after.empty()) MakeRoomFor("weather");
    DesktopWidget& widget = settings_.widgets.AddWidget("weather");
    widget.ownPlace = true;
    const std::string id = widget.id;
    MoveBeside(after);
    if (hooks_.save) hooks_.save();
    Sync();
    ShowCard(id);
    // With no place yet its search field is open already (MakeCard).
    const auto made = views_.find(id);
    if (made != views_.end() && made->second.input) made->second.input->SetFocus(true);
}

void UltraDesktopWidgetBoard::SearchPlace(const std::string& id) {
    auto found = views_.find(id);
    if (found == views_.end() || !found->second.input) return;
    const std::string name = found->second.input->GetText();
    if (name.find_first_not_of(" \t") == std::string::npos) return;
    const auto say = [this, id](const std::string& text, bool error) {
        auto view = views_.find(id);
        if (view == views_.end()) return;
        view->second.searchNote = text;
        view->second.searchFailed = error;
        Sync();
    };
    say(Tr("Looking for the place..."), false);
    struct Found {
        std::vector<WeatherPlace> places;
        std::string error;
    };
    work_.Run<Found>(
            [name, language = PlaceSearchLanguage()]() {
                Found answer;
                answer.places = SearchWeatherPlaces(name, language, &answer.error);
                return answer;
            },
            [this, id, say](Found answer) {
                if (!answer.error.empty()) say(answer.error, true);
                else if (answer.places.empty()) say(Tr("No place of that name was found."), false);
                else {
                    say(std::string(), false);
                    if (answer.places.size() == 1) SetPlace(id, answer.places.front());
                    else ShowPlaceMenu(id, answer.places);
                }
            });
}

void UltraDesktopWidgetBoard::ShowPlaceMenu(const std::string& id, const std::vector<WeatherPlace>& places) {
    auto* window = GetWindow();
    auto found = views_.find(id);
    if (!window || found == views_.end() || !found->second.input) return;
    menu_ = std::make_shared<UltraCanvasMenu>("WidgetBoard.PlaceMenu", 0, 0, 280, 0);
    menu_->SetMenuType(MenuType::PopupMenu);
    for (const WeatherPlace& place : places) {
        menu_->AddItem(MenuItemData::Action(DescribePlace(place), [this, id, place]() {
            Later([this, id, place]() { SetPlace(id, place); });
        }));
    }
    const Rect2Df at = found->second.input->GetBoundsInWindow();
    PopupElementSettings popup;
    menu_->OpenMenu(Point2Di(static_cast<int>(at.x), static_cast<int>(at.y + at.height)), *window, popup);
}

void UltraDesktopWidgetBoard::SetPlace(const std::string& id, const WeatherPlace& place) {
    DesktopWidget* widget = settings_.widgets.FindWidget(id);
    auto found = views_.find(id);
    if (!widget || found == views_.end()) return;
    if (found->second.edit) found->second.edit->SetVisible(false);
    cards_->InvalidateLayout();
    if (!widget->ownPlace) {
        // The desktop's: the bar's weather and every card without a place of its own.
        if (hooks_.setPlace) hooks_.setPlace(place);
        return;
    }
    widget->placeName = DescribePlace(place);
    widget->latitude = place.latitude;
    widget->longitude = place.longitude;
    if (hooks_.save) hooks_.save();
    Sync();
    hub_.Tick();
}

std::vector<MenuItemData> UltraDesktopWidgetBoard::FeedItems(const std::string& current,
                                                             std::function<void(const std::string&)> choose) {
    const std::string language = UltraLocalisation::CurrentLanguage();
    const std::string locale = UltraLocalisation::CurrentFormats().tag;
    // The submenus are made as they open: there are hundreds of feeds.
    // The feeds, each with its language where they are not all in one.
    const auto feeds = [this, current, choose](const std::vector<NewsSource>& sources) {
        const bool mixed = std::any_of(sources.begin(), sources.end(), [&](const NewsSource& source) {
            return source.language != sources.front().language;
        });
        std::vector<MenuItemData> items;
        for (const NewsSource& source : sources) {
            auto pick = [this, choose, address = source.address]() {
                Later([choose, address]() { choose(address); });
            };
            MenuItemData feed = current.empty() ? MenuItemData::Action(source.name, pick)
                                                : MenuItemData::Radio(source.name, 1, source.address == current, pick);
            feed.closesMenu = true;   // a tick stays open by itself, over the headlines just chosen
            const NewsLanguage* in = mixed ? FindNewsLanguage(source.language) : nullptr;
            if (in) feed.shortcut = in->name;
            items.push_back(std::move(feed));
        }
        return items;
    };
    const auto ofCountry = [feeds, language](const std::string& code, const std::string& name) {
        return MenuItemData::Submenu(name, [feeds, language, code]() { return feeds(NewsOf(code, language)); });
    };
    // A language's feeds under the names of the countries; in one of many
    // countries only the reader's are, and the others are submenus.
    const auto ofLanguage = [feeds, locale](const NewsLanguage& in, const std::string& asked) {
        return MenuItemData::Submenu(in.name, [feeds, locale, asked]() {
            const std::vector<NewsCountry> countries = NewsIn(asked, locale);
            std::vector<MenuItemData> items;
            for (size_t i = 0; i < countries.size(); ++i) {
                const NewsCountry& country = countries[i];
                const std::string name = country.code.empty() ? Tr("International") : CountryName(country.code);
                if (i > 0 && countries.size() > kCountriesInOneMenu) {
                    items.push_back(MenuItemData::Submenu(name, [feeds, country]() { return feeds(country.sources); }));
                    continue;
                }
                items.push_back(MenuItemData::Header(name));
                for (MenuItemData& feed : feeds(country.sources)) items.push_back(std::move(feed));
            }
            return items;
        });
    };

    std::vector<MenuItemData> items;
    const std::string home = RegionOfLocale(locale);
    if (!NewsOf(home, language).empty() && !home.empty()) items.push_back(ofCountry(home, CountryName(home)));
    if (const NewsLanguage* own = FindNewsLanguage(language)) items.push_back(ofLanguage(*own, language));
    items.push_back(MenuItemData::Header(Tr("By country or region")));
    for (MenuItemData& part : CountriesByPart([ofCountry](const Country& country) {
             return ofCountry(country.code, country.name);
         })) {
        items.push_back(std::move(part));
    }
    items.push_back(ofCountry("", Tr("International")));
    items.push_back(MenuItemData::Separator());
    items.push_back(MenuItemData::Submenu(Tr("By language"), [ofLanguage]() {
        std::vector<MenuItemData> in;
        for (const NewsLanguage& each : NewsLanguages()) in.push_back(ofLanguage(each, each.tag));
        return in;
    }));
    items.push_back(MenuItemData::Action(Tr("Other address..."), [this, choose]() {
        Later([choose]() { choose(""); });
    }));
    return items;
}

void UltraDesktopWidgetBoard::ShowFeedMenu(const std::string& id, bool another) {
    auto* window = GetWindow();
    auto found = views_.find(id);
    const DesktopWidget* widget = settings_.widgets.FindWidget(id);
    if (!window || !widget || found == views_.end()) return;
    const auto& button = another ? found->second.addFeed : found->second.change;
    if (!button) return;
    menu_ = std::make_shared<UltraCanvasMenu>("WidgetBoard.FeedMenu", 0, 0, 240, 0);
    menu_->SetMenuType(MenuType::PopupMenu);
    menu_->AddItem(MenuItemData::Header(another ? Tr("Add feed") : KindTitle(widget->kind)));
    for (const MenuItemData& item : FeedItems(another ? std::string() : widget->feed,
                                              [this, id, another](const std::string& address) {
                                                  if (another) AddFeed(id, address);
                                                  else if (address.empty()) ToggleEdit(id);
                                                  else SetFeed(id, address);
                                              })) {
        menu_->AddItem(item);
    }
    const Rect2Df at = button->GetBoundsInWindow();
    PopupElementSettings popup;
    menu_->OpenMenu(Point2Di(static_cast<int>(at.x), static_cast<int>(at.y + at.height)), *window, popup);
}

void UltraDesktopWidgetBoard::SetFeed(const std::string& id, const std::string& address) {
    auto found = views_.find(id);
    DesktopWidget* widget = settings_.widgets.FindWidget(id);
    if (found == views_.end() || !widget) return;
    widget->feed = address;
    if (found->second.edit) found->second.edit->SetVisible(false);
    found->second.signature.clear();
    if (hooks_.save) hooks_.save();
    Sync();
    hub_.Tick();
}

void UltraDesktopWidgetBoard::AddFeed(const std::string& after, const std::string& address) {
    if (after.empty()) MakeRoomFor("news");
    DesktopWidget& widget = settings_.widgets.AddWidget("news");
    widget.feed = address;
    const std::string id = widget.id;
    if (const DesktopWidget* beside = settings_.widgets.FindWidget(after)) {
        widget.display = beside->display;   // shown the way the one beside it is
    }
    MoveBeside(after);
    if (hooks_.save) hooks_.save();
    Sync();
    ShowCard(id);
    hub_.Tick();
    if (!address.empty()) return;
    // With no feed yet its address field is open already (MakeCard).
    const auto made = views_.find(id);
    if (made != views_.end() && made->second.input) made->second.input->SetFocus(true);
}

void UltraDesktopWidgetBoard::ShowSymbolMenu(const std::string& id) {
    auto* window = GetWindow();
    auto found = views_.find(id);
    if (!window || found == views_.end() || !found->second.change) return;
    menu_ = std::make_shared<UltraCanvasMenu>("WidgetBoard.SymbolMenu", 0, 0, 240, 0);
    menu_->SetMenuType(MenuType::PopupMenu);
    menu_->AddItem(MenuItemData::Header(KindTitle(found->second.kind)));
    for (const SymbolGroup& group : SymbolGroups(found->second.kind)) {
        // Read when the list opens: a tick set in it stays when it is opened again.
        menu_->AddItem(MenuItemData::Submenu(group.title, [this, id, entries = group.entries]() {
            std::vector<MenuItemData> items;
            const DesktopWidget* widget = settings_.widgets.FindWidget(id);
            if (!widget) return items;
            for (const auto& [symbol, name] : entries) {
                if (widget->kind == "currencies" && symbol == BaseOf(*widget)) continue;   // itself in itself
                const bool shown =
                        std::find(widget->symbols.begin(), widget->symbols.end(), symbol) != widget->symbols.end();
                items.push_back(MenuItemData::Checkbox(name, shown, [this, id, symbol = symbol](bool on) {
                    Later([this, id, symbol, on]() { ShowSymbol(id, symbol, on); });
                }));
            }
            return items;
        }));
    }
    menu_->AddItem(MenuItemData::Separator());
    const bool currencies = found->second.kind == "currencies";
    menu_->AddItem(MenuItemData::Action(currencies ? Tr("Other currencies...") : Tr("Other symbols..."), [this, id]() {
        Later([this, id]() { ToggleEdit(id); });
    }));
    const Rect2Df at = found->second.change->GetBoundsInWindow();
    PopupElementSettings popup;
    menu_->OpenMenu(Point2Di(static_cast<int>(at.x), static_cast<int>(at.y + at.height)), *window, popup);
}

void UltraDesktopWidgetBoard::ShowBaseMenu(const std::string& id) {
    auto* window = GetWindow();
    auto found = views_.find(id);
    const DesktopWidget* widget = settings_.widgets.FindWidget(id);
    if (!window || !widget || found == views_.end() || !found->second.base) return;
    menu_ = std::make_shared<UltraCanvasMenu>("WidgetBoard.BaseMenu", 0, 0, 240, 0);
    menu_->SetMenuType(MenuType::PopupMenu);
    menu_->AddItem(MenuItemData::Header(Tr("Convert from")));
    auto entry = [this, id, base = BaseOf(*widget)](const std::string& code, const std::string& name) {
        return MenuItemData::Radio(name, 1, code == base,
                                   [this, id, code]() { Later([this, id, code]() { SetBase(id, code); }); });
    };
    // The card's own first, a click away; the others by region.
    std::vector<std::string> own = widget->symbols;
    if (std::find(own.begin(), own.end(), BaseOf(*widget)) == own.end()) own.insert(own.begin(), BaseOf(*widget));
    for (const std::string& code : own) menu_->AddItem(entry(code, CurrencyWithCode(code)));
    menu_->AddItem(MenuItemData::Separator());
    for (const SymbolGroup& group : SymbolGroups(widget->kind)) {
        std::vector<MenuItemData> items;
        for (const auto& [code, name] : group.entries) items.push_back(entry(code, name));
        menu_->AddItem(MenuItemData::Submenu(group.title, items));
    }
    const Rect2Df at = found->second.base->GetBoundsInWindow();
    PopupElementSettings popup;
    menu_->OpenMenu(Point2Di(static_cast<int>(at.x), static_cast<int>(at.y + at.height)), *window, popup);
}

void UltraDesktopWidgetBoard::SetBase(const std::string& id, const std::string& code) {
    DesktopWidget* widget = settings_.widgets.FindWidget(id);
    if (!widget || BaseOf(*widget) == code) return;
    // The one converted from until now is one of the others then.
    const std::string before = BaseOf(*widget);
    std::vector<std::string>& symbols = widget->symbols;
    if (std::find(symbols.begin(), symbols.end(), before) == symbols.end()) symbols.insert(symbols.begin(), before);
    widget->base = code;
    if (menu_) menu_->CloseMenutree();   // it lies over the figures that just changed
    if (hooks_.save) hooks_.save();
    amountUnsaved_ = false;
    Sync();
    hub_.Tick();
}

void UltraDesktopWidgetBoard::SetAmount(const std::string& id, double amount) {
    auto found = views_.find(id);
    DesktopWidget* widget = settings_.widgets.FindWidget(id);
    if (found == views_.end() || !widget || widget->amount == amount) return;
    widget->amount = amount;
    amountUnsaved_ = true;   // written when the field is left, not with every figure
    if (!FillCard(*widget, found->second, false)) return;
    cards_->InvalidateLayout();
    RequestRedraw();
}

void UltraDesktopWidgetBoard::SaveAmount() {
    if (!amountUnsaved_) return;
    amountUnsaved_ = false;
    if (hooks_.save) hooks_.save();
}

void UltraDesktopWidgetBoard::ShowEarthMenu(const std::string& id) {
    auto* window = GetWindow();
    auto found = views_.find(id);
    const DesktopWidget* widget = settings_.widgets.FindWidget(id);
    if (!window || !widget || found == views_.end() || !found->second.change) return;
    menu_ = std::make_shared<UltraCanvasMenu>("WidgetBoard.EarthMenu", 0, 0, 260, 0);
    menu_->SetMenuType(MenuType::PopupMenu);
    menu_->AddItem(MenuItemData::Header(KindTitle(widget->kind)));
    for (const EarthView& view : EarthViews()) {
        menu_->AddItem(MenuItemData::Radio(EarthViewName(view.id), 1, view.id == widget->display,
                                           [this, id, display = view.id]() {
                                               Later([this, id, display]() { SetDisplay(id, display); });
                                           }));
    }
    const EarthView* shown = FindEarthView(widget->display);
    menu_->AddItem(MenuItemData::Separator());
    menu_->AddItem(MenuItemData::Header(Tr("Past pictures")));
    // A picture that comes once a day has no past day to look back at.
    const bool daily = shown && shown->everyMinutes == 0;
    const std::string current = daily && widget->period == "day" ? "week" : widget->period;
    for (const auto& [period, name] : {std::pair<std::string, std::string>{"day", Tr("The last day")},
                                       {"week", Tr("The last week")}, {"month", Tr("The last month")}}) {
        if (daily && period == "day") continue;
        menu_->AddItem(MenuItemData::Radio(name, 2, period == current, [this, id, period = period]() {
            Later([this, id, period]() { SetEarthPeriod(id, period); });
        }));
    }
    if (found->second.earth && !found->second.earth->ShownTime().empty()) {
        menu_->AddItem(MenuItemData::Separator());
        menu_->AddItem(MenuItemData::Action(Tr("Open the large picture"), [this, id]() {
            Later([this, id]() {
                const auto card = views_.find(id);
                if (card != views_.end() && card->second.earth) card->second.earth->OpenLarge();
            });
        }));
    }
    const Rect2Df at = found->second.change->GetBoundsInWindow();
    PopupElementSettings popup;
    menu_->OpenMenu(Point2Di(static_cast<int>(at.x), static_cast<int>(at.y + at.height)), *window, popup);
}

void UltraDesktopWidgetBoard::ShowClockMenu(const std::string& id) {
    auto* window = GetWindow();
    auto found = views_.find(id);
    const DesktopWidget* widget = settings_.widgets.FindWidget(id);
    if (!window || !widget || found == views_.end() || !found->second.change) return;
    menu_ = std::make_shared<UltraCanvasMenu>("WidgetBoard.ClockMenu", 0, 0, 220, 0);
    menu_->SetMenuType(MenuType::PopupMenu);
    menu_->AddItem(MenuItemData::Header(KindTitle(widget->kind)));
    for (const GaugeClockDesign design : GetGaugeClockDesigns()) {
        // The menu stays open, so the designs can be looked at one after the other.
        const std::string name = GetGaugeClockDesignId(design);
        menu_->AddItem(MenuItemData::Radio(GetGaugeClockDesignName(design), 1, name == widget->display, [this, id, name]() {
            Later([this, id, name]() { SetDisplay(id, name); });
        }));
    }
    menu_->AddItem(MenuItemData::Separator());
    menu_->AddItem(MenuItemData::Checkbox(Tr("Show the seconds"), widget->seconds, [this, id](bool on) {
        Later([this, id, on]() {
            DesktopWidget* clock = settings_.widgets.FindWidget(id);
            if (!clock || clock->seconds == on) return;
            clock->seconds = on;
            if (hooks_.save) hooks_.save();
            Sync();
        });
    }));
    const Rect2Df at = found->second.change->GetBoundsInWindow();
    PopupElementSettings popup;
    menu_->OpenMenu(Point2Di(static_cast<int>(at.x), static_cast<int>(at.y + at.height)), *window, popup);
}

void UltraDesktopWidgetBoard::ShowSymbol(const std::string& id, const std::string& symbol, bool show) {
    DesktopWidget* widget = settings_.widgets.FindWidget(id);
    if (!widget) return;
    std::vector<std::string>& symbols = widget->symbols;
    const auto at = std::find(symbols.begin(), symbols.end(), symbol);
    if (show == (at != symbols.end())) return;
    if (show) symbols.push_back(symbol);
    else symbols.erase(at);
    // An open symbols field still has the list from before.
    const auto found = views_.find(id);
    if (found != views_.end() && found->second.edit) found->second.edit->SetVisible(false);
    if (hooks_.save) hooks_.save();
    Sync();
    hub_.Tick();
}

void UltraDesktopWidgetBoard::SetDisplay(const std::string& id, const std::string& display) {
    DesktopWidget* widget = settings_.widgets.FindWidget(id);
    if (!widget || widget->display == display) return;
    widget->display = display;
    if (hooks_.save) hooks_.save();
    Sync();
    hub_.Tick();   // another picture of the Earth is fetched
}

void UltraDesktopWidgetBoard::SetEarthPeriod(const std::string& id, const std::string& period) {
    DesktopWidget* widget = settings_.widgets.FindWidget(id);
    if (!widget || widget->period == period || !WidgetSettings::IsEarthPeriod(period)) return;
    widget->period = period;
    if (hooks_.save) hooks_.save();
    Sync();
}

void UltraDesktopWidgetBoard::RemoveWidget(const std::string& id) {
    settings_.widgets.RemoveWidget(id);
    if (hooks_.save) hooks_.save();
    Sync();
}

// ===== PLACES AND SIZES =====

void UltraDesktopWidgetBoard::SizeCard(const DesktopWidget& widget, CardView& view) {
    const float width = CardWidthOf(widget);
    const bool tall = widget.height > 0;
    // Built clear of the scrollbar a card given a height may show.
    view.inner = width - kCardPadding - (tall ? static_cast<float>(ScrollbarStyle().Gutter()) : 0.0f);
    if (widget.IsPlaced()) {
        view.card->SetElementAbsolutePosition(Point2Df(widget.x, widget.y));
    } else {
        view.card->layoutItem.SetPositionType(CSSLayout::PositionType::Static);
    }
    view.card->SetElementSize(CSSLayout::Dimension::Px(width),
                              tall ? CSSLayout::Dimension::Px(std::clamp(widget.height, kMinCardHeight,
                                                                         kMaxCardHeight))
                                   : CSSLayout::Dimension::Auto());
    // With a height the contents take what the header and the buttons leave
    // and scroll the rest; without one the card is as tall as they are.
    auto content = view.card->GetContent();
    for (auto* part : {content.get(), static_cast<UltraCanvasContainer*>(view.data.get())}) {
        if (!part) continue;
        if (tall) {
            part->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
        } else {
            part->layoutItem.SetFlexGrow(0.0f).SetFlexShrink(0.0f).SetFlexBasis(CSSLayout::Dimension::Auto());
        }
        part->InvalidateLayout();
    }
    view.card->InvalidateLayout();
}

float UltraDesktopWidgetBoard::BoardWidth() const {
    // The content box, less the scrollbar the board shows.
    const float width = cards_ ? static_cast<float>(cards_->GetContentArea().width) : 0.0f;
    return width > 0 ? width : 1200.0f;   // not laid out yet: a screen's width
}

float UltraDesktopWidgetBoard::BoardHeight() const { return cards_ ? cards_->GetHeight() : 0.0f; }

Point2Df UltraDesktopWidgetBoard::PlaceInRows(const CardView& view) const {
    // Its place in the board's padding box, which is where a positioned card is
    // measured from. On the grid: the rows' second line starts wherever the
    // first one's tallest card ends.
    const Rect2Df bounds = view.card->GetBounds();
    return Point2Df(std::max(0.0f, Snap(bounds.x - cards_->GetBorderLeftWidth())),
                    std::max(0.0f, Snap(bounds.y - cards_->GetBorderTopWidth())));
}

std::vector<WidgetSettings::CardRect> UltraDesktopWidgetBoard::TakenPlaces() const {
    std::vector<WidgetSettings::CardRect> taken;
    for (const DesktopWidget& w : settings_.widgets.board) {
        const auto found = views_.find(w.id);
        const bool shown = found != views_.end() && found->second.card;
        if (!w.IsPlaced() && !shown) continue;   // just added
        const Point2Df at = w.IsPlaced() ? Point2Df(w.x, w.y) : PlaceInRows(found->second);
        float height = w.height;
        if (height <= 0 && shown) height = found->second.card->GetHeight();
        if (height <= 0) height = 300;
        taken.push_back({at.x, at.y, CardWidthOf(w), height});
    }
    return taken;
}

void UltraDesktopWidgetBoard::MakeRoomFor(const std::string& kind) {
    const auto& board = settings_.widgets.board;
    if (order_.empty() || BoardHeight() <= 0) return;   // nothing to put it between, or not laid out yet
    if (std::any_of(board.begin(), board.end(), [](const DesktopWidget& w) { return w.IsPlaced(); })) return;
    const std::vector<WidgetSettings::CardRect> taken = TakenPlaces();
    if (taken.empty()) return;
    const float width = BoardWidth() + 2 * kBoardPadding;
    const float bottom = WidgetSettings::BoardBottom(BoardHeight());
    const float usual = WidgetSettings::UsualHeight(kind);
    // The rows' end, beside the last card or under them all: in sight, it goes there.
    const WidgetSettings::CardRect& last = taken.back();
    float top = last.y;
    if (last.x + last.width + kGrid + kCardWidth + kBoardPadding > width) {
        for (const auto& r : taken) top = std::max(top, r.y + r.height + kGrid);
    }
    if (top + usual <= bottom) return;
    const auto place = WidgetSettings::FindPlace(taken, kCardWidth, usual, WidgetSettings::LeastHeight(kind), width,
                                                 BoardHeight());
    if (place.y + place.height <= bottom) FreeCards();
}

bool UltraDesktopWidgetBoard::PlaceNewCards() {
    auto& board = settings_.widgets.board;
    const bool freeBoard = std::any_of(board.begin(), board.end(), [](const DesktopWidget& w) { return w.IsPlaced(); });
    if (!freeBoard) return false;
    std::vector<WidgetSettings::CardRect> taken;
    bool placed = false;
    for (DesktopWidget& w : board) {
        if (w.IsPlaced()) continue;
        if (!placed) taken = TakenPlaces();
        // Among cards with places it needs a height too: one as tall as what it
        // shows would grow over the card under it when its answer arrives.
        const float usual = w.height > 0 ? w.height : WidgetSettings::UsualHeight(w.kind);
        const float least = w.height > 0 ? w.height : WidgetSettings::LeastHeight(w.kind);
        const auto place = WidgetSettings::FindPlace(taken, CardWidthOf(w), usual, least,
                                                     BoardWidth() + 2 * kBoardPadding, BoardHeight());
        w.x = place.x;
        w.y = place.y;
        w.height = place.height;
        taken.push_back(place);
        placed = true;
    }
    if (placed && hooks_.save) hooks_.save();
    return placed;
}

void UltraDesktopWidgetBoard::FreeCards() {
    for (DesktopWidget& w : settings_.widgets.board) {
        auto found = views_.find(w.id);
        if (found == views_.end() || w.IsPlaced()) continue;
        const Point2Df at = PlaceInRows(found->second);
        w.x = at.x;
        w.y = at.y;
    }
    for (const DesktopWidget& w : settings_.widgets.board) {
        auto found = views_.find(w.id);
        if (found != views_.end()) SizeCard(w, found->second);
    }
    cards_->InvalidateLayout();
}

void UltraDesktopWidgetBoard::ArrangeCards() {
    for (DesktopWidget& w : settings_.widgets.board) {
        w.x = -1;
        w.y = -1;
        auto found = views_.find(w.id);
        if (found == views_.end()) continue;
        found->second.card->SetZIndex(0);
        SizeCard(w, found->second);
    }
    topZ_ = 0;
    if (hooks_.save) hooks_.save();
    // Raising a card sorted it to the end of the board's children: the rows
    // follow the settings' order again.
    order_.clear();
    Sync();
}

std::string UltraDesktopWidgetBoard::CardAt(const Point2Df& inWindow, bool& onGrip) const {
    onGrip = false;
    // Only within the board's scrolling area: a card scrolled under the bar is not there.
    if (!cards_ || !cards_->GetBoundsInWindow().Contains(inWindow)) return std::string();
    // The card drawn on top wins: the highest z, then the later in the row.
    std::string best;
    int bestZ = 0;
    for (const std::string& id : order_) {
        auto found = views_.find(id);
        if (found == views_.end() || !found->second.card) continue;
        const Rect2Df at = found->second.card->GetBoundsInWindow();
        if (!at.Contains(inWindow)) continue;
        const int z = found->second.card->GetZIndex();
        if (best.empty() || z >= bestZ) {
            best = id;
            bestZ = z;
            onGrip = inWindow.x >= at.x + at.width - kGripReach && inWindow.y >= at.y + at.height - kGripReach;
        }
    }
    return best;
}

bool UltraDesktopWidgetBoard::OnEvent(const UCEvent& event) {
    auto* app = UltraCanvasApplication::GetInstance();
    const Point2Df pointer(static_cast<float>(event.pointerWindow.x), static_cast<float>(event.pointerWindow.y));
    switch (event.type) {
        case UCEventType::MouseDown: {
            if (event.button != UCMouseButton::Left) break;
            bool onGrip = false;
            const std::string id = CardAt(pointer, onGrip);
            auto found = views_.find(id);
            if (id.empty() || found == views_.end()) break;
            const Rect2Df bounds = found->second.card->GetBounds();
            drag_.mode = CardDrag::Mode::Pending;
            drag_.grip = onGrip;
            drag_.id = id;
            drag_.anchor = pointer;
            drag_.start = bounds;
            if (app) app->CaptureMouse(this);
            return true;
        }
        case UCEventType::MouseDoubleClick: {
            if (event.button != UCMouseButton::Left) break;
            bool onGrip = false;
            const std::string id = CardAt(pointer, onGrip);
            DesktopWidget* widget = settings_.widgets.FindWidget(id);
            auto found = views_.find(id);
            if (!onGrip || !widget || found == views_.end()) break;
            // The standard size again.
            widget->width = 0;
            widget->height = 0;
            SizeCard(*widget, found->second);
            FillCard(*widget, found->second, false);
            if (hooks_.save) hooks_.save();
            cards_->InvalidateLayout();
            RequestRedraw();
            return true;
        }
        case UCEventType::MouseMove: {
            if (drag_.mode == CardDrag::Mode::Idle) break;
            DesktopWidget* widget = settings_.widgets.FindWidget(drag_.id);
            auto found = views_.find(drag_.id);
            if (!widget || found == views_.end()) return true;
            const float dx = pointer.x - drag_.anchor.x;
            const float dy = pointer.y - drag_.anchor.y;
            if (drag_.mode == CardDrag::Mode::Pending) {
                // A click (or a double click on the grip) moves nothing.
                if (std::fabs(dx) < kDragThreshold && std::fabs(dy) < kDragThreshold) return true;
                if (drag_.grip) {
                    drag_.mode = CardDrag::Mode::Resize;
                } else {
                    // Picked up: the first drag gives every card a place of
                    // its own, and this one comes over the others.
                    if (!widget->IsPlaced()) FreeCards();
                    drag_.start = Rect2Df(widget->x, widget->y, drag_.start.width, drag_.start.height);
                    found->second.card->SetZIndex(++topZ_);
                    drag_.mode = CardDrag::Mode::Move;
                }
            }
            if (drag_.mode == CardDrag::Mode::Move) {
                // The card follows the pointer; it settles on the grid on the release.
                const float maxX = std::max(0.0f, BoardWidth() + 2 * kBoardPadding - drag_.start.width);
                widget->x = std::clamp(drag_.start.x + dx, 0.0f, maxX);
                widget->y = std::max(0.0f, drag_.start.y + dy);
                found->second.card->SetElementAbsolutePosition(Point2Df(widget->x, widget->y));
            } else {
                // The size follows the corner; the contents are built for it on the release.
                const float roomX = widget->IsPlaced() ? BoardWidth() + 2 * kBoardPadding - widget->x : BoardWidth();
                const float maxWidth = std::max(kMinCardWidth, std::min(kMaxCardWidth, roomX));
                widget->width = std::clamp(drag_.start.width + dx, kMinCardWidth, maxWidth);
                widget->height = std::clamp(drag_.start.height + dy, kMinCardHeight, kMaxCardHeight);
                SizeCard(*widget, found->second);
            }
            cards_->InvalidateLayout();
            RequestRedraw();
            return true;
        }
        case UCEventType::MouseUp: {
            if (drag_.mode == CardDrag::Mode::Idle) break;
            const CardDrag::Mode mode = drag_.mode;
            const std::string id = drag_.id;
            const bool onGrip = drag_.grip;
            const Point2Df pressed = drag_.anchor;
            drag_ = CardDrag();
            if (app) app->ReleaseMouse();
            if (mode == CardDrag::Mode::Pending) {
                // A press that did not move the card: on the Earth card's
                // picture a click, which opens it.
                const auto card = views_.find(id);
                if (!onGrip && card != views_.end() && card->second.earth && card->second.data &&
                    card->second.data->GetBoundsInWindow().Contains(pressed) &&
                    card->second.earth->IsOnPicture(pressed)) {
                    card->second.earth->OpenLarge();
                }
                return true;
            }
            DesktopWidget* widget = settings_.widgets.FindWidget(id);
            auto found = views_.find(id);
            if (widget && found != views_.end() && !event.shift) {
                // Let go: onto the grid (Shift held: just where it is). The
                // limits are whole grid steps, and so is the room to the
                // board's right edge, rounded down.
                const float room = BoardWidth() + 2 * kBoardPadding;
                if (mode == CardDrag::Mode::Move) {
                    const float width = found->second.card->GetWidth();
                    const float maxX = std::max(0.0f, std::floor((room - width) / kGrid) * kGrid);
                    widget->x = std::clamp(Snap(widget->x), 0.0f, maxX);
                    widget->y = std::max(0.0f, Snap(widget->y));
                } else {
                    const float roomX = widget->IsPlaced() ? room - widget->x : BoardWidth();
                    const float maxWidth = std::max(kMinCardWidth, std::floor(std::min(kMaxCardWidth, roomX) / kGrid) * kGrid);
                    widget->width = std::clamp(Snap(widget->width), kMinCardWidth, maxWidth);
                    widget->height = std::clamp(Snap(widget->height), kMinCardHeight, kMaxCardHeight);
                }
                SizeCard(*widget, found->second);
                cards_->InvalidateLayout();
            }
            if (widget && found != views_.end() && mode == CardDrag::Mode::Resize) {
                // The contents again, for the new width (and the headlines a height has room for).
                if (FillCard(*widget, found->second, false)) cards_->InvalidateLayout();
            }
            if (hooks_.save) hooks_.save();
            RequestRedraw();
            return true;
        }
        default:
            break;
    }
    return UltraCanvasContainer::OnEvent(event);
}

void UltraDesktopWidgetBoard::Sync() {
    if (light_ != PanelColors().light) {
        // A theme change: the cards are made again in the new colours.
        StyleBoard();
        cards_->ClearChildren();
        views_.clear();
        laidOut_ = false;
    }
    // A radio ends with its card, whoever took it off the board.
    if (!radioCard_.empty() && !settings_.widgets.FindWidget(radioCard_)) StopRadio();
    // The cards in the settings' order: kept where they exist, made where
    // they do not, and the ones removed dropped. The board is laid out again
    // only when that changed something - the system monitor's answers come
    // every few seconds and change no card's size.
    std::map<std::string, CardView> kept;
    std::vector<std::string> order;
    bool rebuilt = !laidOut_, changed = false;
    // A card added to a board whose cards have places of their own gets one.
    if (PlaceNewCards()) changed = true;
    for (const DesktopWidget& widget : settings_.widgets.board) {
        auto found = views_.find(widget.id);
        const bool reuse = found != views_.end() && found->second.kind == widget.kind;
        CardView view = reuse ? found->second : MakeCard(widget);
        changed = FillCard(widget, view, false) || changed;
        rebuilt = rebuilt || !reuse;
        order.push_back(widget.id);
        kept[widget.id] = std::move(view);
    }
    views_ = std::move(kept);
    if (!rebuilt && order == order_) {
        // The same cards: laid out again where one of them changed, with the
        // board left where it was scrolled to and the keys in their field.
        if (changed) {
            cards_->InvalidateLayout();
            InvalidateLayout();
        }
    } else {
        const int scrolled = cards_->GetVerticalScrollPosition();
        cards_->ClearChildren();
        for (const std::string& id : order) cards_->AddChild(views_[id].card);
        if (views_.empty()) {
            if (!empty_) {
                empty_ = Line(GetIdentifier() + ".Empty", Tr("The board is empty. Add widget puts a card on it."),
                              420, 40, 11.0f, PanelColors().muted);
            }
            empty_->SetTextColor(PanelColors().muted);
            cards_->AddChild(empty_);
        }
        cards_->ScrollToVertical(scrolled);
        order_ = std::move(order);
        laidOut_ = true;
        cards_->InvalidateLayout();
        InvalidateLayout();
    }
    RequestRedraw();
}

UltraDesktopWidgetBoard::CardView UltraDesktopWidgetBoard::MakeCard(const DesktopWidget& widget) {
    const PanelPalette& colors = PanelColors();
    const std::string id = GetIdentifier() + "." + widget.id;
    CardView view;
    view.kind = widget.kind;
    view.card = CreateCard(id, KindTitle(widget.kind));
    view.card->layoutItem.SetFlexShrink(0.0f);
    // The surface is what a card is dragged by: a move cursor over it and its titles.
    view.card->SetMouseCursor(UCMouseCursor::SizeAll);
    if (auto title = view.card->GetTitleLabel()) title->SetMouseCursor(UCMouseCursor::SizeAll);
    if (auto subtitle = view.card->GetSubtitleLabel()) subtitle->SetMouseCursor(UCMouseCursor::SizeAll);
    CardStyle style = view.card->GetStyle();
    style.backgroundColor = colors.panel;
    style.hoverBackgroundColor = colors.panel;
    style.selectedBackgroundColor = colors.panel;
    style.borderColor = colors.edge;
    style.titleColor = colors.text;
    style.subtitleColor = colors.muted;
    style.iconSize = 24;
    if (widget.kind == "news") style.iconSize = kSiteLogo;
    view.card->SetStyle(style);

    if (const auto choices = DisplayChoices(widget.kind); !choices.empty()) {
        // Above the data, so a card that scrolls keeps the switch in reach.
        const std::string cardId = widget.id;
        view.display = CreateSegmentedControl(id + ".Display", 0, 0, 212, 26);
        for (const auto& [display, name] : choices) {
            view.display->AddSegment(name);
            if (display == widget.display) view.display->SetSelectedIndex(static_cast<int>(view.display->GetSegmentCount()) - 1);
        }
        view.display->SetTooltip(
                widget.kind == "co2" ? Tr("The level of every year, or the last years week by week")
                : widget.kind == "currencies" ? Tr("The rate and the day's change, or the last month as a graph too")
                : widget.kind == "commodities"
                        ? Tr("The price and the day's change, or the last month as a graph too")
                        : Tr("The level and the day's change, or the last month as a graph too"));
        SegmentedControlStyle captions = view.display->GetStyle();
        captions.minFontSize = 8.0f;   // smaller rather than cut, too
        view.display->SetStyle(captions);
        view.display->layoutItem.SetFlexShrink(0.0f).SetAlignSelf(CSSLayout::AlignSelf::Start);
        view.display->onSegmentSelected = [this, cardId, choices](int index) {
            if (index < 0 || index >= static_cast<int>(choices.size())) return;
            const std::string display = choices[static_cast<size_t>(index)].first;
            Later([this, cardId, display]() { SetDisplay(cardId, display); });
        };
        view.card->AddContent(view.display);
    }

    if (widget.kind == "currencies") AddConverter(widget, view);
    if (widget.kind == "radio") AddRadio(widget, view);
    const std::string widgetId = widget.id;
    if (HasPlace(widget.kind)) {
        // The place, searched for on the card itself; what the search says is under it.
        view.edit = Row(id + ".Edit", 32);
        view.input = CreateTextInput(id + ".Input", 0, 0, 200, 28);
        StyleWidgetInput(*view.input);
        view.input->SetPlaceholder(Tr("Town or city"));
        view.input->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f);
        view.input->onEnterPressed = [this, widgetId](const std::string&) {
            Later([this, widgetId]() { SearchPlace(widgetId); });
            return true;
        };
        view.edit->AddChild(view.input);
        auto search = CreateButton(id + ".Search", 0, 0, 70, 28, Tr("Search"));
        search->layoutItem.SetFlexShrink(0.0f);
        search->onClick = [this, widgetId]() { Later([this, widgetId]() { SearchPlace(widgetId); }); };
        view.edit->AddChild(search);
        view.asksPlace = PlaceNameOf(widget, settings_.widgets).empty();
        view.edit->SetVisible(view.asksPlace);
        view.card->AddContent(view.edit);
    }

    view.data = CreateContainer(id + ".Data", 0, 0, 0, 0);
    view.data->layout.SetFlexColumn().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    view.data->layoutItem.SetFlexShrink(0.0f);
    // A card given a height scrolls what does not fit in it, beside a bar the
    // contents are built clear of (SizeCard).
    ContainerStyle scrolling = view.data->GetContainerStyle();
    scrolling.autoShowScrollbars = true;
    scrolling.autoShowVerticalScrollbar = true;
    scrolling.autoShowHorizontalScrollbar = false;
    view.data->SetContainerStyle(scrolling);
    view.card->AddContent(view.data);

    if (widget.kind == "news" || widget.kind == "stocks" || ShowsMarkets(widget.kind)) {
        // The address or the symbols, changed in place.
        view.edit = Row(id + ".Edit", 32);
        view.input = CreateTextInput(id + ".Input", 0, 0, 200, 28);
        StyleWidgetInput(*view.input);
        view.input->SetPlaceholder(widget.kind == "news"         ? Tr("The feed's address (RSS or Atom)")
                                   : widget.kind == "currencies" ? Tr("Codes, such as USD, CHF, KWD")
                                                         : Tr("Symbols, such as AAPL, SAP.DE, ^GSPC"));
        view.input->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f);
        view.input->onEnterPressed = [this, widgetId](const std::string&) {
            Later([this, widgetId]() { ApplyEdit(widgetId); });
            return true;
        };
        view.edit->AddChild(view.input);
        auto apply = CreateButton(id + ".Apply", 0, 0, 70, 28, Tr("Apply"));
        apply->layoutItem.SetFlexShrink(0.0f);
        apply->onClick = [this, widgetId]() { Later([this, widgetId]() { ApplyEdit(widgetId); }); };
        view.edit->AddChild(apply);
        view.edit->SetVisible(widget.kind == "news" && widget.feed.empty());   // a new feed is asked for its address
        view.card->AddContent(view.edit);
        if (ShowsMarkets(widget.kind)) {
            const bool indexes = widget.kind == "indexes";
            const bool currencies = widget.kind == "currencies";
            view.change = view.card->AddActionButton(
                    id + ".Change", indexes ? Tr("Indexes") : currencies ? Tr("Currencies") : Tr("Commodities"),
                    [this, widgetId]() { Later([this, widgetId]() { ShowSymbolMenu(widgetId); }); });
            if (view.change) {
                view.change->SetTooltip(indexes      ? Tr("Choose the stock indexes on this card")
                                        : currencies ? Tr("Choose the currencies on this card")
                                                     : Tr("Choose the commodities on this card"));
            }
        } else if (widget.kind == "news") {
            // How the headlines are shown, at the left end of the buttons' row.
            const std::vector<NewsDisplay> displays = NewsDisplays();
            view.display = CreateSegmentedControl(id + ".Display", 0, 0, 96, 28);
            SegmentedControlStyle icons = view.display->GetStyle();
            icons.iconAsMask = true;
            icons.paddingHorizontal = 7;
            view.display->SetStyle(icons);
            for (const NewsDisplay& display : displays) {
                const int at = view.display->AddSegment(
                        std::string(), NormalizePath(GetResourcesDir() + "media/icons/desktop/" + display.icon));
                view.display->SetSegmentTooltip(at, display.name);
                if (widget.display == display.id) view.display->SetSelectedIndex(at);
            }
            view.display->SetAccessibleName(Tr("How the headlines are shown"));
            view.display->onSegmentSelected = [this, widgetId, displays](int index) {
                if (index < 0 || index >= static_cast<int>(displays.size())) return;
                const std::string display = displays[static_cast<size_t>(index)].id;
                Later([this, widgetId, display]() { SetDisplay(widgetId, display); });
            };
            view.card->AddAction(view.display);
            auto between = CreateContainer(id + ".ActionsGap", 0, 0, 0, 1);
            view.card->AddAction(between);
            between->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
            view.addFeed = AddPlusButton(*view.card, id + ".AddFeed",
                                         Tr("Add feed") + "\n" + Tr("Put another news feed on the board, beside this one"),
                                         [this, widgetId]() {
                Later([this, widgetId]() { ShowFeedMenu(widgetId, true); });
            });
            view.change = AddIconButton(*view.card, id + ".Change", "clipboard/edit.svg",
                                        Tr("Choose another feed for this card"), [this, widgetId]() {
                Later([this, widgetId]() { ShowFeedMenu(widgetId, false); });
            });
        } else {
            view.card->AddActionButton(id + ".Change", Tr("Symbols"),
                                       [this, widgetId]() { Later([this, widgetId]() { ToggleEdit(widgetId); }); });
        }
    }
    if (widget.kind == "earth") {
        view.change = view.card->AddActionButton(id + ".Change", Tr("Pictures"), [this, widgetId]() {
            Later([this, widgetId]() { ShowEarthMenu(widgetId); });
        });
    }
    if (widget.kind == "clock") {
        view.change = AddIconButton(*view.card, id + ".Change", "menu/palette.svg", Tr("Choose the clock's design"),
                                    [this, widgetId]() { Later([this, widgetId]() { ShowClockMenu(widgetId); }); });
    }
    if (widget.kind == "radio") AddRadioActions(widget, view);
    if (HasPlace(widget.kind)) {
        if (widget.kind == "weather") {
            AddPlusButton(*view.card, id + ".AddPlace", Tr("Add another place, on a card beside this one"),
                          [this, widgetId]() { Later([this, widgetId]() { AddPlace(widgetId); }); });
        }
        AddIconButton(*view.card, id + ".Place", "chatcube/location.svg", Tr("Choose the place the weather is for"),
                      [this, widgetId]() { Later([this, widgetId]() { ToggleEdit(widgetId); }); });
    }
    AddIconButton(*view.card, id + ".Remove", "clipboard/delete.svg", Tr("Remove this card"),
                  [this, widgetId]() { Later([this, widgetId]() { RemoveWidget(widgetId); }); });
    // Two buttons with long words on a narrow card: one under the other.
    view.card->GetActions()->layout.SetFlexWrap(CSSLayout::FlexWrap::Wrap);

    // The size grip in the bottom-right corner, over the card's padding: a
    // press there reaches the board (OnEvent), which sizes the card. It covers
    // all of the corner that does, so the pointer says so wherever it is.
    view.grip = CreateImageElement(id + ".Grip", kGripReach, kGripReach);
    view.grip->SetPadding(0, kGripInset, kGripInset, 0);
    view.grip->SetFitMode(ImageFitMode::Contain);
    view.grip->LoadFromFile(NormalizePath(GetResourcesDir() + "media/icons/desktop/resize-grip.svg"));
    view.grip->SetMaskColor(colors.muted);
    view.grip->SetMouseCursor(UCMouseCursor::SizeNWSE);
    view.grip->SetTooltip(Tr("Drag to change the card's size; a double click gives it its standard size"));
    view.grip->layoutItem.SetPositionType(CSSLayout::PositionType::Absolute);
    view.grip->layoutItem.SetPositionInsets({CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(0),
                                             CSSLayout::Dimension::Px(0), CSSLayout::Dimension::Auto()});
    view.grip->SetElementSize(Size2Df(kGripReach, kGripReach));
    view.card->AddChild(view.grip);
    // The grip sits in the card's padding, which a container clips its
    // children to the inside of; nothing else of the card reaches there (a
    // card given a height scrolls its contents in `data`).
    ContainerStyle unclipped = view.card->GetContainerStyle();
    unclipped.clipChildren = false;
    view.card->SetContainerStyle(unclipped);
    SizeCard(widget, view);
    return view;
}

void UltraDesktopWidgetBoard::AddConverter(const DesktopWidget& widget, CardView& view) {
    const std::string id = view.card->GetIdentifier();
    const std::string widgetId = widget.id;
    auto line = Row(id + ".Converter", 30);
    view.amount = CreateTextInput(id + ".Amount", 0, 0, 160, 28);
    StyleWidgetInput(*view.amount);
    view.amount->SetPlaceholder(Tr("Amount"));
    view.amount->SetAccessibleName(Tr("Amount"));
    view.amount->SetTooltip(Tr("The amount to convert"));
    view.amount->SetText(UltraLocalisation::FormatNumber(widget.amount, -1, false));
    view.amount->AddValidationRule(ValidationRule("amount", Tr("Not an amount"), [](const std::string& text) {
        double amount = 0;
        return text.empty() || ParseAmount(text, amount);
    }));
    view.amount->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f);
    UltraCanvasTextInput* field = view.amount.get();
    view.amount->onTextChanged = [this, widgetId, field](const std::string& text) {
        double amount = 1;   // an empty field: the plain rates
        const bool valid = text.empty() || ParseAmount(text, amount);
        field->SetShowValidationState(!valid);   // marked when it is wrong, not when it is right
        if (!valid) return;                      // the cards keep the last amount
        Later([this, widgetId, amount]() { SetAmount(widgetId, amount); });
    };
    view.amount->onEnterPressed = [this](const std::string&) {
        Later([this]() { SaveAmount(); });
        return true;
    };
    view.amount->onFocusLost = [this]() { Later([this]() { SaveAmount(); }); };
    line->AddChild(view.amount);
    view.base = CreateButton(id + ".Base", 0, 0, 84, 28, BaseOf(widget) + " ▾");
    view.base->SetTooltip(Tr("The currency to convert from"));
    view.base->layoutItem.SetFlexShrink(0.0f);
    view.base->onClick = [this, widgetId]() { Later([this, widgetId]() { ShowBaseMenu(widgetId); }); };
    line->AddChild(view.base);
    view.card->AddContent(line);
}

void UltraDesktopWidgetBoard::ToggleEdit(const std::string& id) {
    auto found = views_.find(id);
    const DesktopWidget* widget = settings_.widgets.FindWidget(id);
    if (found == views_.end() || !widget || !found->second.edit) return;
    CardView& view = found->second;
    const bool show = !view.edit->IsVisible();
    if (show && view.input) {
        std::string text;   // a place is searched for anew
        if (widget->kind == "news") text = widget->feed;
        else if (widget->kind == "radio") text = widget->search;
        else {
            for (const std::string& symbol : widget->symbols) text += (text.empty() ? "" : ", ") + symbol;
        }
        view.input->SetText(text);
        // Another symbol goes behind the ones there.
        if (widget->kind != "news") view.input->SetCaretPosition(text.size());
    }
    view.edit->SetVisible(show);
    if (show && view.input) view.input->SetFocus(true);
    if (!view.searchNote.empty()) {
        view.searchNote.clear();   // what the last search found is not what this one does
        Sync();
    }
    cards_->InvalidateLayout();
    RequestRedraw();
}

void UltraDesktopWidgetBoard::ApplyEdit(const std::string& id) {
    auto found = views_.find(id);
    DesktopWidget* widget = settings_.widgets.FindWidget(id);
    if (found == views_.end() || !widget || !found->second.input) return;
    const std::string text = found->second.input->GetText();
    if (widget->kind == "news") {
        std::string address = text;
        address.erase(0, address.find_first_not_of(" \t"));
        address.erase(address.find_last_not_of(" \t") + 1);
        if (address.empty()) return;
        if (address.find("://") == std::string::npos) address = "https://" + address;
        SetFeed(id, address);
        return;
    } else if (widget->kind == "radio") {
        FindStations(id, text);
        return;
    } else {
        widget->symbols = widget->kind == "currencies" ? ParseCurrencyCodes(text, kMaxIndexes)
                          : ShowsMarkets(widget->kind) ? ParseStockSymbols(text, kMaxIndexes) : ParseStockSymbols(text);
    }
    found->second.edit->SetVisible(false);
    found->second.signature.clear();
    if (hooks_.save) hooks_.save();
    Sync();
    hub_.Tick();
}

bool UltraDesktopWidgetBoard::FillCard(const DesktopWidget& widget, CardView& view, bool force) {
    // The system monitor and the memory change every few seconds: their parts
    // are built once and given the new values.
    if (widget.kind == "system") {
        const bool build = view.gauges.empty() || view.systemWidth != view.inner;
        if (build) BuildSystem(view);
        FillSystem(view);
        return build;
    }
    if (widget.kind == "memory") {
        const bool build = view.lines.empty() || view.systemWidth != view.inner;
        if (build) BuildMemory(view);
        FillMemoryCard(view);
        return build;
    }
    if (widget.kind == "earth") return FillEarth(widget, view);
    // What the card would show, in a line: refilled only when it changed,
    // so a card the person is reading or clicking is not rebuilt under them.
    std::ostringstream signature;
    signature << widget.kind << '|' << PanelColors().light << '|' << view.inner << '|' << (widget.height > 0) << '|';
    if (HasPlace(widget.kind)) {
        signature << PlaceNameOf(widget, settings_.widgets) << '|' << view.searchNote << '|';
        if (view.asksPlace && !PlaceNameOf(widget, settings_.widgets).empty()) {
            // Chosen, here or elsewhere: the field that asked for it goes.
            view.asksPlace = false;
            view.edit->SetVisible(false);
        }
    }
    if (widget.kind == "radio") {
        ShowRadioState(widget, view);
        const RadioStations* list = StationsFor({widget.country, widget.language, widget.search});
        signature << widget.country << '|' << widget.language << '|' << widget.search << '|' << widget.station << '|'
                  << (list != nullptr);
        if (list) {
            signature << list->ok << list->error << list->stations.size();
            for (const RadioStation& station : list->stations) signature << station.address;
        }
    } else if (widget.kind == "weather") {
        const WeatherReport* report = hub_.Weather(widget);
        signature << settings_.widgets.units << '|' << (report != nullptr);
        if (report) signature << report->ok << report->time << report->temperature << report->error;
    } else if (widget.kind == "news") {
        const NewsFeed* feed = hub_.News(widget.feed);
        signature << widget.feed << '|' << widget.display << '|' << hub_.NewsLogo(widget.feed) << '|'
                  << (feed != nullptr);
        if (feed) {
            signature << feed->ok << feed->error << feed->title;
            for (const NewsItem& item : feed->items) signature << item.link << item.title;
        }
    } else if (widget.kind == "ultranews") {
        const NewsFeed* feed = hub_.UltraNews(widget.feed);
        signature << widget.feed << '|' << (feed != nullptr);
        if (feed) {
            signature << feed->ok << feed->error;
            for (const NewsItem& item : feed->items)
                signature << item.link << item.title << item.category << item.pinned << item.published << item.image
                          << item.imageBytes.size();
        }
    } else if (widget.kind == "co2") {
        const Co2Report* co2 = hub_.Co2();
        signature << widget.display << '|' << (co2 != nullptr);
        if (co2) signature << co2->ok << co2->day << co2->level << co2->error;
    } else if (widget.kind == "stocks" || ShowsMarkets(widget.kind)) {
        if (ShowsMarkets(widget.kind)) signature << widget.display << '|';
        if (widget.kind == "currencies") {
            signature << widget.base << '|' << std::hexfloat << widget.amount << std::defaultfloat << '|';
        }
        for (const std::string& symbol : UltraDesktopWidgetHub::QuoteSymbols(widget)) {
            const StockQuote* quote = hub_.Quote(symbol);
            signature << settings_.widgets.stocksSource << symbol << ':' << (quote != nullptr);
            if (quote) {
                signature << quote->ok << quote->price << '/' << quote->change << quote->error << quote->source;
                if (ShowsMarkets(widget.kind)) {
                    signature << quote->closes.size() << (quote->closeDays.empty() ? "" : quote->closeDays.back());
                }
            }
            signature << ';';
        }
    } else if (widget.kind == "air") {
        const AirQualityReport* air = hub_.AirQuality();
        signature << settings_.widgets.units << '|' << (air != nullptr);
        if (air) signature << air->ok << air->time << air->error << air->europeanAqi << air->usAqi;
    } else {
        signature << widget.display << '|' << widget.seconds << '|' << TodayInWords();   // the clock's design and date line
    }
    if (!force && signature.str() == view.signature) return false;
    view.signature = signature.str();
    view.data->ClearChildren();
    if (widget.kind == "weather") FillWeather(widget, view);
    else if (widget.kind == "news") FillNews(widget, view);
    else if (widget.kind == "ultranews") FillUltraNews(widget, view);
    else if (widget.kind == "stocks") FillStocks(widget, view);
    else if (widget.kind == "currencies") FillCurrencies(widget, view);
    else if (ShowsMarkets(widget.kind)) FillIndexes(widget, view);
    else if (widget.kind == "co2") FillCo2(widget, view);
    else if (widget.kind == "air") FillAir(widget, view);
    else if (widget.kind == "radio") FillRadio(widget, view);
    else FillClock(widget, view);
    view.card->InvalidateLayout();
    return true;
}

bool UltraDesktopWidgetBoard::FillPlace(const DesktopWidget& widget, CardView& view) {
    const std::string id = view.data->GetIdentifier();
    const std::string& place = PlaceNameOf(widget, settings_.widgets);
    view.card->SetSubtitle(place);
    if (!view.searchNote.empty()) {
        view.data->AddChild(Note(id + ".Search", view.searchNote, view.inner, view.searchFailed));
    } else if (place.empty()) {
        view.data->AddChild(Note(id + ".NoPlace", Tr("Type the name of a town or city and press Enter."), view.inner));
    }
    return !place.empty();
}

void UltraDesktopWidgetBoard::FillWeather(const DesktopWidget& widget, CardView& view) {
    const std::string id = view.data->GetIdentifier();
    if (!FillPlace(widget, view)) return;
    const WeatherReport* report = hub_.Weather(widget);
    if (!WidgetNetworkAvailable()) {
        view.data->AddChild(Note(id + ".Offline", Tr("This build has no network support"), view.inner));
    } else if (!report) {
        view.data->AddChild(Note(id + ".Loading", Tr("Reading the weather..."), view.inner));
    } else if (!report->ok) {
        view.data->AddChild(Note(id + ".Error", TrF("The weather could not be read: {0}", report->error), view.inner, true));
    } else {
        view.data->AddChild(BuildWeatherNow(id + ".Now", *report, view.inner, 64));
        // A card given a height has room for the whole week (it scrolls what does not fit).
        view.data->AddChild(BuildWeatherDays(id + ".Days", *report, view.inner, widget.height > 0 ? 7 : 5));
    }
}

void UltraDesktopWidgetBoard::FillNews(const DesktopWidget& widget, CardView& view) {
    const PanelPalette& colors = PanelColors();
    const std::string id = view.data->GetIdentifier();
    const NewsFeed* feed = hub_.News(widget.feed);
    const bool read = feed && feed->ok;
    // The feed's name, the site it comes from and that site's logo; until it
    // is read, the address.
    std::string site = read ? NewsSiteHost(feed->link, widget.feed) : std::string();
    if (site.rfind("www.", 0) == 0) site.erase(0, 4);
    const NewsSource* offered = FindNewsSource(widget.feed);
    view.card->SetTitle(read && !feed->title.empty() ? feed->title : offered ? offered->name : KindTitle("news"));
    view.card->SetSubtitle(site.empty() ? widget.feed : site);
    if (auto address = view.card->GetSubtitleLabel()) address->SetTooltip(widget.feed);
    const std::string logo = hub_.NewsLogo(widget.feed);
    const auto picture = logo.empty() ? nullptr : UCImage::Get(logo);
    const bool drawable = picture && picture->IsValid();
    view.card->SetIcon(drawable ? logo : std::string());
    CardStyle style = view.card->GetStyle();
    style.iconBackgroundColor = drawable ? LogoTile(*picture, colors.panel) : Colors::Transparent;
    style.iconPadding = style.iconBackgroundColor.a > 0 ? 3.0f : 0.0f;
    view.card->SetStyle(style);
    if (widget.feed.empty()) {
        view.data->AddChild(Note(id + ".NoFeed", Tr("Type the address of a news feed below."), view.inner));
        return;
    }
    if (!WidgetNetworkAvailable()) {
        view.data->AddChild(Note(id + ".Offline", Tr("This build has no network support"), view.inner));
        return;
    }
    if (!feed) {
        view.data->AddChild(Note(id + ".Loading", Tr("Reading the headlines..."), view.inner));
        return;
    }
    if (!feed->ok) {
        view.data->AddChild(Note(id + ".Error", TrF("The feed could not be read: {0}", feed->error), view.inner, true));
        return;
    }
    if (feed->items.empty()) {
        view.data->AddChild(Note(id + ".None", Tr("The feed has no headlines."), view.inner));
        return;
    }
    // Short: a headline has two lines, the rest is cut. Whole: as many as it
    // takes, with a line between one item and the next.
    const bool texts = widget.display == "summary";
    const bool whole = texts || widget.display == "full";
    // A card given a height lists more of them and scrolls.
    const size_t headlines = widget.height > 0 ? kHeadlinesTall : texts ? kHeadlinesWithText : kHeadlines;
    for (size_t i = 0; i < feed->items.size() && i < headlines; ++i) {
        const NewsItem& item = feed->items[i];
        const std::string itemId = id + ".Item" + std::to_string(i);
        std::string tip = texts ? std::string() : item.summary;
        if (!item.published.empty()) tip += (tip.empty() ? "" : "\n") + item.published;
        auto headline = Headline(itemId, item.title, item.link, tip, view.inner);
        if (whole) {
            headline->size.height = CSSLayout::Dimension::Auto();
            headline->SetPadding(3, 4, texts ? 0 : 3, 4);   // its text close under it
            if (texts) {
                ButtonStyle bold = headline->GetStyle();
                bold.fontWeight = FontWeight::Bold;
                headline->SetStyle(bold);
            }
            if (i > 0) {
                auto line = std::make_shared<UltraCanvasSeparator>(false, 1, static_cast<int>(view.inner), colors.edge);
                line->layoutItem.SetFlexShrink(0.0f);
                view.data->AddChild(line);
            }
        }
        view.data->AddChild(headline);
        if (!texts || item.summary.empty() || item.summary == item.title) continue;
        auto text = Line(itemId + ".Text", item.summary, view.inner, 14, 9.5f, colors.muted);
        text->SetWrap(TextWrap::WrapWord);
        text->size.height = CSSLayout::Dimension::Auto();
        text->SetPadding(0, 4, 4, 4);
        if (const std::string link = item.link; !link.empty()) {
            text->SetMouseCursor(UCMouseCursor::Hand);
            text->onClick = [link]() { OpenURL(link); };
        }
        view.data->AddChild(text);
    }
}

void UltraDesktopWidgetBoard::FillUltraNews(const DesktopWidget& widget, CardView& view) {
    const PanelPalette& colors = PanelColors();
    const std::string id = view.data->GetIdentifier();
    const NewsFeed* feed = hub_.UltraNews(widget.feed);
    view.card->SetSubtitle(Tr("From the ULTRA OS team"));
    if (!WidgetNetworkAvailable()) {
        view.data->AddChild(Note(id + ".Offline", Tr("This build has no network support"), view.inner));
        return;
    }
    if (!feed) {
        view.data->AddChild(Note(id + ".Loading", Tr("Reading the news..."), view.inner));
        return;
    }
    if (!feed->ok) {
        view.data->AddChild(Note(id + ".Error", TrF("The news could not be read: {0}", feed->error), view.inner, true));
        return;
    }
    if (feed->items.empty()) {
        view.data->AddChild(Note(id + ".None", Tr("No news yet."), view.inner));
        return;
    }
    // Each post: its category and day in a small line, the title under it as
    // a button that opens the post in the browser. The server sends the
    // pinned ones first.
    const size_t posts = widget.height > 0 ? kHeadlinesTall : kHeadlines;
    for (size_t i = 0; i < feed->items.size() && i < posts; ++i) {
        const NewsItem& item = feed->items[i];
        const std::string itemId = id + ".Post" + std::to_string(i);
        std::string tag = item.categoryName.empty() ? item.category : item.categoryName;
        const std::string day = NewsDay(item.published);
        if (!day.empty()) tag += (tag.empty() ? "" : "  ·  ") + day;
        if (item.pinned) tag = Tr("Pinned") + (tag.empty() ? "" : "  ·  ") + tag;
        if (!tag.empty()) {
            auto meta = Line(itemId + ".Meta", tag, view.inner, 14, 8.5f, NewsCategoryColor(item.category));
            view.data->AddChild(meta);
        }
        const std::string link = item.link;
        auto headline = Headline(itemId, item.title, link, item.summary, view.inner);
        // A pinned post's cover, small, beside its title.
        std::shared_ptr<UCImage> cover;
        if (item.pinned && !item.imageBytes.empty()) {
            auto known = newsCovers_.find(item.image);
            if (known == newsCovers_.end()) {
                std::shared_ptr<UCImage> decoded =
                    UCImageRaster::LoadFromMemory(std::vector<uint8_t>(item.imageBytes.begin(), item.imageBytes.end()));
                known = newsCovers_.emplace(item.image, decoded && decoded->IsValid() ? decoded : nullptr).first;
            }
            cover = known->second;
        }
        if (cover) {
            constexpr float kCover = 40.0f;
            auto row = CreateContainer(itemId + ".Row", 0, 0, view.inner, kCover);
            row->layout.SetFlexRow().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Start);
            row->layoutItem.SetFlexShrink(0.0f);
            auto picture = CreateImageElement(itemId + ".Cover", 0, 0, kCover, kCover);
            picture->SetFitMode(ImageFitMode::Cover);
            picture->LoadFromImage(cover);
            picture->layoutItem.SetFlexShrink(0.0f);
            picture->onClick = [link]() {
                if (!link.empty()) OpenURL(link);
            };
            row->AddChild(picture);
            headline->size.width = CSSLayout::Dimension::Px(view.inner - kCover - 8);
            row->AddChild(headline);
            view.data->AddChild(row);
        } else {
            view.data->AddChild(headline);
        }
    }
    if (!feed->link.empty()) {
        const std::string all = feed->link;
        auto more = CreateButton(id + ".All", 0, 0, view.inner, 28, Tr("All news"));
        ButtonStyle style = more->GetStyle();
        style.normalColor = colors.panel;
        style.hoverColor = colors.raisedHover;
        style.pressedColor = colors.raised;
        style.normalTextColor = colors.muted;
        style.hoverTextColor = colors.linkHover;
        style.pressedTextColor = colors.linkHover;
        style.borderWidth = 0;
        style.fontSize = 9.5f;
        style.textAlign = TextAlignment::Right;
        more->SetStyle(style);
        more->SetGrowToFitText(false);
        more->layoutItem.SetFlexShrink(0.0f);
        more->onClick = [all]() { OpenURL(all); };
        view.data->AddChild(more);
    }
}

void UltraDesktopWidgetBoard::FillStocks(const DesktopWidget& widget, CardView& view) {
    const PanelPalette& colors = PanelColors();
    const std::string id = view.data->GetIdentifier();
    view.card->SetSubtitle(Tr("The day's change against the last close"));
    if (widget.symbols.empty()) {
        view.data->AddChild(Note(id + ".NoSymbols", Tr("No shares chosen yet: Symbols sets them."), view.inner));
        return;
    }
    if (!WidgetNetworkAvailable()) {
        view.data->AddChild(Note(id + ".Offline", Tr("This build has no network support"), view.inner));
        return;
    }
    int index = 0;
    for (const std::string& symbol : widget.symbols) {
        const std::string rowId = id + ".Row" + std::to_string(index++);
        const StockQuote* quote = hub_.Quote(symbol);
        auto row = Row(rowId, 36);
        row->SetBackgroundColor(colors.row);
        row->SetBorders(0, Colors::Transparent, ThemeRadius::Control);
        row->SetPadding(2, 8);
        auto names = CreateContainer(rowId + ".Names", 0, 0, 0, 0);
        names->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        names->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
        auto name = Line(rowId + ".Symbol", symbol, 140, 16, 10.0f, colors.text);
        name->SetFontWeight(FontWeight::Bold);
        names->AddChild(name);
        std::string detail;
        if (!quote) detail = Tr("Reading...");
        else if (!quote->ok) detail = quote->error;
        else detail = quote->name;
        auto company = Line(rowId + ".Name", detail, 140, 14, 8.0f, quote && !quote->ok ? colors.error : colors.muted);
        names->AddChild(company);
        row->AddChild(names);
        if (quote && quote->ok) {
            const std::string currency = quote->currency.empty() ? std::string() : " " + quote->currency;
            // Beside each other, or on a narrow card the change under the price.
            const bool narrow = view.inner < 290;
            auto price = Line(rowId + ".Price", FormatPrice(quote->price) + currency, narrow ? 104 : 96,
                              narrow ? 16 : 18, 10.0f, colors.text);
            price->SetAlignment(TextAlignment::Right);
            // A change with more places than that says less than its percent.
            const int places = PricePlaces(quote->price);
            auto change = Line(rowId + ".Change",
                               places > 4 ? FormatPercentChange(quote->changePercent)
                                          : FormatPriceChange(quote->change, quote->changePercent, std::max(places, 2)),
                               narrow ? 104 : 110, narrow ? 14 : 18, narrow ? 8.5f : 9.0f, ChangeColor(quote->change));
            change->SetAlignment(TextAlignment::Right);
            if (narrow) {
                auto figures = CreateContainer(rowId + ".Figures", 0, 0, 104, 30);
                figures->layout.SetFlexColumn();
                figures->layoutItem.SetFlexShrink(0.0f);
                figures->AddChild(price);
                figures->AddChild(change);
                row->AddChild(figures);
            } else {
                row->AddChild(price);
                row->AddChild(change);
            }
        }
        row->SetTooltip(quote && quote->ok ? quote->name + " (" + symbol + ")" : symbol);
        view.data->AddChild(row);
    }
    AddPriceSource(view, widget.symbols, settings_.widgets.stocksSource);
}

void UltraDesktopWidgetBoard::AddPriceSource(CardView& view, const std::vector<std::string>& symbols,
                                             const std::string& preferred) {
    // Where the prices shown came from; the source asked first before any came.
    bool fromYahoo = false;
    bool fromFinnhub = false;
    for (const std::string& symbol : symbols) {
        const StockQuote* quote = hub_.Quote(symbol);
        if (quote && quote->ok) (quote->source == "finnhub" ? fromFinnhub : fromYahoo) = true;
    }
    if (!fromYahoo && !fromFinnhub) (preferred == "finnhub" ? fromFinnhub : fromYahoo) = true;
    const std::string source = fromYahoo && fromFinnhub ? Tr("Prices from Yahoo Finance and Finnhub, delayed")
                               : fromFinnhub           ? Tr("Prices from Finnhub, delayed")
                                                       : Tr("Prices from Yahoo Finance, delayed");
    auto credit = Line(view.data->GetIdentifier() + ".Source", source, view.inner, 16, 8.0f, PanelColors().muted);
    credit->SetTooltip(Tr("The source is chosen in UOS-Settings: Desktop > Widgets"));
    view.data->AddChild(credit);
}

void UltraDesktopWidgetBoard::FillIndexes(const DesktopWidget& widget, CardView& view) {
    const std::string id = view.data->GetIdentifier();
    const bool graphs = widget.display == "graphs";
    view.card->SetSubtitle(graphs ? Tr("Daily closes of the last month")
                                  : Tr("The day's change against the last close"));
    if (widget.symbols.empty()) {
        view.data->AddChild(Note(id + ".NoSymbols",
                                 widget.kind == "indexes"
                                         ? Tr("No index chosen yet: Indexes chooses them.")
                                         : Tr("No commodity chosen yet: Commodities chooses them."),
                                 view.inner));
        return;
    }
    if (!WidgetNetworkAvailable()) {
        view.data->AddChild(Note(id + ".Offline", Tr("This build has no network support"), view.inner));
        return;
    }
    auto [tiles, width] = MarketTiles(id + ".Tiles", view.inner);
    int index = 0;
    for (const std::string& symbol : widget.symbols) {
        tiles->AddChild(IndexTile(id + ".Index" + std::to_string(index++), symbol, width, graphs));
    }
    view.data->AddChild(tiles);
    if (widget.kind == "commodities") {
        view.data->AddChild(Line(id + ".Source", Tr("Futures prices from Yahoo Finance, delayed"), view.inner, 16, 8.0f,
                                 PanelColors().muted));
    } else {
        AddPriceSource(view, widget.symbols, "yahoo");
    }
}

std::shared_ptr<UltraCanvasContainer> UltraDesktopWidgetBoard::IndexTile(const std::string& id,
                                                                         const std::string& symbol, float width,
                                                                         bool graph) const {
    const PanelPalette& colors = PanelColors();
    const StockQuote* quote = hub_.Quote(symbol);
    const bool ok = quote && quote->ok;
    const StockIndex* known = FindStockIndex(symbol);
    // A commodity's price means nothing without what it is for.
    const Commodity* commodity = FindCommodity(symbol);
    const std::string unit = commodity ? CommodityUnitWords(commodity->unit) : std::string();
    const std::string name = commodity                    ? CommodityName(symbol)
                             : known                      ? known->name
                             : ok && !quote->name.empty() ? quote->name
                                                          : symbol;
    const int places = !ok ? 2 : commodity ? CommodityPlaces(quote->price) : std::max(PricePlaces(quote->price), 2);

    auto tile = MarketTile(id, width, (name == symbol ? symbol : name + " (" + symbol + ")") +
                                              (unit.empty() ? "" : "\n" + unit));
    const float inner = width - 16;

    // Two lines: the name and the level, then what they are of and the day's change.
    auto pair = [&](const std::string& part, const std::string& left, const std::string& right, float rightWidth,
                    float height, float size, const Color& leftColor, const Color& rightColor) {
        return AddPair(*tile, id + part, inner, left, right, rightWidth, height, size, leftColor, rightColor);
    };
    pair(".Level", name, ok ? FormatIndexLevel(quote->price, places) : std::string(), ok ? 100.0f : 0.0f, 18, 10.0f,
         colors.text, colors.text)->SetFontWeight(FontWeight::Bold);
    if (!ok) {
        pair(".Detail", quote ? quote->error : Tr("Reading..."), std::string(), 0, 16, 8.5f,
             quote ? colors.error : colors.muted, colors.muted);
        return tile;
    }
    const bool history = quote->closes.size() >= 2;
    std::string detail;
    // The markets close at different hours: the day a level is of.
    if (!graph && commodity) detail = unit;
    else if (!graph) detail = quote->closeDays.empty() ? symbol : FormatDay(quote->closeDays.back());
    else if (history) detail = TrF("One month: {0}", FormatPercentChange(quote->MonthPercent()));
    // Beside the month's change a narrow card has room for the day's percent alone.
    const bool narrow = (graph && inner < 230) || places > 4;
    pair(".Detail", detail,
         narrow ? FormatPercentChange(quote->changePercent)
                : FormatPriceChange(quote->change, quote->changePercent, places),
         narrow ? 64.0f : 112.0f, 16, 8.5f, colors.muted, ChangeColor(quote->change));
    if (graph) {
        if (history) {
            if (commodity) tile->AddChild(Line(id + ".Unit", unit, inner, 14, 8.0f, colors.muted));
            tile->AddChild(BuildIndexGraph(id + ".Graph", *quote, name, inner,
                                           std::clamp(std::round(inner * 0.3f), 88.0f, 150.0f), colors.row, places));
        } else {
            tile->AddChild(Note(id + ".NoGraph", Tr("No past closes were given to draw a graph from."), inner));
        }
    }
    return tile;
}

// ===== EXCHANGE RATES =====

void UltraDesktopWidgetBoard::FillCurrencies(const DesktopWidget& widget, CardView& view) {
    const std::string id = view.data->GetIdentifier();
    const std::string base = BaseOf(widget);
    const bool graphs = widget.display == "graphs";
    if (view.base) view.base->SetText(base + " ▾");
    view.card->SetSubtitle(graphs ? Tr("Daily rates of the last month")
                                  : TrF("What {0} is worth", AmountOf(widget.amount, -1, base)));
    std::vector<std::string> others;
    for (const std::string& code : widget.symbols) {
        if (code != base) others.push_back(code);
    }
    if (others.empty()) {
        view.data->AddChild(Note(id + ".NoSymbols", Tr("No currency chosen yet: Currencies chooses them."), view.inner));
        return;
    }
    if (!WidgetNetworkAvailable()) {
        view.data->AddChild(Note(id + ".Offline", Tr("This build has no network support"), view.inner));
        return;
    }
    auto [tiles, width] = MarketTiles(id + ".Tiles", view.inner);
    int index = 0;
    std::set<std::string> official;
    for (const std::string& code : others) {
        if (CurrencyRate rate = RateOf(base, code); rate.quote.closes.size() >= 2) official.merge(rate.official);
        tiles->AddChild(CurrencyTile(id + ".Currency" + std::to_string(index++), widget, code, width, graphs));
    }
    view.data->AddChild(tiles);
    auto credit = Line(id + ".Source", Tr("Rates from Yahoo Finance, delayed"), view.inner, 16, 8.0f,
                       PanelColors().muted);
    std::string about = Tr("The rate banks trade at. Your bank or card uses a rate of its own and may charge a fee.");
    if (IsCryptocurrency(base) || std::any_of(others.begin(), others.end(), IsCryptocurrency)) {
        about += "\n" + Tr("A cryptocurrency's change is that of the last 24 hours.");
    }
    credit->SetTooltip(about);
    view.data->AddChild(credit);
    if (!graphs) return;
    for (const std::string& source : official) {
        const bool ecb = source == "ecb";
        auto past = Line(id + ".Past." + source,
                         ecb ? Tr("Past days: European Central Bank") : Tr("Past days: central banks, by Frankfurter"),
                         view.inner, 16, 8.0f, PanelColors().muted);
        past->SetTooltip(ecb ? Tr("The reference rates it sets each working day, for about thirty currencies.")
                             : Tr("Put together by frankfurter.dev from the rates of many central banks, for the "
                                  "currencies the European Central Bank sets none for."));
        view.data->AddChild(past);
    }
}

CurrencyRate UltraDesktopWidgetBoard::RateOf(const std::string& base, const std::string& code) const {
    return RateBetween(base, code, hub_.Quote(CurrencySymbol(base)), hub_.Quote(CurrencySymbol(code)),
                       {hub_.EcbRates(), hub_.BankRates(base), hub_.BankRates(code)});
}

std::shared_ptr<UltraCanvasContainer> UltraDesktopWidgetBoard::CurrencyTile(const std::string& id,
                                                                            const DesktopWidget& widget,
                                                                            const std::string& code, float width,
                                                                            bool graph) const {
    const PanelPalette& colors = PanelColors();
    const std::string base = BaseOf(widget);
    const CurrencyRate rate = RateOf(base, code);
    const StockQuote& quote = rate.quote;
    const bool ok = rate.have && quote.ok;
    // The amount in this currency; of one, the rate with all its places.
    const bool converted = widget.amount != 1;
    const double amount = widget.amount * quote.price;
    const int places = RatePlaces(quote.price);
    // Under it the rate the amount was reckoned with, or of one the other way round.
    const std::string oneOfBase = "1 " + base + " = " + AmountOf(quote.price, places, code);
    const double back = ok ? 1 / quote.price : 0;
    const std::string oneOfThis = "1 " + code + " = " + AmountOf(back, RatePlaces(back), base);

    auto tile = MarketTile(id, width, CurrencyWithCode(code) + (ok ? "\n" + oneOfBase + "\n" + oneOfThis : ""));
    const float inner = width - 16;
    // The name and "267.60 USD"; on a narrow card the code and the figure, which both fit.
    const bool narrow = inner < 250;
    const std::string name = narrow || CurrencyName(code).empty() ? code : CurrencyName(code);
    const int shownPlaces = converted ? AmountPlaces(code, amount) : places;
    AddPair(*tile, id + ".Level", inner, name,
            !ok      ? std::string()
            : narrow ? UltraLocalisation::FormatNumber(amount, shownPlaces)
                     : AmountOf(amount, shownPlaces, code),
            ok ? 134.0f : 0.0f, 18, 10.0f, colors.text, colors.text)->SetFontWeight(FontWeight::Bold);
    if (!ok) {
        AddPair(*tile, id + ".Detail", inner, rate.have ? quote.error : Tr("Reading..."), std::string(), 0, 16, 8.5f,
                rate.have ? colors.error : colors.muted, colors.muted);
        return tile;
    }
    const bool history = quote.closes.size() >= 2;
    const std::string& reckoned = converted ? oneOfBase : oneOfThis;
    std::string detail = reckoned;
    if (graph) {
        detail = history ? TrF("One month: {0}", FormatPercentChange(quote.MonthPercent())) : std::string();
    }
    // A change with more places than a rate usually has says less than its percent.
    const bool percentOnly = graph || places > 4;
    AddPair(*tile, id + ".Detail", inner, detail,
            percentOnly ? FormatPercentChange(quote.changePercent)
                        : FormatPriceChange(quote.change, quote.changePercent, places),
            percentOnly ? 64.0f : 112.0f, 16, 8.5f, colors.muted, ChangeColor(quote.change));
    if (graph) {
        tile->AddChild(Line(id + ".Rate", reckoned, inner, 14, 8.0f, colors.muted));
        if (history) {
            tile->AddChild(BuildIndexGraph(id + ".Graph", quote, base + "/" + code, inner,
                                           std::clamp(std::round(inner * 0.3f), 88.0f, 150.0f), colors.row, places));
        } else {
            tile->AddChild(Note(id + ".NoGraph",
                                quote.closesDoubtful ? Tr("The past rates given do not fit today's: no graph is drawn.")
                                                     : Tr("No past closes were given to draw a graph from."),
                                inner));
        }
    }
    return tile;
}

// ===== THE EARTH AND THE AIR =====

bool UltraDesktopWidgetBoard::FillEarth(const DesktopWidget& widget, CardView& view) {
    const PanelPalette& colors = PanelColors();
    const std::string id = view.data->GetIdentifier();
    const EarthPicture* picture = hub_.Earth(widget.display);
    const EarthView* area = FindEarthView(widget.display);
    const bool there = WidgetNetworkAvailable() && area && picture && picture->ok;
    if (there && !view.earth) {
        view.earth = std::make_shared<UltraDesktopEarthPlayer>(id + ".Player", hub_.EarthPictures());
        view.earth->onShown = [this, widgetId = widget.id]() { EarthShown(widgetId); };
    }
    // As wide as the card, in the area's own proportions.
    const float width = view.inner - 2;
    if (there) view.earth->Show(*area, hub_.EarthTimes(widget.display), *picture, widget.period, width);
    const bool readable = there && !view.earth->Unreadable();
    // Around the player all stays as it is until another picture is chosen.
    std::ostringstream signature;
    signature << widget.display << '|' << settings_.widgets.units << '|' << view.inner << '|' << (picture != nullptr)
              << there << readable << (picture && !picture->ok ? picture->error : std::string());
    if (signature.str() == view.signature) {
        if (readable) ShowEarthCredit(widget, view);
        return false;
    }
    view.signature = signature.str();
    view.data->ClearChildren();
    view.credit.reset();
    view.card->InvalidateLayout();
    view.card->SetSubtitle(EarthViewName(widget.display));
    if (!WidgetNetworkAvailable()) {
        view.data->AddChild(Note(id + ".Offline", Tr("This build has no network support"), view.inner));
        return true;
    }
    if (!picture || !area) {
        view.data->AddChild(Note(id + ".Loading", Tr("Reading..."), view.inner));
        return true;
    }
    if (!readable) {
        view.data->AddChild(Note(id + ".Error",
                                 TrF("The picture could not be read: {0}",
                                     picture->ok ? Tr("The service's answer could not be read") : picture->error),
                                 view.inner, true));
        return true;
    }
    view.data->AddChild(view.earth);

    if (widget.display == "sea") {
        // GIBS's own colours for this layer, half a degree apart.
        static const std::vector<Color> kColours = {
                {107, 0, 219},   {145, 9, 204},   {8, 124, 251},  {3, 248, 250}, {118, 255, 140}, {191, 244, 163},
                {194, 202, 184}, {249, 248, 141}, {255, 194, 9},  {255, 130, 0}, {249, 1, 19},    {222, 0, 125},
                {128, 0, 0}};
        const bool imperial = settings_.widgets.units == "imperial";
        const std::string degree = imperial ? " °F" : " °C";
        const std::string end = (imperial ? UltraLocalisation::FormatNumber(5.4, 1) : UltraLocalisation::FormatInteger(3)) +
                                degree;
        view.data->AddChild(BuildColourScale(id + ".Scale", kColours, "−" + end,
                                             UltraLocalisation::FormatInteger(0) + degree, "+" + end));
        auto note = Line(id + ".ElNino",
                         Tr("A red band along the equator west of South America is El Niño, a blue one La Niña."), width,
                         width >= 560 ? 14 : 28, 8.5f, colors.muted);
        note->SetWrap(TextWrap::WrapWord);
        view.data->AddChild(note);
    } else if (widget.display == "rain") {
        // 0.1 to 40 mm an hour, each step about 1.7 times the one before.
        static const std::vector<Color> kColours = {
                {0, 118, 78},  {0, 151, 31},   {45, 184, 0},  {133, 212, 0}, {195, 228, 0}, {247, 217, 0},
                {255, 144, 17}, {255, 89, 39}, {255, 13, 13}, {212, 0, 0},   {156, 0, 0},   {82, 0, 0}};
        view.data->AddChild(BuildColourScale(id + ".Scale", kColours, Tr("Light rain"), std::string(),
                                             Tr("Heavy rain")));
        view.data->AddChild(Line(id + ".Snow", Tr("Snow is blue."), width, 14, 8.5f, colors.muted));
    }
    if (area->daylightUntil > area->daylightFrom) {
        view.data->AddChild(Line(id + ".Daylight", Tr("Taken by daylight: at night the last one stays."), width, 14,
                                 8.5f, colors.muted));
    }
    // JMA asks for three names, more than a narrow card's line holds.
    const bool twoLines = width < 300 && (area->service == EarthView::Service::Jma ||
                                          area->service == EarthView::Service::JmaMap);
    view.credit = Line(id + ".Source", std::string(), width, twoLines ? 28 : 16, 8.0f, colors.muted);
    if (twoLines) view.credit->SetWrap(TextWrap::WrapWord);
    ShowEarthCredit(widget, view);
    view.data->AddChild(view.credit);
    return true;
}

// When the picture on show was taken, and by whom.
void UltraDesktopWidgetBoard::ShowEarthCredit(const DesktopWidget& widget, CardView& view) {
    const EarthView* area = FindEarthView(widget.display);
    const EarthPicture* picture = hub_.Earth(widget.display);
    if (!view.credit || !view.earth || !area || !picture) return;
    const std::string& time = view.earth->ShownTime().empty() ? picture->time : view.earth->ShownTime();
    const std::string text = TrF("{0} · Picture from {1}", FormatMoment(time), EarthServiceName(area->service));
    if (view.credit->GetText() == text) return;
    view.credit->SetText(text);
    view.credit->SetTooltip(EarthServiceCredit(*area, time));
}

void UltraDesktopWidgetBoard::EarthShown(const std::string& id) {
    const DesktopWidget* widget = settings_.widgets.FindWidget(id);
    const auto found = views_.find(id);
    if (!widget || found == views_.end() || !found->second.earth) return;
    if (found->second.credit && !found->second.earth->Unreadable()) {
        ShowEarthCredit(*widget, found->second);
    } else if (FillCard(*widget, found->second, false)) {
        cards_->InvalidateLayout();
        RequestRedraw();
    }
}

void UltraDesktopWidgetBoard::FillCo2(const DesktopWidget& widget, CardView& view) {
    const PanelPalette& colors = PanelColors();
    const std::string id = view.data->GetIdentifier();
    view.card->SetSubtitle(Tr("Worldwide average"));
    const Co2Report* co2 = hub_.Co2();
    if (!WidgetNetworkAvailable()) {
        view.data->AddChild(Note(id + ".Offline", Tr("This build has no network support"), view.inner));
        return;
    }
    if (!co2) {
        view.data->AddChild(Note(id + ".Loading", Tr("Reading..."), view.inner));
        return;
    }
    if (!co2->ok) {
        view.data->AddChild(Note(id + ".Error", TrF("The CO₂ level could not be read: {0}", co2->error), view.inner,
                                 true));
        return;
    }
    const float width = view.inner - 2;
    auto top = Row(id + ".Level", 50);
    auto number = Line(id + ".Number", UltraLocalisation::FormatNumber(co2->level, 1), 112, 46, 28.0f, colors.text);
    number->SetFontWeight(FontWeight::Bold);
    top->AddChild(number);
    auto words = CreateContainer(id + ".Words", 0, 0, 0, 0);
    words->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    words->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    // A narrow card has room for the short word alone.
    auto unit = Line(id + ".Unit", width < 280 ? std::string("ppm") : Tr("parts per million"), width - 120, 18, 10.0f,
                     colors.text);
    unit->SetTooltip(Tr("parts per million"));
    words->AddChild(unit);
    words->AddChild(Line(id + ".Day", FormatDay(co2->day), width - 120, 16, 8.5f, colors.muted));
    top->AddChild(words);
    view.data->AddChild(top);

    constexpr float kAmount = 72;
    auto risen = [](double by) { return (by > 0 ? "+" : "") + UltraLocalisation::FormatNumber(by, 1) + " ppm"; };
    if (co2->yearBefore > 0) {
        view.data->AddChild(FigureRow(id + ".Year", Tr("In one year"), risen(co2->level - co2->yearBefore),
                                      std::string(), colors.text, kAmount));
    }
    if (co2->decadeBefore > 0) {
        view.data->AddChild(FigureRow(id + ".Decade", Tr("In ten years"), risen(co2->level - co2->decadeBefore),
                                      std::string(), colors.text, kAmount));
    }
    if (!co2->yearLevels.empty()) {
        view.data->AddChild(FigureRow(id + ".History", TrF("Since {0}", std::to_string(kCo2FirstYear)),
                                      risen(co2->level - co2->yearLevels.front()), std::string(), colors.text, kAmount));
    }
    view.data->AddChild(FigureRow(
            id + ".Industry", Tr("Since before industry"),
            FormatPercentChange((co2->level / kCo2BeforeIndustry - 1.0) * 100.0, 0),
            TrF("About {0} ppm around the year 1750", UltraLocalisation::FormatInteger(static_cast<long long>(kCo2BeforeIndustry))),
            colors.text, 46));

    if (view.display && !co2->days.empty() && !co2->years.empty()) {
        view.display->SetSegmentText(0, YearSpan(std::to_string(co2->years.front()), std::to_string(co2->years.back())));
        view.display->SetSegmentText(1, YearSpan(co2->days.front().substr(0, 4), co2->days.back().substr(0, 4)));
    }
    const bool history = widget.display != "recent";
    const Color measured = GraphLineColor();
    std::vector<std::string> days;
    std::vector<DayLine> lines;
    if (history) {
        // Each year; the years before there were measurements in another colour.
        DayLine air{Tr("Measured in the air"), co2->yearLevels, measured};
        DayLine ice{Tr("From ice cores"), {}, colors.light ? Color(0, 121, 107) : Color(77, 208, 190)};
        for (size_t i = 0; i < co2->years.size(); ++i) {
            days.push_back(std::to_string(co2->years[i]));
            // One year on, to meet the other line.
            if (co2->years[i] <= kCo2FirstMeasured) ice.values.push_back(co2->yearLevels[i]);
            if (co2->years[i] < kCo2FirstMeasured) air.values[i] = std::nan("");
        }
        lines = {air, ice};
    } else {
        // The level breathes with the plants of the north: the line without
        // the seasons shows where it goes.
        days = co2->days;
        lines = {{Tr("Level"), co2->levels, measured},
                 {Tr("Without the seasons"), co2->trend, colors.light ? Color(200, 90, 0) : Color(255, 159, 67)}};
    }
    if (days.size() >= 2) {
        view.data->AddChild(BuildDayGraph(id + ".Graph", days, lines, width,
                                          std::clamp(std::round(width * 0.36f), 96.0f, 220.0f), colors.panel, 1));
        // What the lines are, in the order of their years.
        if (history) std::swap(lines[0], lines[1]);
        const float first = history ? 0.45f : 0.35f;
        auto legend = Row(id + ".Legend", 14);
        for (size_t i = 0; i < lines.size(); ++i) {
            const std::string part = id + ".Key" + std::to_string(i);
            auto swatch = CreateContainer(part, 0, 0, 10, 3);
            swatch->SetElementSize(Size2Df(10, 3));
            swatch->SetBackgroundColor(lines[i].color);
            swatch->layoutItem.SetFlexShrink(0.0f);
            legend->AddChild(swatch);
            legend->AddChild(Line(part + ".Text", lines[i].name, std::floor((width - 44) * (i == 0 ? first : 1 - first)),
                                  14, 8.0f, colors.muted));
        }
        view.data->AddChild(legend);
    }
    auto credit = Line(id + ".Source", Tr("CO₂ level from NOAA") + (history ? " · Meinshausen et al. 2017" : ""), width,
                       16, 8.0f, colors.muted);
    // Names, the same in every language.
    credit->SetTooltip(std::string("NOAA Global Monitoring Laboratory (gml.noaa.gov/ccgg/trends)") +
                       (history ? "\nMeinshausen et al. 2017 (doi:10.5194/gmd-10-2057-2017, CC BY 3.0)" : ""));
    view.data->AddChild(credit);
}

void UltraDesktopWidgetBoard::FillClock(const DesktopWidget& widget, CardView& view) {
    const PanelPalette& colors = PanelColors();
    const std::string id = view.data->GetIdentifier();
    view.card->SetSubtitle(TodayInWords());
    auto face = CreateGaugeDiagramElement(id + ".Face", 0, 0, view.inner, 200);
    face->SetMode(GaugeMode::AnalogClock);
    GaugeClockDesign design = GaugeClockDesign::Classic;
    GetGaugeClockDesignById(widget.display, design);
    face->SetClockDesign(design);
    face->SetClockSeconds(widget.seconds);
    face->SetBackgroundColor(colors.panel);
    face->SetTextColor(colors.text);
    face->SetClockHandColor(colors.text);
    face->SetClockTickColor(colors.muted);
    face->SetTrackColor(colors.row);
    face->SetGaugeColor(colors.link);
    face->SetShowLabels(true);
    if (widget.height > 0) {
        // The face fills the card's height, as large as it is made.
        face->SetElementSize(CSSLayout::Dimension::Px(view.inner), CSSLayout::Dimension::Px(120));
        face->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(0.0f);
    } else {
        face->SetElementSize(Size2Df(view.inner, 200));
        face->layoutItem.SetFlexShrink(0.0f);
    }
    view.data->AddChild(face);
}

// ===== THE SYSTEM MONITOR =====

void UltraDesktopWidgetBoard::BuildSystem(CardView& view) {
    const PanelPalette& colors = PanelColors();
    const std::string id = view.data->GetIdentifier();
    view.data->ClearChildren();
    view.gauges.clear();
    view.graph.reset();
    view.lines.clear();
    view.systemWidth = view.inner;
    // Three rings side by side: the processor, the memory, the disk.
    auto rings = Row(id + ".Rings", 112);
    rings->layout.SetFlexJustifyContent(CSSLayout::JustifyContent::SpaceBetween);
    const char* names[] = {"CPU", "Memory", "Disk"};
    const std::string titles[] = {Tr("Processor"), Tr("Memory"), Tr("Disk")};
    for (int i = 0; i < 3; ++i) {
        auto ring = CreateGaugeDiagramElement(id + "." + names[i], 0, 0, 100, 112);
        ring->SetMode(GaugeMode::CircularRing);
        ring->SetTitle(titles[i]);
        ring->SetUnit("%");
        ring->SetDecimalPlaces(0);
        ring->SetMinValue(0);
        ring->SetMaxValue(100);
        ring->SetRingThickness(8.0f);
        ring->SetBackgroundColor(colors.panel);
        ring->SetTextColor(colors.text);
        ring->SetTrackColor(colors.inset);
        ring->SetGaugeColor(LoadColor(0));
        ring->SetValue(0);
        ring->SetElementSize(Size2Df(100, 112));
        ring->layoutItem.SetFlexShrink(0.0f);
        rings->AddChild(ring);
        view.gauges.push_back(ring);
    }
    view.data->AddChild(rings);

    auto caption = Line(id + ".GraphCaption", Tr("Processor load, last two minutes"), view.inner, 14, 8.0f,
                        colors.muted);
    view.data->AddChild(caption);
    view.graph = std::make_shared<UsageGraph>(id + ".Graph", view.inner, 56, UltraDesktopWidgetHub::kSystemHistory);
    view.data->AddChild(view.graph);

    // The figures in words: memory, disk, network.
    for (const char* line : {"MemoryLine", "DiskLine", "NetworkLine"}) {
        auto label = Line(id + "." + line, std::string(), view.inner, 16, 9.5f, colors.text);
        view.data->AddChild(label);
        view.lines.push_back(label);
    }
}

void UltraDesktopWidgetBoard::FillSystem(CardView& view) {
    const SystemReading* reading = hub_.System();
    if (view.gauges.size() < 3 || view.lines.size() < 3) return;
    // A share not known (yet) shows a dash rather than 0 %.
    auto setRing = [](UltraCanvasGaugeDiagramElement& ring, std::optional<double> percent) {
        const double value = percent ? std::clamp(*percent, 0.0, 100.0) : 0.0;
        ring.SetRingCenterContent(percent ? GaugeRingCenterContent::NoContent : GaugeRingCenterContent::TextLabel);
        ring.SetRingValueText(percent.has_value());
        ring.SetRingCenterLabel("\xE2\x80\x93");   // –
        ring.SetGaugeColor(LoadColor(value));
        ring.SetValue(value);
    };
    if (!reading) {
        view.card->SetSubtitle(Tr("Reading..."));
        return;
    }
    if (!reading->ok) {
        view.card->SetSubtitle(Tr("This system's figures cannot be read"));
        return;
    }
    view.card->SetSubtitle(reading->logicalCores > 0 ? TrF("{0} processor threads", reading->logicalCores)
                                                     : std::string());
    setRing(*view.gauges[0], reading->cpuPercent);
    setRing(*view.gauges[1], MemoryPercent(*reading));
    setRing(*view.gauges[2], DiskUsedPercent(*reading));
    view.gauges[0]->SetTooltip(reading->cpuPercent ? TrF("Processor: {0} busy",
                                                         UltraLocalisation::FormatPercent(*reading->cpuPercent / 100.0, 0))
                               : reading->cpuMeasured ? Tr("Processor: measuring...")
                                                      : Tr("Processor: not measured on this system"));
    view.graph->Show(hub_.CpuHistory());

    view.lines[0]->SetText(reading->memoryTotal > 0
                                   ? TrF("Memory: {0} of {1} in use",
                                         UltraLocalisation::FormatFileSize(reading->memoryUsed),
                                         UltraLocalisation::FormatFileSize(reading->memoryTotal))
                                   : Tr("Memory: not known"));
    view.lines[1]->SetText(reading->diskTotal > 0
                                   ? TrF("Disk: {0} free of {1}", UltraLocalisation::FormatFileSize(reading->diskFree),
                                         UltraLocalisation::FormatFileSize(reading->diskTotal))
                                   : Tr("Disk: not known"));
    view.lines[1]->SetTooltip(reading->diskPath.empty() ? std::string()
                                                         : TrF("The drive that holds {0}", reading->diskPath));
    const TrafficSample traffic = hooks_.traffic ? hooks_.traffic() : TrafficSample{};
    view.lines[2]->SetText(TrF("Network: ↓ {0}/s   ↑ {1}/s",
                               UltraLocalisation::FormatFileSize(static_cast<unsigned long long>(traffic.down)),
                               UltraLocalisation::FormatFileSize(static_cast<unsigned long long>(traffic.up))));
}

// ===== THE MEMORY =====

void UltraDesktopWidgetBoard::BuildMemory(CardView& view) {
    const PanelPalette& colors = PanelColors();
    const std::string id = view.data->GetIdentifier();
    view.data->ClearChildren();
    view.graph.reset();
    view.lines.clear();
    view.systemWidth = view.inner;
    view.data->AddChild(Line(id + ".GraphCaption", Tr("Share of the memory, last two minutes"), view.inner, 14, 8.0f,
                             colors.muted));
    view.graph = std::make_shared<UsageGraph>(id + ".Graph", view.inner, 84, UltraDesktopWidgetHub::kSystemHistory);
    view.data->AddChild(view.graph);

    // A row for each part, which is the graph's legend too: its line's colour,
    // what it is, how much and what share. What is unused has no line - it is
    // what the others leave - and an empty key.
    struct Part {
        const char* name;
        std::string title;
        std::string tip;
    };
    const Part parts[] = {
        {"Applications", Tr("Applications"), Tr("Held by programs, those running in the background too")},
        {"System", Tr("System"), Tr("Held by the operating system itself")},
        {"Cache", Tr("Cache"),
         Tr("Files kept in memory so that they open faster; given back when a program needs the room")},
        {"Unused", Tr("Unused"), Tr("Not used for anything at the moment")},
    };
    for (size_t i = 0; i < std::size(parts); ++i) {
        const std::string rowId = id + "." + parts[i].name;
        const bool drawn = i < 3;
        auto row = Row(rowId, 24);
        row->SetBackgroundColor(colors.row);
        row->SetBorders(0, Colors::Transparent, ThemeRadius::Control);
        row->SetPadding(2, 8);
        row->SetTooltip(parts[i].tip);
        auto key = CreateContainer(rowId + ".Key", 0, 0, 10, 10);
        key->SetElementSize(Size2Df(10, 10));
        key->SetBackgroundColor(drawn ? MemoryPartColor(i) : Colors::Transparent);
        key->SetBorders(drawn ? 0 : 1, drawn ? Colors::Transparent : colors.muted, 3);
        key->layoutItem.SetFlexShrink(0.0f);
        row->AddChild(key);
        auto name = Line(rowId + ".Name", parts[i].title, 100, 18, 9.5f, colors.text);
        name->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f);
        row->AddChild(name);
        auto amount = Line(rowId + ".Amount", std::string(), 76, 18, 9.5f, colors.text);
        amount->SetAlignment(TextAlignment::Right);
        row->AddChild(amount);
        auto share = Line(rowId + ".Share", std::string(), 44, 18, 9.5f, colors.muted);
        share->SetAlignment(TextAlignment::Right);
        // A card made narrow keeps the names whole; the graph shows the shares.
        share->SetVisible(view.inner >= kMemoryShareWidth);
        row->AddChild(share);
        view.data->AddChild(row);
        view.lines.push_back(amount);
        view.lines.push_back(share);
    }
}

void UltraDesktopWidgetBoard::FillMemoryCard(CardView& view) {
    const SystemReading* reading = hub_.System();
    if (!view.graph || view.lines.size() < 8) return;
    const std::optional<MemoryShares> shares = reading ? SharesOfMemory(*reading) : std::nullopt;
    if (!reading) {
        view.card->SetSubtitle(Tr("Reading..."));
    } else if (reading->memoryTotal == 0) {
        view.card->SetSubtitle(Tr("Memory: not known"));
    } else {
        view.card->SetSubtitle(TrF("{0} of {1} in use", UltraLocalisation::FormatFileSize(reading->memoryUsed),
                                   UltraLocalisation::FormatFileSize(reading->memoryTotal)));
    }
    // A figure not known (yet) shows a dash rather than 0.
    auto setPart = [&](size_t part, uint64_t bytes, double percent) {
        view.lines[part * 2]->SetText(shares ? UltraLocalisation::FormatFileSize(bytes) : "\xE2\x80\x93");   // –
        view.lines[part * 2 + 1]->SetText(shares ? UltraLocalisation::FormatPercent(percent / 100.0, 0)
                                                 : std::string());
    };
    const MemoryUsage usage = shares ? *reading->memoryUsage : MemoryUsage{};
    const MemoryShares now = shares.value_or(MemoryShares{});
    setPart(0, usage.applicationBytes, now.applications);
    setPart(1, usage.systemBytes, now.system);
    setPart(2, usage.cacheBytes, now.cache);
    setPart(3, usage.freeBytes, now.unused);

    std::vector<UsageGraph::Load> loads(3);
    for (size_t part = 0; part < loads.size(); ++part) loads[part].color = MemoryPartColor(part);
    for (const MemoryShares& then : hub_.MemoryHistory()) {
        loads[0].values.push_back(then.applications);
        loads[1].values.push_back(then.system);
        loads[2].values.push_back(then.cache);
    }
    view.graph->Show(std::move(loads));
}

// ===== AIR QUALITY =====

void UltraDesktopWidgetBoard::FillAir(const DesktopWidget& widget, CardView& view) {
    const PanelPalette& colors = PanelColors();
    const std::string id = view.data->GetIdentifier();
    if (!FillPlace(widget, view)) return;
    const AirQualityReport* air = hub_.AirQuality();
    if (!WidgetNetworkAvailable()) {
        view.data->AddChild(Note(id + ".Offline", Tr("This build has no network support"), view.inner));
        return;
    }
    if (!air) {
        view.data->AddChild(Note(id + ".Loading", Tr("Reading the air quality..."), view.inner));
        return;
    }
    if (!air->ok) {
        view.data->AddChild(Note(id + ".Error", TrF("The air quality could not be read: {0}", air->error), view.inner, true));
        return;
    }

    // The index, large, in its band's colour, with its words.
    std::string scale = AirQualityScale(settings_.widgets.units);
    int index = scale == "us" ? air->usAqi : air->europeanAqi;
    if (index < 0) {   // the other index when this one is missing
        scale = scale == "us" ? "european" : "us";
        index = scale == "us" ? air->usAqi : air->europeanAqi;
    }
    const int band = AirQualityBand(scale, index);
    auto top = Row(id + ".Index", 56);
    auto number = Line(id + ".Number", index >= 0 ? UltraLocalisation::FormatInteger(index) : "-", 74, 50, 30.0f,
                       AirBandColor(band));
    number->SetFontWeight(FontWeight::Bold);
    top->AddChild(number);
    auto words = CreateContainer(id + ".Words", 0, 0, 0, 0);
    words->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    words->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    auto level = Line(id + ".Level", AirQualityWords(scale, band), 230, 22, 13.0f, colors.text);
    level->SetFontWeight(FontWeight::Bold);
    words->AddChild(level);
    words->AddChild(Line(id + ".Scale",
                         scale == "us" ? Tr("US air quality index") : Tr("European air quality index"), 230, 16,
                         8.5f, colors.muted));
    top->AddChild(words);
    view.data->AddChild(top);

    // The figures behind it, a row each.
    int row = 0;
    auto figure = [&](const std::string& name, const std::string& value, const std::string& tip,
                      const Color& valueColor) {
        view.data->AddChild(FigureRow(id + ".Row" + std::to_string(row++), name, value, tip, valueColor));
    };
    figure(Tr("Fine dust (PM2.5)"), Micrograms(air->pm25), Tr("Particles under 2.5 micrometres"), colors.text);
    figure(Tr("Dust (PM10)"), Micrograms(air->pm10), Tr("Particles under 10 micrometres"), colors.text);
    figure(Tr("Ozone"), Micrograms(air->ozone), std::string(), colors.text);
    figure(Tr("Nitrogen dioxide"), Micrograms(air->nitrogenDioxide), std::string(), colors.text);
    if (air->uvIndex >= 0) {
        const int uv = UvBand(air->uvIndex);
        figure(Tr("UV index"), TrF("{0} · {1}", UltraLocalisation::FormatNumber(air->uvIndex, 1), UvWords(uv)),
               std::string(), uv >= 2 ? AirBandColor(uv + 1) : colors.text);
    }

    // Pollen: the kinds in the air now; a word when there is none, or no forecast here.
    view.data->AddChild(Line(id + ".PollenTitle", Tr("Pollen"), view.inner, 18, 10.0f, colors.text));
    bool any = false;
    for (const PollenReading& pollen : air->pollen) {
        const int pollenBand = PollenBand(pollen.kind, pollen.grains);
        if (pollenBand == 0) continue;
        any = true;
        figure(PollenName(pollen.kind),
               TrF("{0} · {1}", PollenWords(pollenBand),
                   TrF("{0} grains/m³", UltraLocalisation::FormatNumber(pollen.grains, 0))),
               std::string(), pollenBand >= 2 ? AirBandColor(pollenBand + 1) : colors.text);
    }
    if (!any) {
        view.data->AddChild(Note(id + ".NoPollen", air->pollen.empty()
                                                           ? Tr("No pollen forecast for this place (Europe only).")
                                                           : Tr("No pollen in the air now."),
                                 view.inner));
    }
    auto credit = Line(id + ".Source", Tr("Air quality from Open-Meteo (Copernicus CAMS)"), view.inner, 16, 8.0f,
                       colors.muted);
    view.data->AddChild(credit);
}

// ===== THE RADIO =====

// The player on the card: a round button, the station and what is on.
void UltraDesktopWidgetBoard::AddRadio(const DesktopWidget& widget, CardView& view) {
    const std::string id = view.card->GetIdentifier();
    const std::string widgetId = widget.id;
    auto line = Row(id + ".Player", 44);
    line->layout.SetFlexGap(12);
    view.play = CreateButton(id + ".Play", 0, 0, kPlayButton, kPlayButton, std::string());
    // Green, as the board's own button that adds: the one on the card to press.
    ButtonStyle style = view.play->GetStyle();
    style.normalColor = Color(31, 136, 61);
    style.hoverColor = Color(26, 115, 52);
    style.pressedColor = Color(20, 92, 42);
    style.normalTextColor = style.hoverTextColor = style.pressedTextColor = Colors::White;
    style.borderWidth = 0;
    style.cornerRadius = kPlayButton / 2;
    view.play->SetStyle(style);
    view.play->layoutItem.SetFlexShrink(0.0f);
    view.play->onClick = [this, widgetId]() { Later([this, widgetId]() { PlayOrStop(widgetId); }); };
    line->AddChild(view.play);
    auto words = CreateContainer(id + ".OnAir", 0, 0, 0, 44);
    words->layout.SetFlexColumn().SetFlexGap(2).SetFlexAlignItems(CSSLayout::AlignItems::Stretch)
            .SetFlexJustifyContent(CSSLayout::JustifyContent::Center);
    words->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    for (auto* label : {&view.station, &view.onAir}) {
        *label = Line(id + (label == &view.station ? ".Station" : ".Title"), std::string(), 200,
                      label == &view.station ? 20.0f : 17.0f, label == &view.station ? 12.0f : 9.5f, PanelColors().text);
        (*label)->SetMinFontSize(0);   // a long name is cut, and whole in the tooltip
        (*label)->SetWrap(TextWrap::WrapNone);
        words->AddChild(*label);
    }
    view.station->SetFontWeight(FontWeight::Bold);
    line->AddChild(words);
    view.card->AddContent(line);

    view.edit = Row(id + ".Edit", 32);
    view.input = CreateTextInput(id + ".Input", 0, 0, 200, 28);
    StyleWidgetInput(*view.input);
    view.input->SetPlaceholder(Tr("A station's name, or its stream's address"));
    view.input->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f);
    view.input->onEnterPressed = [this, widgetId](const std::string&) {
        Later([this, widgetId]() { ApplyEdit(widgetId); });
        return true;
    };
    view.edit->AddChild(view.input);
    auto search = CreateButton(id + ".Search", 0, 0, 70, 28, Tr("Search"));
    search->layoutItem.SetFlexShrink(0.0f);
    search->onClick = [this, widgetId]() { Later([this, widgetId]() { ApplyEdit(widgetId); }); };
    view.edit->AddChild(search);
    view.edit->SetVisible(false);
    view.card->AddContent(view.edit);
}

// The volume at the left end of the buttons' row, then the search and the choice of stations.
void UltraDesktopWidgetBoard::AddRadioActions(const DesktopWidget& widget, CardView& view) {
    const std::string id = view.card->GetIdentifier();
    const std::string widgetId = widget.id;
    auto speaker = CreateImageElement(id + ".Speaker", 18, 18);
    speaker->LoadFromFile(NormalizePath(GetResourcesDir() + "media/icons/volume-2.svg"));
    speaker->SetFitMode(ImageFitMode::Contain);
    speaker->SetMaskColor(PanelColors().muted);
    speaker->layoutItem.SetFlexShrink(0.0f);
    view.card->AddAction(speaker);
    auto volume = CreateHorizontalSlider(id + ".Volume", 0, 0, 104, 28, 0.0f, 100.0f);
    volume->SetStep(1.0f);
    volume->SetValueDisplay(SliderValueDisplay::NoDisplay);
    volume->SetValue(std::round(widget.volume * 100));
    volume->SetTooltip(Tr("How loud the radio is"));
    volume->SetAccessibleName(Tr("How loud the radio is"));
    volume->onValueChanging = [this, widgetId](float value) { SetRadioVolume(widgetId, value / 100, false); };
    volume->onValueChanged = [this, widgetId](float value) { SetRadioVolume(widgetId, value / 100, true); };
    view.card->AddAction(volume);
    auto between = CreateContainer(id + ".ActionsGap", 0, 0, 0, 1);
    view.card->AddAction(between);
    between->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    AddIconButton(*view.card, id + ".Find", "chatcube/search.svg", Tr("Look for a station by its name"),
                  [this, widgetId]() { Later([this, widgetId]() { ToggleEdit(widgetId); }); });
    view.change = AddIconButton(*view.card, id + ".Change", "menu/globe.svg",
                                Tr("Choose the country or the language of the stations"), [this, widgetId]() {
        Later([this, widgetId]() { ShowStationMenu(widgetId); });
    });
}

// The stations a card lists; nullptr until they are there. Asked for once, and again later when that failed.
const RadioStations* UltraDesktopWidgetBoard::StationsFor(const RadioQuery& query) {
    const auto known = std::find_if(stationLists_.begin(), stationLists_.end(),
                                    [&](const StationList& list) { return list.query == query; });
    if (known != stationLists_.end()) {
        if (!known->here) return nullptr;
        if (known->stations.ok || std::chrono::steady_clock::now() - known->when < kStationsAgain) return &known->stations;
        stationLists_.erase(known);
    }
    if (!WidgetNetworkAvailable()) return nullptr;
    stationLists_.push_back({query, false, {}, {}});
    work_.Run<RadioStations>([query]() { return FetchRadioStations(query); }, [this, query](RadioStations stations) {
        for (StationList& list : stationLists_) {
            if (list.query == query) list = {query, true, std::chrono::steady_clock::now(), std::move(stations)};
        }
        Sync();
    });
    return nullptr;
}

void UltraDesktopWidgetBoard::FillRadio(const DesktopWidget& widget, CardView& view) {
    const std::string id = view.data->GetIdentifier();
    std::string from = !widget.search.empty()     ? "“" + widget.search + "”"
                       : !widget.country.empty()  ? CountryName(widget.country)
                                                  : Tr("The most popular stations");
    if (const NewsLanguage* language = widget.language.empty() ? nullptr : FindNewsLanguage(widget.language)) {
        from = widget.country.empty() ? language->name : CountryName(widget.country) + " · " + language->name;
    }
    view.card->SetSubtitle(from);
    if (!WidgetNetworkAvailable()) {
        view.data->AddChild(Note(id + ".Offline", Tr("This build has no network support"), view.inner));
        return;
    }
    const RadioStations* list = StationsFor({widget.country, widget.language, widget.search});
    if (!list) {
        view.data->AddChild(Note(id + ".Loading", Tr("Loading..."), view.inner));
        return;
    }
    if (!list->ok) {
        view.data->AddChild(Note(id + ".Error", list->error, view.inner, true));
        return;
    }
    if (list->stations.empty()) {
        view.data->AddChild(Note(id + ".None", Tr("No station was found."), view.inner));
        return;
    }
    const PanelPalette& colors = PanelColors();
    auto rows = CreateContainer(id + ".Stations", 0, 0, 0, 0);
    rows->layout.SetFlexColumn().SetFlexGap(2).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    rows->layoutItem.SetFlexShrink(0.0f);
    const std::string widgetId = widget.id;
    const size_t shown = widget.height > 0 ? list->stations.size() : std::min(kStations, list->stations.size());
    for (size_t i = 0; i < shown; ++i) {
        const RadioStation& station = list->stations[i];
        std::string about = station.tags;
        if (widget.country.empty() && !station.country.empty()) {
            about += (about.empty() ? "" : " · ") + CountryName(station.country);
        }
        if (station.bitrate > 0) about += (about.empty() ? "" : " · ") + std::to_string(station.bitrate) + " kbit/s";
        auto row = Headline(id + ".Station" + std::to_string(i), station.name, station.address,
                            station.name + (about.empty() ? "" : "\n" + about), view.inner);
        row->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(kStationRow));
        ButtonStyle style = row->GetStyle();
        style.wrap = TextWrap::WrapNone;
        style.normalTextColor = style.hoverTextColor = style.pressedTextColor = colors.text;   // plays, links nowhere
        if (station.address == widget.station) {
            style.normalColor = colors.rowHighlighted;
            style.fontWeight = FontWeight::Bold;
        }
        row->SetStyle(style);
        row->onClick = [this, widgetId, station]() {
            Later([this, widgetId, station]() { PlayStation(widgetId, station); });
        };
        rows->AddChild(row);
    }
    view.data->AddChild(rows);
    view.data->AddChild(Note(id + ".Source", Tr("Stations: Radio Browser, a free directory kept by its users"), view.inner));
}

// What the player is doing, on the card it plays for; the others are silent.
void UltraDesktopWidgetBoard::ShowRadioState(const DesktopWidget& widget, CardView& view) {
    const RadioStatus status = radio_ && radioCard_ == widget.id ? radio_->GetStatus() : RadioStatus();
    const bool on = status.state == RadioState::Connecting || status.state == RadioState::Playing;
    const std::string station = !widget.stationName.empty() ? widget.stationName
                                : !widget.station.empty()   ? widget.station
                                                            : Tr("No station yet");
    const std::string onAir = status.state == RadioState::Failed       ? status.error
                              : status.state == RadioState::Connecting ? Tr("Connecting...")
                              : status.state == RadioState::Playing    ? (status.title.empty() ? Tr("On air") : status.title)
                              : widget.station.empty()            ? Tr("Choose one from the list")
                                                                  : Tr("Off");
    if (view.station->GetText() != station) view.station->SetText(station);
    view.station->SetTooltip(station);
    if (view.onAir->GetText() != onAir) view.onAir->SetText(onAir);
    view.onAir->SetTooltip(onAir);
    view.onAir->SetTextColor(status.state == RadioState::Failed ? PanelColors().error : PanelColors().muted);
    if (view.playShowsStop != on || view.play->GetTooltip().empty()) {
        view.playShowsStop = on;
        ShowIcon(*view.play, on ? "dbadmin/stop.svg" : "smarthome/play.svg", on ? 26 : 24, on ? Tr("Stop") : Tr("Play"));
    }
}

void UltraDesktopWidgetBoard::PlayStation(const std::string& id, const RadioStation& station) {
    DesktopWidget* widget = settings_.widgets.FindWidget(id);
    if (!widget) return;
    widget->station = station.address;
    widget->stationName = station.name;
    widget->stationId = station.id;
    if (!radio_) {
        radio_ = std::make_unique<RadioPlayer>([this, alive = radioAlive_]() {
            auto* app = UltraCanvasApplicationBase::GetCurrent();
            if (app) app->PostToUIThread([this, alive]() { if (*alive) Sync(); });
        });
    }
    radioCard_ = id;
    radio_->SetVolume(widget->volume);
    radio_->Play(station.address);
    // The directory's "most listened to" is made of these.
    work_.Run<bool>([station]() { CountRadioPlay(station.id); return true; }, nullptr);
    if (hooks_.save) hooks_.save();
    Sync();
}

void UltraDesktopWidgetBoard::StopRadio() {
    if (radio_) radio_->Stop();
    radioCard_.clear();
}

void UltraDesktopWidgetBoard::PlayOrStop(const std::string& id) {
    const DesktopWidget* widget = settings_.widgets.FindWidget(id);
    if (!widget) return;
    const auto state = radio_ && radioCard_ == id ? radio_->GetStatus().state : RadioState::Stopped;
    if (state == RadioState::Connecting || state == RadioState::Playing) {
        StopRadio();
        Sync();
        return;
    }
    RadioStation station;
    station.id = widget->stationId;
    station.name = widget->stationName;
    station.address = widget->station;
    if (station.address.empty()) {   // none yet: the first of the list
        const RadioStations* list = StationsFor({widget->country, widget->language, widget->search});
        if (!list || list->stations.empty()) return;
        station = list->stations.front();
    }
    PlayStation(id, station);
}

void UltraDesktopWidgetBoard::SetRadioVolume(const std::string& id, float volume, bool save) {
    DesktopWidget* widget = settings_.widgets.FindWidget(id);
    if (!widget) return;
    widget->volume = std::clamp(volume, 0.0f, 1.0f);
    if (radio_ && radioCard_ == id) radio_->SetVolume(widget->volume);
    if (save && hooks_.save) hooks_.save();
}

// A part of a station's name lists the ones that have it, a web address is played.
void UltraDesktopWidgetBoard::FindStations(const std::string& id, const std::string& typed) {
    const auto found = views_.find(id);
    DesktopWidget* widget = settings_.widgets.FindWidget(id);
    if (found == views_.end() || !widget) return;
    const size_t from = typed.find_first_not_of(" \t");
    const std::string text = from == std::string::npos ? std::string()
                                                       : typed.substr(from, typed.find_last_not_of(" \t") + 1 - from);
    found->second.edit->SetVisible(false);
    if (text.find("://") != std::string::npos) {
        RadioStation station;
        station.address = text;
        station.name = text.substr(text.find("://") + 3);
        PlayStation(id, station);
        return;
    }
    ShowStations(id, "", "", text);
}

void UltraDesktopWidgetBoard::ShowStations(const std::string& id, const std::string& country,
                                           const std::string& language, const std::string& search) {
    DesktopWidget* widget = settings_.widgets.FindWidget(id);
    if (!widget) return;
    widget->country = country;
    widget->language = language;
    widget->search = search;
    if (hooks_.save) hooks_.save();
    Sync();
}

void UltraDesktopWidgetBoard::ShowStationMenu(const std::string& id) {
    auto* window = GetWindow();
    auto found = views_.find(id);
    const DesktopWidget* widget = settings_.widgets.FindWidget(id);
    if (!window || !widget || found == views_.end() || !found->second.change) return;
    menu_ = std::make_shared<UltraCanvasMenu>("WidgetBoard.StationMenu", 0, 0, 240, 0);
    menu_->SetMenuType(MenuType::PopupMenu);
    menu_->AddItem(MenuItemData::Header(Tr("Stations")));
    const RadioQuery now{widget->country, widget->language, widget->search};
    const auto choice = [this, id](const std::string& name, const RadioQuery& query, int group, bool current) {
        MenuItemData item = MenuItemData::Radio(name, group, current, [this, id, query]() {
            Later([this, id, query]() { ShowStations(id, query.country, query.language, query.name); });
        });
        item.closesMenu = true;
        return item;
    };
    // A country stays marked with one of its languages chosen.
    const auto entry = [choice, now](const std::string& name, const RadioQuery& query) {
        return choice(name, query, 1, query.country.empty() ? query == now : query.country == now.country);
    };
    const std::string home = RegionOfLocale(UltraLocalisation::CurrentFormats().tag);
    if (!home.empty()) menu_->AddItem(entry(CountryName(home), {home, "", ""}));
    const std::string own = RadioLanguageOf(UltraLocalisation::CurrentLanguage());
    if (!own.empty()) menu_->AddItem(entry(FindNewsLanguage(own)->name, {"", own, ""}));
    menu_->AddItem(entry(Tr("The most popular stations"), {}));
    if (!now.country.empty()) {
        // The country's stations in one language: those its most popular ones send in, then every other.
        const auto in = [choice, now](const std::string& name, const std::string& language) {
            return choice(name, {now.country, language, ""}, 2, now.language == language);
        };
        menu_->AddItem(MenuItemData::Header(CountryName(now.country) + " · " + Tr("Language")));
        menu_->AddItem(in(Tr("All languages"), ""));
        const RadioStations* stations = StationsFor({now.country, "", ""});
        if (!stations) stations = StationsFor(now);   // not asked for yet: those on the card
        std::vector<std::string> there = stations ? LanguagesOf(*stations) : std::vector<std::string>();
        if (there.size() > kLanguagesOfCountry) there.resize(kLanguagesOfCountry);
        if (!now.language.empty() && std::find(there.begin(), there.end(), now.language) == there.end()) {
            there.push_back(now.language);
        }
        for (const std::string& tag : there) {
            if (const NewsLanguage* language = FindNewsLanguage(tag)) menu_->AddItem(in(language->name, tag));
        }
        menu_->AddItem(MenuItemData::Submenu(Tr("Other languages"), [in, there]() {
            std::vector<MenuItemData> others;
            for (const NewsLanguage& language : NewsLanguages()) {
                if (IsRadioLanguage(language.tag) && std::find(there.begin(), there.end(), language.tag) == there.end()) {
                    others.push_back(in(language.name, language.tag));
                }
            }
            return others;
        }));
    }
    menu_->AddItem(MenuItemData::Header(Tr("By country or region")));
    for (const MenuItemData& part : CountriesByPart([entry](const Country& country) {
             return entry(country.name, {country.code, "", ""});
         })) {
        menu_->AddItem(part);
    }
    menu_->AddItem(MenuItemData::Separator());
    menu_->AddItem(MenuItemData::Submenu(Tr("By language"), [entry]() {
        std::vector<MenuItemData> in;
        for (const NewsLanguage& language : NewsLanguages()) {
            if (IsRadioLanguage(language.tag)) in.push_back(entry(language.name, {"", language.tag, ""}));
        }
        return in;
    }));
    const Rect2Df at = found->second.change->GetBoundsInWindow();
    PopupElementSettings popup;
    menu_->OpenMenu(Point2Di(static_cast<int>(at.x), static_cast<int>(at.y + at.height)), *window, popup);
}

} // namespace UltraDesktop
