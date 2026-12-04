// Apps/UltraDesktop/ui/UltraDesktopWidgetFeeds.h
// What the desktop's widgets show, with no UI: the weather, news headlines
// and share prices, as plain structures, the parsers that read them from the
// services' answers, and the blocking calls that fetch them - for a worker
// thread, never the UI thread.
//
// The sources need no account and no key:
// - the weather: Open-Meteo (open-meteo.com) - the forecast API for a place's
//   coordinates, its geocoding API to find a place by name;
// - news: any RSS 2.0 or Atom feed, read through the HTMLReader module's
//   tolerant parser (CDATA, entities, the HTML inside a description);
// - share prices: Yahoo Finance's chart API - the last price, the day's
//   change against the previous close and a month of daily closes. It is
//   not an official API: Yahoo may change it or refuse a request, so a
//   person can add a free key for Finnhub's documented quote API
//   (finnhub.io), and each source is tried after the other fails
//   (FetchStockQuote with StockSourceOptions).
//
// Without UltraNet in the build (WebAssembly, an iOS build without the net
// feature) ULTRADESKTOP_HAVE_NET is not defined: the fetch calls answer at
// once with an error that says so, and the parsers still work.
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

// ===== NEWS =====

struct NewsItem {
    std::string title;
    std::string link;
    std::string summary;       // plain text, at most a few hundred characters
    std::string published;     // as the feed writes it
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
    std::string source;        // where the price came from: "yahoo" | "finnhub"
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

// ===== FETCHING (blocking: on a worker thread) =====

// Whether this build can fetch at all (UltraNet is in it).
bool WidgetNetworkAvailable();
WeatherReport FetchWeather(double latitude, double longitude, const std::string& units);
// `error` says why when the search itself failed (an empty list with no
// error: nothing is called that).
std::vector<WeatherPlace> SearchWeatherPlaces(const std::string& name, const std::string& language,
                                              std::string* error = nullptr);
NewsFeed FetchNewsFeed(const std::string& url, size_t maxItems = 20);
// Asks the sources in StockSourceOrder until one answers; when none does,
// the first one's error (with the second's when there was one).
StockQuote FetchStockQuote(const std::string& symbol, const StockSourceOptions& options = {});

} // namespace UltraDesktop
