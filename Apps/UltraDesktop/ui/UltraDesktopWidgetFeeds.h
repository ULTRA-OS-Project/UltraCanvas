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
//   name;
// - commodities: the same answers for the futures' symbols ("GC=F"), with the
//   unit each is quoted in. Commodities lists the ones the board offers;
// - the Earth: NASA's Global Imagery Browse Services (GIBS), open and without
//   a key - one picture of a layer over a map (WMS), of the newest moment the
//   layer has (its WMTS time domains); over Europe, Africa, India and the
//   Middle East EUMETSAT's EUMETView, a map service of the same kind; over
//   Asia and Australia the true colour pictures of the Japan Meteorological
//   Agency, a file for every ten minutes of the last day. Neither needs a key.
//   The desktop's background asks for the same pictures at its own size
//   (EarthFormat; UltraDesktopLiveWallpaper.h);
// - carbon dioxide: the daily worldwide average NOAA's Global Monitoring
//   Laboratory publishes as a text file;
// - the past days of exchange rates: the reference rates the European Central
//   Bank sets each working day, of the last three months in one file; for the
//   currencies it sets none for, what frankfurter.dev, an open project,
//   reckons from the rates more than a hundred central banks publish.
//
// Without UltraNet in the build (WebAssembly, an iOS build without the net
// feature) ULTRADESKTOP_HAVE_NET is not defined: the fetch calls answer at
// once with an error that says so, and the parsers still work.
// Version: 0.14.0 - EarthView::Service::JmaMap, a map that comes in tiles (EarthTileUrl)
// Version: 0.13.0 - the daily rates of the European Central Bank and of other central banks (OfficialRates,
//                  FetchEcbRates, FetchBankRates); StockQuote::day, closesDoubtful
// Version: 0.12.0 - Europe and Africa as a globe; a news feed's website and its logo (NewsSiteHost,
//                  FetchNewsLogo)
// Version: 0.11.0 - a round Earth in space (EarthView::globe) is a whole picture on any screen
//                   (EarthWallpaperFit)
// Version: 0.10.0 - the Earth over Europe alone and over India and the Middle East (EarthView::srs,
//                  landscape, product); a picture in another size (EarthFormat, WallpaperEarthFormat)
// Version: 0.9.0 - EarthView::Service: pictures from EUMETSAT and JMA too, and only by daylight where one
//                  is dark at night (EarthServiceName, EarthServiceCredit)
// Version: 0.8.0 - the CO2 level of every year since 1880 (Co2History, Co2Report::years)
// Version: 0.7.0 - commodities (Commodities, CommodityName, CommodityUnitWords), pictures of the Earth
//                  (EarthViews, FetchEarthPicture) and the CO2 level (ParseCo2, FetchCo2)
// Version: 0.6.1 - ParseStockChart: a day over whose close is not given yet counts with its price;
//                  a future's change is the one against its settlement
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

#include <map>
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

// The website a feed belongs to, whose logo stands on its card: the host of
// the feed's own link, else of the address it is read from; "" when neither
// is a web address. "www.bbc.co.uk".
std::string NewsSiteHost(const std::string& feedLink, const std::string& feedAddress);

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
    std::string day;           // the price's day at the exchange, "2026-12-04" (Yahoo only)
    double previousClose = 0;  // the last close before today's
    double change = 0;         // price - previousClose
    double changePercent = 0;  // change / previousClose * 100
    std::vector<double> closes;   // the daily closes, oldest first (Yahoo only)
    std::vector<std::string> closeDays;   // each close's day at the exchange, "2026-12-04"; empty: not given
    bool closesDoubtful = false;   // a currency's past days did not fit today's rate: none are given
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

// ===== COMMODITIES =====

// One of the commodities the board offers by name: the future traded most, as
// Yahoo Finance follows it from one contract to the next.
struct Commodity {
    enum class Group { Metals, Energy, Crops };
    // What a price is for; crops are quoted in cents by most exchanges.
    enum class Unit { TroyOunce, Pound, Tonne, Barrel, MillionBtu, CentsPerBushel, CentsPerPound };
    std::string symbol;        // "GC=F"
    Group group = Group::Metals;
    Unit unit = Unit::TroyOunce;
};
const std::vector<Commodity>& Commodities();
// The one with this symbol; nullptr for any other symbol.
const Commodity* FindCommodity(const std::string& symbol);
// Its name, translated: "Gold", "Crude oil (Brent)"; "" for any other symbol.
std::string CommodityName(const std::string& symbol);
// "US$ per troy ounce", "US cents per bushel", translated.
std::string CommodityUnitWords(Commodity::Unit unit);

// ===== THE EARTH =====

