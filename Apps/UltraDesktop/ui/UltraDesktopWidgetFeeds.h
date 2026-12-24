// Apps/UltraDesktop/ui/UltraDesktopWidgetFeeds.h
// What the desktop's widgets show, with no UI: the weather, news headlines
// and share prices, as plain structures, the parsers that read them from the
// services' answers, and the blocking calls that fetch them - for a worker
// thread, never the UI thread.
//
// The sources need no account and no key:
// - the weather: Open-Meteo (open-meteo.com) - the forecast API for a place's
//   coordinates, its geocoding API to find a place by name;
// - air quality: Open-Meteo's air quality API (Copernicus CAMS data) - the
//   European and the US air quality index, fine dust, ozone, nitrogen
//   dioxide, the UV index, and pollen where it is forecast (Europe);
// - news: any RSS 2.0 or Atom feed, read through the HTMLReader module's
//   tolerant parser (CDATA, entities, the HTML inside a description);
// - ULTRA OS News: the project's own posts, as JSON from the store's server
//   (Server/UltraStorePortal, news/v1/posts) - with each post's category
//   and whether it is pinned;
// - share prices: Yahoo Finance's chart API - the last price, the day's
//   change against the previous close and a month of daily closes. It is
//   not an official API: Yahoo may change it or refuse a request, so a
//   person can add a free key for Finnhub's documented quote API
//   (finnhub.io), and each source is tried after the other fails
//   (FetchStockQuote with StockSourceOptions);
// - stock indexes: the same answers for the indexes' symbols ("^GSPC"), with
//   the day of each close. StockIndexes lists the ones the board offers by
//   name.
//
// Without UltraNet in the build (WebAssembly, an iOS build without the net
// feature) ULTRADESKTOP_HAVE_NET is not defined: the fetch calls answer at
// once with an error that says so, and the parsers still work.
// Version: 0.6.0 - stock indexes: StockIndexes, FindStockIndex; StockQuote::closeDays, MonthPercent;
//                  a day Yahoo lists twice (its close so far, then the live price) counts once
// Version: 0.5.0 - ULTRA OS News: a post's cover (NewsItem::image), fetched for the pinned ones
// Version: 0.4.0 - ULTRA OS News (kUltraNewsUrl, ParseUltraNews, FetchUltraNews);
//                  NewsItem::category, categoryName, pinned
// Version: 0.3.0 - air quality (AirQualityUrl, ParseAirQuality, FetchAirQuality) and its bands
// Version: 0.2.0 - share prices from Finnhub too (FinnhubQuoteUrl, ParseFinnhubQuote,
//                  StockSourceOptions), each source the other's fallback; StockQuote::source
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <string>
#include <vector>

namespace UltraDesktop {

// ===== THE WEATHER =====

struct WeatherPlace {
    std::string name;          // "Berlin"
    std::string region;        // "Land Berlin" (the first administrative area)
    std::string country;       // "Germany"
    double latitude = 0;
    double longitude = 0;
};

// "Berlin, Land Berlin, Germany", leaving out what is empty or repeated.
std::string DescribePlace(const WeatherPlace& place);

struct WeatherDay {
    std::string date;          // "2026-12-04", as the service gives it
    int code = -1;             // the WMO weather code
    double low = 0;
    double high = 0;
    int precipitationChance = -1;   // per cent; -1 when not given
};

struct WeatherReport {
    bool ok = false;
    std::string error;          // why not, when !ok
    std::string time;           // the reading's local time: "2026-12-04T14:00"
    double temperature = 0;
    double feelsLike = 0;
    double wind = 0;
    int humidity = -1;          // per cent; -1 when not given
    int code = -1;              // the WMO weather code
    bool day = true;            // the sun is up at the place
    std::string temperatureUnit;   // "°C", "°F"
    std::string windUnit;          // "km/h", "mp/h"
    std::vector<WeatherDay> days;  // today first
};

// "metric" (°C, km/h) or "imperial" (°F, mph); anything else is metric.
bool IsWeatherUnits(const std::string& units);

// The forecast for a place: the reading now and `days` days (1..16).
std::string WeatherForecastUrl(double latitude, double longitude, const std::string& units, int days = 7);
// Places called `name`, the answer's names in `language` ("en", "de").
std::string WeatherSearchUrl(const std::string& name, const std::string& language, int count = 8);

// Reads Open-Meteo's forecast answer (the `current` and `daily` blocks).
WeatherReport ParseWeatherReport(const std::string& json);
// Reads Open-Meteo's geocoding answer; none when nothing was found.
std::vector<WeatherPlace> ParseWeatherPlaces(const std::string& json);

// The picture for a WMO code, a name under media/icons/weather/ without the
// extension: "clear-day", "clear-night", "partly-cloudy-day",
// "partly-cloudy-night", "cloudy", "fog", "drizzle", "rain", "snow",
// "thunderstorm"; "unknown" for a code not in the table.
std::string WeatherIconName(int code, bool day);
// The words for a WMO code, translated: "Partly cloudy", "Light rain".
std::string WeatherWords(int code);
// A temperature as the bar shows it: rounded to a whole degree, "3°", "-2°".
std::string FormatTemperature(double value);

// ===== AIR QUALITY =====

struct PollenReading {
    std::string kind;          // "alder", "birch", "grass", "mugwort", "olive", "ragweed"
    double grains = 0;         // grains per cubic metre
};

struct AirQualityReport {
    bool ok = false;
    std::string error;
    std::string time;              // the reading's local time
    int europeanAqi = -1;          // the European index (0 best, 100 and more very bad); -1 when not given
    int usAqi = -1;                // the US EPA index (0 best, 301 and more hazardous); -1 when not given
    double pm25 = -1;              // fine dust under 2.5 µm, µg/m³; -1 when not given
    double pm10 = -1;              // dust under 10 µm, µg/m³
    double ozone = -1;             // µg/m³
    double nitrogenDioxide = -1;   // µg/m³
    double uvIndex = -1;           // the UV index now; -1 when not given
    std::vector<PollenReading> pollen;   // the kinds the service has a figure for (Europe, in season)
};

// The reading now at a place, with every figure above.
std::string AirQualityUrl(double latitude, double longitude);
// Reads Open-Meteo's air quality answer (its `current` block).
AirQualityReport ParseAirQuality(const std::string& json);

// The index a person reads: the US one for "imperial" units, the European
// one otherwise. "us" | "european".
std::string AirQualityScale(const std::string& units);
// An index's band, 0 (good) to 5 (the worst): European 20 / 40 / 60 / 80 /
// 100, US 50 / 100 / 150 / 200 / 300; -1 for no index.
int AirQualityBand(const std::string& scale, int index);
// The band's words, translated: "Good", "Fair", "Moderate", ... ("Good",
// "Moderate", "Unhealthy for sensitive groups", ... on the US scale).
std::string AirQualityWords(const std::string& scale, int band);
// The UV index's band, 0 (low) to 4 (extreme): 3 / 6 / 8 / 11; and its words.
int UvBand(double index);
std::string UvWords(int band);
// A pollen count's band, 0 (none) to 3 (high); trees (alder, birch, olive)
// count as high from 100 grains/m³, the rest from 50 - a rough guide, the
// services that warn use finer scales per plant.
int PollenBand(const std::string& kind, double grains);
std::string PollenWords(int band);
// A pollen kind's name, translated: "Birch".
std::string PollenName(const std::string& kind);

// ===== NEWS =====

struct NewsItem {
    std::string title;
    std::string link;
    std::string summary;       // plain text, at most a few hundred characters
    std::string published;     // as the feed writes it
    // ULTRA OS News only (empty / false for an RSS or Atom feed):
    std::string category;      // "announcement", "release", "update", "security", "event", "community"
    std::string categoryName;  // "Security", as the server names it
    bool pinned = false;       // the team keeps it at the top
    std::string image;         // the post's cover, its small file (144 px wide); "" none
    std::string imageBytes;    // that file, fetched for a pinned post (FetchUltraNews)
};

struct NewsFeed {
    bool ok = false;
    std::string error;
    std::string title;         // the channel's / feed's own title
    std::string link;          // its web site
    std::vector<NewsItem> items;
};

// Reads an RSS 2.0 (<rss><channel><item>), RSS 1.0 (<rdf:RDF><item>) or Atom
// (<feed><entry>) document; at most `maxItems` items, in the feed's order.
NewsFeed ParseNewsFeed(const std::string& xml, size_t maxItems = 20);

// ===== ULTRA OS NEWS =====

// Where the ULTRA OS News card reads the posts when its card names no
// address of its own: the store's server.
inline constexpr const char* kUltraNewsUrl = "https://store.ultraos.eu/news/v1/posts";

// Reads the server's answer: {"title", "link", "posts": [{"title",
// "summary", "category", "category_name", "pinned", "published", "link"}]};
// at most `maxItems` posts, in the server's order (pinned ones first).
NewsFeed ParseUltraNews(const std::string& json, size_t maxItems = 20);

// "2026-12-16T10:00:00Z" -> "2026-12-16": a post's day, as the card shows it.
std::string NewsDay(const std::string& published);

// ===== SHARE PRICES =====

struct StockQuote {
    bool ok = false;
    std::string error;
    std::string symbol;        // "AAPL", as asked for
    std::string name;          // "Apple Inc."
    std::string currency;      // "USD"
    double price = 0;
    double previousClose = 0;  // the last close before today's
    double change = 0;         // price - previousClose
    double changePercent = 0;  // change / previousClose * 100
    std::vector<double> closes;   // the daily closes, oldest first (Yahoo only)
    std::vector<std::string> closeDays;   // each close's day at the exchange, "2026-12-04"; empty: not given
    std::string source;        // where the price came from: "yahoo" | "finnhub"