// One of the pictures the Earth card and the desktop's background can show: layers of a map service over
// an area of the Earth, or the whole disc a satellite sees.
struct EarthView {
    // Nasa: GIBS. Eumetsat: EUMETView, the pictures of the Meteosat
    // satellites. Jma: the Meteorological Satellite Center of the Japan
    // Meteorological Agency, the pictures of the Himawari satellites. JmaMap:
    // the same satellites on the agency's own web map, which comes in square
    // tiles that UltraDesktop puts together (UltraDesktopEarthTiles).
    enum class Service { Nasa, Eumetsat, Jma, JmaMap };
    // The edges of an area, in the units of `srs`.
    struct Area {
        double west = 0, south = 0, east = 0, north = 0;
        bool Empty() const { return east <= west || north <= south; }
    };
    // "sea" | "rain" | "earth" | "americas" | "europe" (with Africa) |
    // "europe-globe" (the same, as a globe) | "europe-closeup" |
    // "india" (with the Middle East) | "asia" (with Australia) |
    // "asia-globe" (the same, as a globe)
    std::string id;
    std::string layers;        // drawn in this order, comma-separated; Jma, JmaMap: the kind of picture
    std::string timeLayer;     // the one whose times count
    std::string tileSet;       // Nasa: its tile matrix set, which its times are asked by
    Area area{-180, -80, 180, 80};
    int width = 1440;          // the picture asked for, in pixels
    int height = 640;
    int everyMinutes = 0;      // a new one so often; 0: one a day
    // One a day, put together from the satellite's passes as they come in: the
    // newest day is only partly there, the day before it is whole.
    bool fillsDuringDay = false;
    Service service = Service::Nasa;
    // The minutes of the day, UTC, a picture is taken of: one that is dark at
    // night keeps the last one by daylight. 0 and 0: at any time.
    int daylightFrom = 0;
    int daylightUntil = 0;
    // The map projection: degrees, or metres of a map that keeps the shapes.
    std::string srs = "EPSG:4326";
    // The same region with more around it, 16 to 9: what fills a screen
    // without its top and bottom cut off. Empty: `area` does.
    Area landscape{};
    std::string product;       // Eumetsat: the picture's name, for the credit
    // The Earth as a ball with space around it, not a map.
    bool globe = false;
};
// The size and the part of a view's picture to ask for; none given: the
// view's own. Jma has one size, whatever is asked.
struct EarthFormat {
    bool landscape = false;    // EarthView::landscape in place of the whole picture
    int width = 0;             // pixels
    int height = 0;
    bool operator==(const EarthFormat& other) const {
        return landscape == other.landscape && width == other.width && height == other.height;
    }
    bool operator!=(const EarthFormat& other) const { return !(*this == other); }
};
const std::vector<EarthView>& EarthViews();
const EarthView* FindEarthView(const std::string& id);
// "Sea temperature against normal", "Rain and snow", ..., translated.
std::string EarthViewName(const std::string& id);
// Who a view's pictures come from, for the line under them ("NASA") and in the
// words its terms ask for, with the year of `time`.
std::string EarthServiceName(EarthView::Service service);
std::string EarthServiceCredit(const EarthView& view, const std::string& time);
// The times a view's layer has around `today` ("2026-12-24", UTC).
std::string EarthTimesUrl(const EarthView& view, const std::string& today);
// Reads the service's answer to it: the moments worth asking a picture of, newest
// first, at most `count` - "2026-12-23", or "2026-12-24T16:00:00Z" for a view
// with several a day.
std::vector<std::string> ParseEarthTimes(const std::string& xml, const EarthView& view, size_t count);
// The picture of a moment, `scale` times as large as the view's; Jma has one size.
std::string EarthPictureUrl(const EarthView& view, const std::string& time, int scale = 1);
std::string EarthPictureUrl(const EarthView& view, const std::string& time, const EarthFormat& format);
// JmaMap has no address of a whole picture: one of a tile of it. A column past
// 180 degrees east is the one that many round the Earth.
std::string EarthTileUrl(const EarthView& view, const std::string& time, int zoom, int column, int row);
// How a view meets the screen as its background: the way `fit` says
// (DesktopSettings::wallpaperFit), but a globe is always "whole" - neither cut
// off nor an egg - and black space fills the rest of the screen.
std::string EarthWallpaperFit(const EarthView& view, const std::string& fit);
// What to ask for as the background of a screen of so many pixels, shown the
// way EarthWallpaperFit says: as many pixels as the screen
// shows of it, at most kWallpaperEarthPixels; half as many each way when not
// in high resolution.
inline constexpr double kWallpaperEarthPixels = 3840.0 * 2160.0;
EarthFormat WallpaperEarthFormat(const EarthView& view, const std::string& fit, int screenWidth, int screenHeight,
                                 bool highResolution);

struct EarthPicture {
    bool ok = false;
    std::string error;
    std::string view;          // EarthView::id
    std::string time;          // the moment it shows, as ParseEarthTimes gives it
    std::string bytes;         // the JPEG file
    bool unchanged = false;    // FetchEarthPicture: `known` is the newest still; no bytes
};

// Seconds since 1970 of "2026-12-23" (its midnight) or "2026-12-24T16:00:00Z",
// UTC; -1 for any other text.
long long MomentSeconds(const std::string& iso);

// ===== CARBON DIOXIDE =====

// NOAA's daily estimate of the carbon dioxide in the air, averaged over four
// observatories from Alaska to the South Pole, since ten years ago.
inline constexpr const char* kCo2Url = "https://gml.noaa.gov/webdata/ccgg/trends/co2/co2_trend_gl.txt";
// The level before industry (about 1750), ppm.
inline constexpr double kCo2BeforeIndustry = 280.0;

// The level of each year from kCo2FirstYear to 2025, ppm. Up to 1958 from the
// air enclosed in ice cores (Meinshausen et al. 2017, the history the climate
// models are given); from kCo2FirstMeasured on measured in the air by NOAA: on
// Mauna Loa, and from 1979 averaged over the whole world.
inline constexpr int kCo2FirstYear = 1880;
inline constexpr int kCo2FirstMeasured = 1959;
const std::vector<double>& Co2History();

struct Co2Report {
    bool ok = false;
    std::string error;
    std::string day;           // the newest day, "2026-12-23"
    double level = 0;          // ppm (molecules of CO2 per million of dry air) on that day
    double yearBefore = 0;     // the level on the same day a year earlier; 0 when not given
    double decadeBefore = 0;   // ten years earlier; 0 when not given
    // A day a week, oldest first, ending with the newest: the level, which
    // rises and falls with the seasons, and the same with the seasons taken out.
    std::vector<std::string> days;
    std::vector<double> levels;
    std::vector<double> trend;
    // Every year since kCo2FirstYear: Co2History, then the file's years after
    // it; the last is the running year so far, without the seasons.
    std::vector<int> years;
    std::vector<double> yearLevels;
};
// Reads the file: "#" lines, then year, month, day, level, trend.
Co2Report ParseCo2(const std::string& text);

// ===== OFFICIAL EXCHANGE RATES =====

// The European Central Bank's reference rates: what a euro was in about thirty
// currencies, set at a quarter past two in the afternoon in Frankfurt on each
// day its banks work, out by four. The file holds the last 90 days.
inline constexpr const char* kEcbRatesUrl = "https://www.ecb.europa.eu/stats/eurofxref/eurofxref-hist-90d.xml";

// What a dollar was in one currency, by frankfurter.dev: one rate a day, put
// together from those of the central banks that publish one. No key. Asked for
// a currency at a time: a code it does not know fails the whole request.
std::string BankRatesUrl(const std::string& code, const std::string& today);

struct OfficialRates {
    bool ok = false;
    std::string error;
    std::string source;        // "ecb" | "frankfurter"
    // By day, "2026-12-24": how many of each currency, by its code, one of the
    // source's own was - the euro or the dollar, itself among them with 1.
    std::map<std::string, std::map<std::string, double>> days;

    // Whether the newest day has the currency: one no longer published (the
    // rouble since 2022) is none.
    bool Covers(const std::string& code) const;
};
OfficialRates ParseEcbRates(const std::string& xml);
// Weekends, for which it has a rate too, are left out: nothing is traded then.
OfficialRates ParseBankRates(const std::string& json);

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
// The logo of the website `host` (NewsSiteHost), found the way UltraMail finds
// a sender's (UltraNetSiteIcon.h), as a file in the cache folder; "" when it
// has none. It is read from the site again when the file is two weeks old.
std::string FetchNewsLogo(const std::string& host);
AirQualityReport FetchAirQuality(double latitude, double longitude);
// Asks the sources in StockSourceOrder until one answers; when none does,
// the first one's error (with the second's when there was one).
StockQuote FetchStockQuote(const std::string& symbol, const StockSourceOptions& options = {});
// The newest picture of a view. `known`: the time of the one at hand, which is
// not fetched again (EarthPicture::unchanged). A picture as large as a screen
// takes the service up to a minute.
EarthPicture FetchEarthPicture(const std::string& view, const std::string& known = {},
                               const EarthFormat& format = {});
// The picture of one moment twice as wide and as high as the card's, for
// looking at it whole.
EarthPicture FetchLargeEarthPicture(const std::string& view, const std::string& time);
Co2Report FetchCo2();
OfficialRates FetchEcbRates();
OfficialRates FetchBankRates(const std::string& code);

} // namespace UltraDesktop