    // The price against the first of the closes, in percent: the last month's
    // change. 0 without two closes.
    double MonthPercent() const;
};

// Which source to ask first, and the Finnhub key ("" : Finnhub is not asked).
struct StockSourceOptions {
    std::string preferred = "yahoo";   // "yahoo" | "finnhub"
    std::string finnhubKey;
};

// The chart for `symbol`: a month of daily closes.
std::string StockChartUrl(const std::string& symbol);
// Reads Yahoo Finance's chart answer.
StockQuote ParseStockChart(const std::string& json, const std::string& symbol);
// Finnhub's quote for `symbol`; the key goes in a header, not the address.
std::string FinnhubQuoteUrl(const std::string& symbol);
// Reads Finnhub's quote answer ({"c": price, "pc": previous close, ...}).
StockQuote ParseFinnhubQuote(const std::string& json, const std::string& symbol);
// The sources FetchStockQuote asks, in order: the preferred one, then the
// other - Finnhub only with a key.
std::vector<std::string> StockSourceOrder(const StockSourceOptions& options);
// "aapl, MSFT ,sap.de" -> {"AAPL", "MSFT", "SAP.DE"}; at most `max`, once each.
std::vector<std::string> ParseStockSymbols(const std::string& text, size_t max = 12);

// ===== STOCK INDEXES =====

// One of the indexes the board offers by name. The names are the indexes'
// own, the same in every language.
struct StockIndex {
    enum class Region { Americas, Europe, AsiaPacific };
    std::string symbol;        // "^GDAXI", as Yahoo Finance writes it
    std::string name;          // "DAX"
    Region region = Region::Americas;
};
// The best-known index or two of each large market, by region.
const std::vector<StockIndex>& StockIndexes();
// The one with this symbol; nullptr for any other symbol.
const StockIndex* FindStockIndex(const std::string& symbol);

// ===== FETCHING (blocking: on a worker thread) =====

// Whether this build can fetch at all (UltraNet is in it).
bool WidgetNetworkAvailable();
WeatherReport FetchWeather(double latitude, double longitude, const std::string& units);
// `error` says why when the search itself failed (an empty list with no
// error: nothing is called that).
std::vector<WeatherPlace> SearchWeatherPlaces(const std::string& name, const std::string& language,
                                              std::string* error = nullptr);
NewsFeed FetchNewsFeed(const std::string& url, size_t maxItems = 20);
// ULTRA OS News from `url` (kUltraNewsUrl when empty).
NewsFeed FetchUltraNews(const std::string& url, size_t maxItems = 20);
AirQualityReport FetchAirQuality(double latitude, double longitude);
// Asks the sources in StockSourceOrder until one answers; when none does,
// the first one's error (with the second's when there was one).
StockQuote FetchStockQuote(const std::string& symbol, const StockSourceOptions& options = {});

} // namespace UltraDesktop
