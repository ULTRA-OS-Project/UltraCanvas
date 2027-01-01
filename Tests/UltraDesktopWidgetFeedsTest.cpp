// Tests/UltraDesktopWidgetFeedsTest.cpp
// What UltraDesktop's widgets read from their services, with no network:
// Open-Meteo's forecast and place search answers, an RSS 2.0, an RSS 1.0 and
// an Atom feed (CDATA, entities, HTML in a description, RSS's <link> that the
// HTML parser takes for an empty element), Yahoo Finance's chart answer
// (the day's change against the close before the last), the symbols a person
// types, the request addresses (dot-decimal coordinates in any locale), the
// weather codes' pictures, and the widget settings across a save; Open-Meteo's
// air quality answer (both indexes, the pollutants, UV and pollen, a place
// with no pollen forecast) and the bands they fall in; the system monitor's
// readings from this machine and what the memory is used for (the memory
// widget's shares); ULTRA OS News as the store's server sends it; the stock
// indexes' closes with their days, and the list of indexes the board offers;
// the commodities, the times and addresses of the pictures of the Earth, one
// put together from a web map's tiles,
// and NOAA's CO2 file; exchange rates - the days Yahoo's rows are of, the rate
// between two currencies from both against the dollar, past days that do
// not fit, the past days of central banks, cryptocurrencies, an amount as it
// is typed; the news feeds the board offers, by country and language.
//
// `--check-sources [text]` does use the network: it reads every feed the board
// offers (or those of the country or language `text`, or with it in their address) the way a news
// card does and names the ones that do not answer with headlines. It fails when more than one in a hundred
// seems gone.
// Version: 1.18.0 - room for a new card among the others (FindPlace)
// Version: 1.17.0 - Asia and Australia as a map and as a globe: a picture out of a web map's tiles
//                  (EarthTilesOf, EarthPictureOfTiles); the kept globes move (MoveOldGlobes)
// Version: 1.16.0 - a picture of the Earth as a file for UltraViewer (EarthPictureToOpen)
// Version: 1.15.0 - the pictures of the Earth that are kept (EarthArchive) and the period an Earth card shows
// Version: 1.14.1 - --check-sources: a feed is gone only when something proves it (IsGone); whatever else a
//                  publisher answers the machine that asks is undecided
// Version: 1.14.0 - the news feeds by country (NewsCountries, NewsIn), the countries themselves
// Version: 1.13.0 - the first board laid out (LayOutFirstBoard, FirstNewsSource), a weather card's own
//                  place, the clock's designs
// Version: 1.12.0 - the news feeds offered (NewsLanguages, NewsLanguagesFor); --check-sources
// Version: 1.11.0 - exchange rates, the "currencies" card across a save
// Version: 1.10.0 - Europe and Africa as a globe; the site of a news feed, how a news card shows its headlines
// Version: 1.9.0 - a round Earth is shown whole as the background, with black space
// Version: 1.8.0 - the Earth over Europe alone and over India; the pictures and settings of the live background
// Version: 1.7.0 - the Earth's pictures of EUMETSAT and JMA
// Version: 1.6.0 - the CO2 level of every year since 1880
// Version: 1.5.0 - commodities, the Earth's pictures, the CO2 level; a day whose close is not
//                  given yet, a future's settlement
// Version: 1.4.0 - stock indexes: the closes' days, a day listed twice, the "indexes" card
// Version: 1.3.0 - the memory widget: SharesOfMemory, the "memory" card across a save
// Version: 1.2.1 - the system monitor's network rates (TrafficBetween)
// Version: 1.2.0 - ULTRA OS News (ParseUltraNews, NewsDay), the "ultranews" card on the first board
// Version: 1.1.0 - air quality, the system monitor
// Version: 1.0.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework

#include "UltraDesktopCountries.h"
#include "UltraDesktopCurrencies.h"
#include "UltraDesktopEarthArchive.h"
#include "UltraDesktopEarthTiles.h"
#include "UltraDesktopNewsSources.h"
#include "UltraDesktopSettings.h"
#include "UltraDesktopSystemReading.h"
#include "UltraDesktopTraffic.h"
#include "UltraDesktopWidgetFeeds.h"

#include "PixelFX/PixelFX.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasMapView.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraLocalisation/UltraLocalisation.h"
#ifdef ULTRADESKTOP_HAVE_NET
#include "UltraNet/UltraNetCore.h"
#include "UltraNet/UltraNetHttp.h"
#endif

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <clocale>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <optional>
#include <set>
#include <string>
#include <thread>
#include <tuple>
#include <vector>

using namespace UltraDesktop;

namespace {

int g_failures = 0;

void Check(bool condition, const std::string& what) {
    std::cout << (condition ? "  [ OK ] " : "  [FAIL] ") << what << "\n";
    if (!condition) ++g_failures;
}

bool Near(double a, double b) { return std::fabs(a - b) < 1e-6; }

void TestWeather() {
    std::cout << "Weather\n";
    const std::string answer = R"({"latitude":52.52,"longitude":13.419998,"timezone":"Europe/Berlin",
        "current_units":{"time":"iso8601","temperature_2m":"°C","wind_speed_10m":"km/h"},
        "current":{"time":"2026-12-04T14:00","interval":900,"temperature_2m":3.4,"apparent_temperature":-0.6,
                   "relative_humidity_2m":81,"weather_code":3,"wind_speed_10m":12.3,"is_day":1},
        "daily":{"time":["2026-12-04","2026-12-05","2026-12-06"],"weather_code":[3,61,null],
                 "temperature_2m_max":[4.1,6.0,null],"temperature_2m_min":[-1.2,2.5,null],
                 "precipitation_probability_max":[10,80,null]}})";
    const WeatherReport report = ParseWeatherReport(answer);
    Check(report.ok, "the forecast is read");
    Check(Near(report.temperature, 3.4) && Near(report.feelsLike, -0.6), "the temperature and the felt one");
    Check(report.humidity == 81 && report.code == 3 && report.day, "humidity, code and daylight");
    Check(report.temperatureUnit == "\xC2\xB0" "C" && report.windUnit == "km/h", "the units");
    Check(report.days.size() == 2, "a day with no figures is left out");
    Check(report.days.size() == 2 && report.days[1].code == 61 && report.days[1].precipitationChance == 80 &&
                  Near(report.days[1].high, 6.0) && Near(report.days[1].low, 2.5),
          "the second day");

    const WeatherReport refused = ParseWeatherReport(R"({"error":true,"reason":"Latitude must be in range"})");
    Check(!refused.ok && refused.error == "Latitude must be in range", "the service's refusal is the error");
    Check(!ParseWeatherReport("not json").ok, "an answer that is not JSON fails");

    const std::string places = R"({"results":[
        {"id":2950159,"name":"Berlin","latitude":52.52437,"longitude":13.41053,"country_code":"DE",
         "admin1":"Land Berlin","country":"Germany"},
        {"id":1,"name":"Berlin","latitude":44.4686,"longitude":-71.1851,"admin1":"New Hampshire",
         "country":"United States"},
        {"id":2,"name":"Nowhere"}]})";
    const std::vector<WeatherPlace> found = ParseWeatherPlaces(places);
    Check(found.size() == 2, "places without coordinates are left out");
    Check(!found.empty() && DescribePlace(found[0]) == "Berlin, Land Berlin, Germany", "a place described");
    Check(ParseWeatherPlaces(R"({"generationtime_ms":0.5})").empty(), "no results: no places");
    WeatherPlace city{"Singapore", "Singapore", "Singapore", 1.29, 103.85};
    Check(DescribePlace(city) == "Singapore", "a city state is named once");

    Check(WeatherIconName(0, true) == "clear-day" && WeatherIconName(0, false) == "clear-night",
          "clear by day and by night");
    Check(WeatherIconName(95, true) == "thunderstorm" && WeatherIconName(73, true) == "snow" &&
                  WeatherIconName(81, true) == "rain" && WeatherIconName(48, true) == "fog",
          "storm, snow, showers and fog");
    Check(WeatherIconName(12345, true) == "unknown", "an unknown code");
    Check(FormatTemperature(3.4) == "3\xC2\xB0" && FormatTemperature(-0.4) == "0\xC2\xB0" &&
                  FormatTemperature(-2.6) == "-3\xC2\xB0",
          "temperatures rounded, never -0");
}

void TestAddresses() {
    std::cout << "Request addresses\n";
    // A comma-decimal locale must not turn 52.52 into 52,52 in the query.
    std::setlocale(LC_ALL, "de_DE.UTF-8");
    const std::string forecast = WeatherForecastUrl(52.52, 13.405, "imperial");
    std::setlocale(LC_ALL, "C");
    Check(forecast.find("latitude=52.52&longitude=13.405&") != std::string::npos, "dot-decimal coordinates: " + forecast.substr(0, 80));
    Check(forecast.find("temperature_unit=fahrenheit") != std::string::npos, "imperial asks for Fahrenheit");
    Check(WeatherForecastUrl(1, 2, "metric").find("fahrenheit") == std::string::npos, "metric does not");
    const std::string search = WeatherSearchUrl(" São Paulo ", "pt");
    Check(search.find("name=S%C3%A3o%20Paulo&") != std::string::npos, "the name percent-encoded, trimmed");
    Check(StockChartUrl("^GSPC").find("/chart/%5EGSPC?") != std::string::npos, "an index symbol encoded");
}

void TestAirQuality() {
    std::cout << "Air quality\n";
    std::setlocale(LC_ALL, "de_DE.UTF-8");
    const std::string url = AirQualityUrl(52.52, 13.405);
    std::setlocale(LC_ALL, "C");
    Check(url.rfind("https://air-quality-api.open-meteo.com/v1/air-quality?latitude=52.52&longitude=13.405&", 0) == 0,
          "the address, dot-decimal: " + url.substr(0, 90));
    Check(url.find("european_aqi") != std::string::npos && url.find("us_aqi") != std::string::npos &&
                  url.find("birch_pollen") != std::string::npos && url.find("uv_index") != std::string::npos,
          "asks for both indexes, UV and pollen");

    const std::string berlin = R"({"latitude":52.5,"longitude":13.4,"current_units":{"pm2_5":"μg/m³"},
        "current":{"time":"2026-12-04T17:00","interval":3600,"european_aqi":34.4,"us_aqi":52,"pm2_5":11.3,
        "pm10":17.8,"ozone":41.0,"nitrogen_dioxide":22.6,"uv_index":0.35,"alder_pollen":12.0,
        "birch_pollen":0.0,"grass_pollen":3.1,"mugwort_pollen":0.0,"olive_pollen":0.0,"ragweed_pollen":0.0}})";
    const AirQualityReport report = ParseAirQuality(berlin);
    Check(report.ok && report.time == "2026-12-04T17:00", "a reading read");
    Check(report.europeanAqi == 34 && report.usAqi == 52, "both indexes, rounded");
    Check(Near(report.pm25, 11.3) && Near(report.pm10, 17.8) && Near(report.ozone, 41.0) &&
                  Near(report.nitrogenDioxide, 22.6) && Near(report.uvIndex, 0.35),
          "the pollutants and the UV index");
    Check(report.pollen.size() == 6 && report.pollen[0].kind == "alder" && Near(report.pollen[0].grains, 12.0),
          "every pollen kind given, in order");

    // Outside Europe the pollen figures are null, and so may an index be.
    const AirQualityReport tokyo = ParseAirQuality(R"({"current":{"time":"2026-12-05T01:00","european_aqi":null,
        "us_aqi":61,"pm2_5":18.0,"pm10":null,"ozone":30,"nitrogen_dioxide":12,"uv_index":null,
        "alder_pollen":null,"birch_pollen":null,"grass_pollen":null,"mugwort_pollen":null,"olive_pollen":null,
        "ragweed_pollen":null}})");
    Check(tokyo.ok && tokyo.europeanAqi == -1 && tokyo.usAqi == 61 && tokyo.pm10 < 0 && tokyo.uvIndex < 0,
          "a missing index or figure is -1");
    Check(tokyo.pollen.empty(), "no pollen kinds where none is forecast");

    Check(!ParseAirQuality(R"({"error":true,"reason":"Latitude must be in range of -90 to 90"})").ok,
          "a refusal is an error");
    Check(ParseAirQuality(R"({"error":true,"reason":"Latitude must be in range"})").error ==
                  "Latitude must be in range",
          "with the service's reason");
    Check(!ParseAirQuality(R"({"current":{"time":"x"}})").ok, "a reading with no figures is an error");
    Check(!ParseAirQuality("<html>").ok, "not JSON is an error");

    Check(AirQualityScale("imperial") == "us" && AirQualityScale("metric") == "european",
          "the US index with imperial units, the European one otherwise");
    Check(AirQualityBand("european", 0) == 0 && AirQualityBand("european", 20) == 0 &&
                  AirQualityBand("european", 21) == 1 && AirQualityBand("european", 100) == 4 &&
                  AirQualityBand("european", 101) == 5,
          "European bands: 20 / 40 / 60 / 80 / 100");
    Check(AirQualityBand("us", 50) == 0 && AirQualityBand("us", 51) == 1 && AirQualityBand("us", 151) == 3 &&
                  AirQualityBand("us", 301) == 5,
          "US bands: 50 / 100 / 150 / 200 / 300");
    Check(AirQualityBand("us", -1) == -1, "no index, no band");
    Check(UvBand(0.35) == 0 && UvBand(3) == 1 && UvBand(7.9) == 2 && UvBand(10) == 3 && UvBand(11) == 4 &&
                  UvBand(-1) == -1,
          "UV bands: 3 / 6 / 8 / 11");
    Check(PollenBand("birch", 0.4) == 0 && PollenBand("birch", 12) == 1 && PollenBand("birch", 60) == 2 &&
                  PollenBand("birch", 150) == 3,
          "tree pollen: 30 / 100");
    Check(PollenBand("grass", 12) == 2 && PollenBand("grass", 50) == 3, "grass pollen counts high sooner");
    Check(!AirQualityWords("european", 1).empty() && !UvWords(4).empty() && PollenName("birch") == "Birch",
          "every band has words");
}

void TestSystemReading() {
    std::cout << "System monitor\n";
    SystemReading none;
    Check(!MemoryPercent(none) && !DiskUsedPercent(none), "no shares without totals");
    SystemReading half;
    half.memoryTotal = 8000;
    half.memoryUsed = 2000;
    half.diskTotal = 1000;
    half.diskFree = 250;
    Check(Near(*MemoryPercent(half), 25.0) && Near(*DiskUsedPercent(half), 75.0), "the shares in use");

    Check(!SharesOfMemory(none) && !SharesOfMemory(half), "no memory shares where the platform does not divide it");
    half.memoryUsage = UltraCanvas::MemoryUsage{1600, 400, 4000, 2000};
    const auto shares = SharesOfMemory(half);
    Check(shares && Near(shares->applications, 20) && Near(shares->system, 5) && Near(shares->cache, 50) &&
                  Near(shares->unused, 25),
          "applications, system, cache and unused as shares of the memory");

    SystemSampler sampler;
    const SystemReading first = sampler.Read();
#if defined(__linux__) && !defined(__ANDROID__)
    Check(first.ok && first.memoryTotal > 0 && first.memoryUsed > 0 && first.memoryUsed <= first.memoryTotal,
          "this machine's memory is read");
    const auto live = SharesOfMemory(first);
    Check(live && std::fabs(live->applications + live->system + live->cache + live->unused - 100.0) < 0.01,
          "what it is used for adds up to all of it");
    Check(live && first.memoryUsed == first.memoryUsage->applicationBytes + first.memoryUsage->systemBytes,
          "the memory in use is the applications' and the system's");
    Check(first.diskTotal > 0 && first.diskFree <= first.diskTotal, "and the home folder's disk");
    Check(!first.cpuPercent, "the first reading has no processor figure");
    // Some work between two readings, so the counters move.
    volatile double sink = 0;
    for (int i = 0; i < 20000000; ++i) sink = sink + std::sqrt(static_cast<double>(i));
    const SystemReading second = sampler.Read();
    Check(second.cpuPercent.has_value() && *second.cpuPercent >= 0 && *second.cpuPercent <= 100,
          "the second one has: " + (second.cpuPercent ? std::to_string(*second.cpuPercent) : std::string("none")));
#else
    (void)first;
#endif
}

void TestTraffic() {
    std::cout << "Network rates\n";
    const TrafficSample steady = TrafficBetween(1000, 5000, 200, 1200, 2.0);
    Check(Near(steady.down, 2000) && Near(steady.up, 500), "what came and went in two seconds, a second");
    const TrafficSample slow = TrafficBetween(1000, 5000, 200, 1200, 2.5);
    Check(Near(slow.down, 1600) && Near(slow.up, 400), "over the time that passed, not the poll's two seconds");
    const TrafficSample unplugged = TrafficBetween(5000, 1000, 200, 1200, 2.0);
    Check(Near(unplugged.down, 0) && Near(unplugged.up, 500), "a total that went back is no traffic");
    const TrafficSample large = TrafficBetween(4294967000ull, 4294968000ull, 0, 0, 1.0);
    Check(Near(large.down, 1000), "past 4 GB as before it");
    const TrafficSample noTime = TrafficBetween(0, 1000, 0, 1000, 0.0);
    Check(Near(noTime.down, 0) && Near(noTime.up, 0), "no time between two readings is no rate");
}

void TestNews() {
    std::cout << "News feeds\n";
    const std::string rss = R"(<?xml version="1.0" encoding="UTF-8"?>
<rss version="2.0" xmlns:dc="http://purl.org/dc/elements/1.1/">
  <channel>
    <title>World &amp; Europe</title>
    <link>https://news.example.org/world</link>
    <item>
      <title><![CDATA[Storm <b>reaches</b> the coast]]></title>
      <link>https://news.example.org/world/1</link>
      <description>&lt;p&gt;Wind &amp;amp; rain &lt;b&gt;all day&lt;/b&gt;.&lt;/p&gt;</description>
      <pubDate>Fri, 04 Dec 2026 09:00:00 GMT</pubDate>
    </item>
    <item>
      <title>Second &#8211; story</title>
      <guid isPermaLink="true">https://news.example.org/world/2</guid>
      <dc:date>2026-12-04T08:00:00Z</dc:date>
    </item>
  </channel>
</rss>)";
    const NewsFeed feed = ParseNewsFeed(rss);
    Check(feed.ok, "RSS 2.0 is read");
    Check(feed.title == "World & Europe", "the channel's title, its entity decoded: " + feed.title);
    Check(feed.link == "https://news.example.org/world", "the channel's site: " + feed.link);
    Check(feed.items.size() == 2, "two items");
    if (feed.items.size() == 2) {
        Check(feed.items[0].title == "Storm reaches the coast", "a CDATA title as text: " + feed.items[0].title);
        Check(feed.items[0].link == "https://news.example.org/world/1", "RSS's <link> text: " + feed.items[0].link);
        Check(feed.items[0].summary == "Wind & rain all day.", "the description's HTML as text: " + feed.items[0].summary);
        Check(feed.items[0].published == "Fri, 04 Dec 2026 09:00:00 GMT", "pubDate");
        Check(feed.items[1].title == "Second \xE2\x80\x93 story", "a numeric entity: " + feed.items[1].title);
        Check(feed.items[1].link == "https://news.example.org/world/2", "a permalink guid: " + feed.items[1].link);
        Check(feed.items[1].published == "2026-12-04T08:00:00Z", "dc:date");
    }
    Check(ParseNewsFeed(rss, 1).items.size() == 1, "at most maxItems");

    const std::string atom = R"(<?xml version="1.0" encoding="utf-8"?>
<feed xmlns="http://www.w3.org/2005/Atom">
  <title type="text">Example Tech</title>
  <link href="https://tech.example.org/feed.atom" rel="self"/>
  <link href="https://tech.example.org/"/>
  <entry>
    <title>Kernel 9.1 released</title>
    <link rel="alternate" type="text/html" href="https://tech.example.org/kernel-9-1"/>
    <summary type="html">&lt;p&gt;What is new&lt;/p&gt;</summary>
    <updated>2026-12-03T12:00:00Z</updated>
  </entry>
</feed>)";
    const NewsFeed atomFeed = ParseNewsFeed(atom);
    Check(atomFeed.ok && atomFeed.title == "Example Tech", "Atom is read: " + atomFeed.title);
    Check(atomFeed.link == "https://tech.example.org/", "the feed's alternate link, not self: " + atomFeed.link);
    Check(atomFeed.items.size() == 1 && atomFeed.items[0].link == "https://tech.example.org/kernel-9-1" &&
                  atomFeed.items[0].summary == "What is new" && atomFeed.items[0].published == "2026-12-03T12:00:00Z",
          "an Atom entry");

    const std::string rdf = R"(<?xml version="1.0"?>
<rdf:RDF xmlns:rdf="http://www.w3.org/1999/02/22-rdf-syntax-ns#" xmlns="http://purl.org/rss/1.0/">
  <channel rdf:about="https://old.example.org/"><title>Old style</title><link>https://old.example.org/</link></channel>
  <item rdf:about="https://old.example.org/a"><title>An item</title><link>https://old.example.org/a</link></item>
</rdf:RDF>)";
    const NewsFeed rdfFeed = ParseNewsFeed(rdf);
    Check(rdfFeed.ok && rdfFeed.title == "Old style" && rdfFeed.items.size() == 1 &&
                  rdfFeed.items[0].link == "https://old.example.org/a",
          "RSS 1.0 is read");

    Check(!ParseNewsFeed("<html><body><p>Just a page</p></body></html>").ok, "a web page is not a feed");

    // The site whose logo stands on the card.
    const std::string address = "https://feeds.example.org/world/rss.xml";
    Check(NewsSiteHost("https://WWW.Example.org/news?from=rss", address) == "www.example.org",
          "the site the feed names, not the server it is read from");
    Check(NewsSiteHost("", address) == "feeds.example.org" && NewsSiteHost("/news", address) == "feeds.example.org",
          "a feed that names no site: the server");
    Check(NewsSiteHost("http://reader:secret@news.example.org:8080", "") == "news.example.org",
          "the host alone, with no name, password or port");
    Check(NewsSiteHost("", "").empty() && NewsSiteHost("", "https://localhost/rss").empty(), "no site");
}

// Whether a feed that gave no headlines is gone, by what was wrong and what stands at its address. A publisher may
// turn away the machine that asks - a data centre's, a country's - and still serve a reader's, and does it in many
// ways: a refusal, with a page or without, a riddle, a word on cookies, a cut connection, no answer. So it takes
// proof: the server says that it is gone, there is no such server, it is more than is read, it is a feed with
// nothing in it, or a website's own page is served in its place.
bool IsGone(const NewsFeed& feed, std::string page) {
    const auto wrong = [&feed](const char* words) { return !feed.ok && feed.error.find(words) != std::string::npos; };
    for (char& c : page) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    const auto has = [&page](const char* words) { return page.find(words) != std::string::npos; };
    if (wrong("answered 404") || wrong("answered 410")) return !has("your region") && !has("your country");
    if (wrong("resolve host") || wrong("maxReceiveSize")) return true;
    // Any other refusal or trouble on the way says nothing of the feed, whatever page comes with it.
    if (!feed.ok && !wrong("not a news feed")) return false;
    if (has("<rss") || has("<feed") || has("<rdf:rdf")) return feed.ok && !has("<item") && !has("<entry");
    // What a robot is sent is small, or names its riddle.
    return page.size() > 32768 && has("<html") && !has("captcha") && !has("challenge");
}

void TestNewsSources() {
    std::cout << "The news feeds on offer\n";
    std::set<std::string> tags, spoken, codes, addresses;
    bool whole = true;
    for (const NewsLanguage& language : NewsLanguages()) {
        whole = whole && tags.insert(language.tag).second && !language.name.empty() &&
                (language.home.empty() || CountryName(language.home) != language.home);
    }
    Check(whole, "each language has a name, and a home that is a country");

    whole = true;
    size_t feeds = 0;
    for (const NewsCountry& country : NewsCountries()) {
        whole = whole && codes.insert(country.code).second && !country.sources.empty() &&
                (country.code.empty() ? codes.size() == 1 : CountryName(country.code) != country.code);
        for (const NewsSource& source : country.sources) {
            ++feeds;
            spoken.insert(source.language);
            const bool good = !source.name.empty() && tags.count(source.language) &&
                              source.address.rfind("https://", 0) == 0 && !NewsSiteHost("", source.address).empty() &&
                              addresses.insert(source.address).second;
            if (!good) std::cout << "    " << country.code << ": " << source.name << "\n";
            whole = whole && good;
        }
    }
    Check(whole, "each has a name, a country, a language and an https address of its own (" + std::to_string(feeds) +
                         " feeds)");
    Check(spoken == tags, "each language on the list has a feed");

    size_t parts = 0;
    for (const Country& country : Countries()) {
        if (!codes.count(country.code)) Check(false, "a feed for " + country.name);
        parts += static_cast<size_t>(std::count(WorldParts().begin(), WorldParts().end(), country.part));
    }
    Check(Countries().size() == 202 && codes.size() == 203 && parts == 202,
          "every country has a feed, and is in one part of the world");
    Check(CountryName("AT") == "Austria" && CountryName("XX") == "XX", "a country's name");
    Check(RegionOfLocale("de_AT.UTF-8") == "AT" && RegionOfLocale("zh-Hant-HK") == "HK" &&
                  RegionOfLocale("en-US@currency=EUR") == "US" && RegionOfLocale("de").empty(),
          "the region a locale names");

    // Every language the desktop speaks; Brazil's Portuguese is under Portuguese.
    for (const char* tag : {"ar", "ca", "cs", "da", "de", "el", "en", "es", "fi", "fr", "he", "hi", "hu", "id", "it", "ja",
                            "ko", "nb", "nl", "pl", "pt", "ro", "ru", "sv", "th", "tr", "uk", "vi", "zh-Hans", "zh-Hant"}) {
        size_t own = 0;
        for (const NewsCountry& country : NewsIn(tag, "")) own += country.sources.size();
        if (own < 3) Check(false, std::string("three feeds or more in ") + tag);
    }

    const auto first = [](const std::string& language, const std::string& locale) {
        const std::vector<NewsCountry> countries = NewsIn(language, locale);
        return countries.empty() ? std::string("none") : countries.front().sources.front().language + " " + countries.front().code;
    };
    Check(first("de", "de-DE") == "de DE" && first("de", "de_AT.UTF-8") == "de AT" && first("de", "de-CH") == "de CH",
          "a language's feeds: the reader's country first");
    Check(first("pt-BR", "pt-BR") == "pt BR" && first("pt-BR", "") == "pt BR" && first("pt", "pt-PT") == "pt PT",
          "Portuguese of Brazil: Portuguese, Brazil first");
    Check(first("zh-Hant", "zh-Hant-HK") == "zh-Hant HK" && first("en", "en-US@currency=EUR") == "en US",
          "a region behind a script, and before a modifier");
    Check(first("de", "ja-JP") == "de DE" && first("en", "") == "en GB" && first("ar", "") == "ar ",
          "a country with no feeds in the language: the language's home, or no one country");
    Check(first("tlh", "") == "none", "a language with no feeds");
    bool same = true;
    for (const NewsCountry& country : NewsIn("fr", "fr-FR")) {
        for (const NewsSource& source : country.sources) same = same && source.language == "fr";
    }
    Check(same && NewsIn("fr", "fr-FR").back().code.empty(), "in one language alone, and no one country's at the end");

    const std::vector<NewsSource> swiss = NewsOf("CH", "fr-CH");
    Check(!swiss.empty() && swiss.front().language == "fr" && swiss.back().language != "fr" &&
                  swiss.size() == NewsOf("CH", "ja").size() && NewsOf("XX", "de").empty(),
          "a country's feeds: those in the reader's language first, and the others too");
    Check(FirstNewsSource("de", "de-DE").name == "tagesschau" && FirstNewsSource("tlh", "").name == "BBC News - World",
          "the feed a new desktop starts with");

    const NewsSource* bbc = FindNewsSource("https://feeds.bbci.co.uk/news/world/rss.xml");
    Check(bbc && bbc->name == "BBC News - World" && !FindNewsSource("https://feeds.example.org/rss") && !FindNewsSource(""),
          "a feed found by its address: the board's first one is on offer");

    const auto answer = [](const std::string& error) {
        NewsFeed none;
        none.ok = error.empty();
        none.error = error;
        return none;
    };
    const std::string noFeed = "This is not a news feed";
    const std::string website = "<!DOCTYPE html><html>" + std::string(40000, ' ') + "</html>";
    Check(IsGone(answer("The server answered 404"), "") && IsGone(answer("Could not resolve host: feeds.example.org"), "") &&
                  IsGone(answer("response exceeded maxReceiveSize"), "") && IsGone(answer(noFeed), website) &&
                  IsGone(answer(""), website) && IsGone(answer(""), "<?xml version=\"1.0\"?><rss><channel></channel></rss>"),
          "--check-sources: a feed that is gone, moved or empty is told");
    // As publishers answered GitHub's machines on 2026-12-26 that had answered others minutes before.
    bool open = true;
    for (const char* error : {"The server answered 403", "The server answered 500", "The server answered 503",
                              "Operation timed out after 15002 milliseconds with 0 bytes received",
                              "OpenSSL SSL_read: error:0A000126:SSL routines::unexpected eof while reading, errno 0",
                              "Recv failure: Connection reset by peer", "The server asks to wait: too many requests"}) {
        open = open && !IsGone(answer(error), "") && !IsGone(answer(error), website);
    }
    for (const char* page : {"<html><head><meta http-equiv=\"refresh\" content=\"0;/.well-known/sgcaptcha/?r=%2Ffeed%2F\"></meta></head></html>",
                             "Please enable cookies in your browser and reload the main page.\r\n", ""}) {
        open = open && !IsGone(answer(noFeed), page) && !IsGone(answer(""), page);
    }
    // The feed itself, once it is asked for again; a large page with a riddle.
    const std::string feed = "<?xml version=\"1.0\"?><rss><channel><item><title>One</title></item></channel></rss>";
    open = open && !IsGone(answer(noFeed), feed) && !IsGone(answer(""), feed) &&
           !IsGone(answer(noFeed), website + "<!-- hCaptcha -->");
    open = open && !IsGone(answer("The server answered 404"), "Page not available in your Region");
    Check(open, "--check-sources: a machine that is turned away proves nothing");
}

std::string PageAt(const std::string& address) {
#ifdef ULTRADESKTOP_HAVE_NET
    UltraNetHttpRequest request;
    request.url = address;
    request.options.timeoutMs = 15000;
    request.options.httpsOnlyRedirects = false;
    request.headers.Set("User-Agent", "UltraDesktop/1.0");   // as FetchNewsFeed
    UltraNetResponse response;
    UltraNet_HttpRequest(request, response);
    return response.IsComplete() ? response.GetBodyAsString() : std::string();
#else
    (void)address;
    return {};
#endif
}

// Reads the feeds on offer from their publishers, eight at a time, a failed
// one twice, and names those that seem gone. Even so one may be there still
// (see IsGone), so the exit code is 1 only when it is more than one in a
// hundred: that is the list's or the reader's fault, not a publisher's.
int CheckSources(const std::string& only) {
    struct Asked {
        std::string country;
        const NewsSource* source = nullptr;
        NewsFeed feed;
        bool gone = false;
    };
    std::vector<Asked> asked;
    for (const NewsCountry& country : NewsCountries()) {
        for (const NewsSource& source : country.sources) {
            if (only.empty() || country.code == only || source.language == only ||
                source.address.find(only) != std::string::npos) {
                asked.push_back({country.code, &source, {}, false});
            }
        }
    }
    if (!WidgetNetworkAvailable() || asked.empty()) {
        std::cout << (asked.empty() ? "No feed on offer matches\n" : "This build has no network\n");
        return 2;
    }
    const auto read = [](Asked& one) {
        for (int attempt = 0; attempt < 2 && (!one.feed.ok || one.feed.items.empty()); ++attempt) {
            one.feed = FetchNewsFeed(one.source->address, 5);
        }
        if (one.feed.items.empty()) one.gone = IsGone(one.feed, PageAt(one.source->address));
    };
    read(asked[0]);   // alone: it starts UltraNet for the others
    std::atomic<size_t> next{1};
    std::vector<std::thread> workers;
    for (int i = 0; i < 8; ++i) {
        workers.emplace_back([&]() {
            for (size_t at = next++; at < asked.size(); at = next++) read(asked[at]);
        });
    }
    for (std::thread& worker : workers) worker.join();
    // A publisher has a bad minute now and then - a 404, a feed with nothing in it - and the news again soon after:
    // a feed that seems gone is asked for twice more, two minutes apart each time.
    for (int again = 0; again < 2; ++again) {
        std::vector<Asked*> missing;
        for (Asked& one : asked) {
            if (one.gone) missing.push_back(&one);
        }
        if (missing.empty() || missing.size() > 50) break;   // so many are no publisher's bad minute
        std::this_thread::sleep_for(std::chrono::minutes(2));
        for (Asked* one : missing) {
            std::cout << "  asked again: " << one->source->name << " ("
                      << (one->feed.ok ? std::string("no headlines") : one->feed.error) << ")\n";
            one->feed = {};
            one->gone = false;
            read(*one);
        }
    }
    size_t gone = 0;
    size_t open = 0;
    for (const Asked& one : asked) {
        const bool good = one.feed.ok && !one.feed.items.empty();
        const bool unknown = !good && !one.gone;   // see IsGone
        if (unknown) ++open;
        else if (!good) ++gone;
        std::cout << (good ? "  [ OK ] " : unknown ? "  [ ?? ] " : "  [GONE] ") << (one.country.empty() ? "--" : one.country) << " | "
                  << one.source->language << " | " << one.source->name << " | "
                  << one.source->address << " | "
                  << (good ? one.feed.title + " | " + one.feed.items[0].published
                           : one.feed.ok ? std::string("no headlines") : one.feed.error)
                  << "\n";
    }
    std::cout << asked.size() - gone - open << " of " << asked.size() << " feeds answer with headlines, " << open
              << " refuse this machine or do not answer it, " << gone << " seem gone\n";
    return gone * 100 > asked.size() ? 1 : 0;
}

void TestUltraNews() {
    std::cout << "ULTRA OS News\n";
    // What Server/UltraStorePortal answers at news/v1/posts.
    const std::string json = R"({"title": "ULTRA OS News", "link": "https://store.ultraos.eu/news/",
        "updated": "2026-12-16T10:00:00Z", "posts": [
        {"id": 3, "slug": "security-notice", "title": "Security notice", "summary": "Update now.",
         "category": "security", "category_name": "Security", "pinned": true,
         "published": "2026-12-06T08:00:00Z", "url": "https://store.ultraos.eu/news/security-notice/",
         "link": "https://store.ultraos.eu/news/security-notice/",
         "image": {"id": 9, "url": "https://store.ultraos.eu/media/news/a.webp", "thumb": "https://store.ultraos.eu/media/news/a-320.webp",
                   "small": "https://store.ultraos.eu/media/news/a-144.webp"}},
        {"id": 5, "title": "ULTRA OS 1.2 \u00e8 uscito", "summary": "", "category": "release",
         "category_name": "Release", "pinned": false, "published": "2026-12-16T09:00:00Z",
         "url": "https://store.ultraos.eu/news/1-2/", "link": "https://ultraos.eu/releases/1.2"},
        {"id": 6, "title": "", "summary": "no title: left out"},
        {"id": 7, "title": "Only an address", "url": "https://store.ultraos.eu/news/only/"}]})";
    const NewsFeed feed = ParseUltraNews(json);
    Check(feed.ok && feed.title == "ULTRA OS News" && feed.link == "https://store.ultraos.eu/news/", "the feed is read");
    Check(feed.items.size() == 3, "a post without a title is left out");
    Check(feed.items.size() == 3 && feed.items[0].pinned && feed.items[0].category == "security" &&
                  feed.items[0].categoryName == "Security" && feed.items[0].summary == "Update now.",
          "a pinned security notice");
    Check(feed.items.size() == 3 && feed.items[1].link == "https://ultraos.eu/releases/1.2" && !feed.items[1].pinned &&
                  feed.items[1].title == "ULTRA OS 1.2 \xC3\xA8 uscito",
          "the read-more link, a title in UTF-8");
    Check(feed.items.size() == 3 && feed.items[2].link == "https://store.ultraos.eu/news/only/",
          "no link: the post's own page");
    Check(feed.items.size() == 3 && feed.items[0].image == "https://store.ultraos.eu/media/news/a-144.webp" &&
                  feed.items[1].image.empty() && feed.items[0].imageBytes.empty(),
          "a cover's small file; none fetched by the parse");
    Check(ParseUltraNews(json, 1).items.size() == 1, "at most maxItems");
    Check(ParseUltraNews(R"({"title": "ULTRA OS News", "posts": []})").ok, "no posts yet is no error");
    const NewsFeed refused = ParseUltraNews(R"({"error": "no_such_category", "error_description": "The categories are ..."})");
    Check(!refused.ok && refused.error == "The categories are ...", "the server's refusal");
    Check(!ParseUltraNews("<html>Bad gateway</html>").ok, "a web page is no answer");
    Check(NewsDay("2026-12-16T09:00:00Z") == "2026-12-16" && NewsDay("yesterday") == "yesterday", "a post's day");
    Check(std::string(kUltraNewsUrl) == "https://store.ultraos.eu/news/v1/posts", "the server's address");
}

void TestStocks() {
    std::cout << "Share prices\n";
    const std::string chart = R"({"chart":{"result":[{"meta":{"currency":"USD","symbol":"AAPL",
        "regularMarketPrice":190.0,"chartPreviousClose":180.0,"longName":"Apple Inc.","shortName":"Apple"},
        "timestamp":[1764599400,1764685800,1764772200,1764858600],
        "indicators":{"quote":[{"close":[181.0,null,188.0,190.0]}]}}],"error":null}})";
    const StockQuote quote = ParseStockChart(chart, "AAPL");
    Check(quote.ok && quote.name == "Apple Inc." && quote.currency == "USD", "the quote is read");
    Check(quote.closes.size() == 3, "a day without a close is left out");
    Check(Near(quote.price, 190.0) && Near(quote.previousClose, 188.0), "the previous close is the one before the last");
    Check(Near(quote.change, 2.0) && Near(quote.changePercent, 2.0 / 188.0 * 100.0), "the day's change");

    const StockQuote missing = ParseStockChart(
            R"({"chart":{"result":null,"error":{"code":"Not Found","description":"No data found, symbol may be delisted"}}})",
            "NOPE");
    Check(!missing.ok && missing.error == "No data found, symbol may be delisted" && missing.symbol == "NOPE",
          "an unknown symbol says why");

    const std::vector<std::string> symbols = ParseStockSymbols(" aapl, MSFT ;sap.de  aapl,,^gspc");
    Check(symbols == std::vector<std::string>({"AAPL", "MSFT", "SAP.DE", "^GSPC"}), "symbols: upper case, once each");
    Check(ParseStockSymbols("a b c d", 2).size() == 2, "at most max symbols");

    // Finnhub: the documented quote API, with a key.
    const StockQuote finnhub = ParseFinnhubQuote(
            R"({"c":191.5,"d":1.5,"dp":0.789,"h":192,"l":189,"o":190,"pc":190,"t":1764835200})", "AAPL");
    Check(finnhub.ok && finnhub.source == "finnhub" && finnhub.name == "AAPL", "Finnhub's quote is read");
    Check(Near(finnhub.price, 191.5) && Near(finnhub.previousClose, 190.0) && Near(finnhub.change, 1.5) &&
                  Near(finnhub.changePercent, 1.5 / 190.0 * 100.0),
          "Finnhub's price and change");
    Check(!ParseFinnhubQuote(R"({"c":0,"d":null,"dp":null,"h":0,"l":0,"o":0,"pc":0,"t":0})", "NOPE").ok,
          "Finnhub's zeros: no price");
    const StockQuote refused = ParseFinnhubQuote(R"({"error":"Invalid API key."})", "AAPL");
    Check(!refused.ok && refused.error == "Invalid API key.", "Finnhub's refusal is the error");
    Check(quote.source == "yahoo", "Yahoo's quote says so");
    Check(FinnhubQuoteUrl("SAP.DE") == "https://finnhub.io/api/v1/quote?symbol=SAP.DE", "Finnhub's address");
    Check(FinnhubQuoteUrl("AAPL").find("token") == std::string::npos, "the key is not in the address");

    // Which source is asked, in which order.
    StockSourceOptions options;
    Check(StockSourceOrder(options) == std::vector<std::string>({"yahoo"}), "no key: Yahoo alone");
    options.preferred = "finnhub";
    Check(StockSourceOrder(options) == std::vector<std::string>({"yahoo"}), "Finnhub chosen without a key: Yahoo");
    options.finnhubKey = "k";
    Check(StockSourceOrder(options) == std::vector<std::string>({"finnhub", "yahoo"}), "Finnhub first, Yahoo after");
    options.preferred = "yahoo";
    Check(StockSourceOrder(options) == std::vector<std::string>({"yahoo", "finnhub"}), "Yahoo first, Finnhub after");
}

void TestIndexes() {
    std::cout << "Stock indexes\n";
    // Tokyo opens at 9:00, which is midnight UTC: the day is the exchange's.
    // The last day comes twice, as its row and as the live price.
    const StockQuote nikkei = ParseStockChart(R"({"chart":{"result":[{"meta":{"currency":"JPY","symbol":"^N225",
        "gmtoffset":32400,"regularMarketPrice":50500.25,"shortName":"Nikkei 225"},
        "timestamp":[1764547200,1764633600,1764720000,1764806400,1764823500],
        "indicators":{"quote":[{"close":[49000.0,null,50000.0,50400.0,50500.25]}]}}],"error":null}})", "^N225");
    Check(nikkei.ok && nikkei.closeDays == std::vector<std::string>({"2025-12-01", "2025-12-03", "2025-12-04"}),
          "each close's day, in the exchange's time; none for a day without trading");
    Check(nikkei.closes == std::vector<double>({49000.0, 50000.0, 50500.25}), "a day listed twice counts once, with its last price");
    Check(Near(nikkei.previousClose, 50000.0) && Near(nikkei.change, 500.25),
          "the day's change is against the day before, not against the same day");
    Check(Near(nikkei.MonthPercent(), 1500.25 / 49000.0 * 100.0), "the month's change");

    // New York: 14:30 UTC, five hours behind.
    const StockQuote spx = ParseStockChart(R"({"chart":{"result":[{"meta":{"symbol":"^GSPC","gmtoffset":-18000,
        "regularMarketPrice":6900.0},"timestamp":[1764599400,1764685800],
        "indicators":{"quote":[{"close":[6800.0,6900.0]}]}}],"error":null}})", "^GSPC");
    Check(spx.closeDays == std::vector<std::string>({"2025-12-01", "2025-12-02"}), "a day west of Greenwich");

    // After Tokyo closed on the 24th: Yahoo has the price, but no close for the day yet.
    const StockQuote late = ParseStockChart(R"({"chart":{"result":[{"meta":{"symbol":"^N225","gmtoffset":32400,
        "regularMarketPrice":60615.39,"regularMarketTime":1798094700,"instrumentType":"INDEX",
        "regularMarketChangePercent":0.7},"timestamp":[1797897600,1797984000,1798070400],
        "indicators":{"quote":[{"close":[61013.6,60196.63,null]}]}}],"error":null}})", "^N225");
    Check(late.closeDays == std::vector<std::string>({"2026-12-22", "2026-12-23", "2026-12-24"}) &&
                  Near(late.closes.back(), 60615.39),
          "a day whose close is still missing ends the month with its price");
    Check(Near(late.previousClose, 60196.63) && Near(late.change, 60615.39 - 60196.63),
          "its change is over one day, not two");

    // A future: against the settlement, not the last trade of the day before.
    const StockQuote gas = ParseStockChart(R"({"chart":{"result":[{"meta":{"symbol":"NG=F","gmtoffset":-18000,
        "regularMarketPrice":3.0,"regularMarketTime":1798130417,"instrumentType":"FUTURE",
        "regularMarketChangePercent":-4.0},"timestamp":[1798002000,1798122600],
        "indicators":{"quote":[{"close":[3.5,3.0]}]}}],"error":null}})", "NG=F");
    Check(gas.closes.size() == 2 && Near(gas.changePercent, -4.0) && Near(gas.previousClose, 3.125),
          "a future's change is Yahoo's own, against the settlement");

    const StockQuote undated = ParseStockChart(R"({"chart":{"result":[{"meta":{"regularMarketPrice":12.0},
        "indicators":{"quote":[{"close":[10.0,10.0,12.0]}]}}],"error":null}})", "X");
    Check(undated.ok && undated.closes.size() == 3 && undated.closeDays.empty(), "no moments given: the closes without days");
    Check(StockQuote().MonthPercent() == 0, "no closes: no month's change");
    Check(StockChartUrl("^GDAXI").find("/chart/%5EGDAXI?") != std::string::npos, "an index's symbol in the address");

    // The list the board offers.
    std::set<std::string> symbols, names;
    bool typeable = true;
    for (const StockIndex& index : StockIndexes()) {
        symbols.insert(index.symbol);
        names.insert(index.name);
        // What the symbols field reads back is the same symbol.
        typeable = typeable && ParseStockSymbols(index.symbol) == std::vector<std::string>({index.symbol});
    }
    Check(symbols.size() == StockIndexes().size() && names.size() == symbols.size(), "each index once");
    Check(typeable, "the list's symbols can be typed");
    Check(FindStockIndex("^GDAXI") && FindStockIndex("^GDAXI")->name == "DAX" &&
                  FindStockIndex("^GDAXI")->region == StockIndex::Region::Europe,
          "an index by its symbol");
    Check(!FindStockIndex("AAPL"), "a share is no index");
}

void TestCommodities() {
    std::cout << "Commodities\n";
    std::set<std::string> symbols, names;
    bool typeable = true, described = true;
    for (const Commodity& commodity : Commodities()) {
        symbols.insert(commodity.symbol);
        names.insert(CommodityName(commodity.symbol));
        typeable = typeable && ParseStockSymbols(commodity.symbol) == std::vector<std::string>({commodity.symbol});
        described = described && !CommodityName(commodity.symbol).empty() && !CommodityUnitWords(commodity.unit).empty();
    }
    Check(symbols.size() == Commodities().size() && names.size() == symbols.size(), "each commodity once");
    Check(typeable && described, "each can be typed, has a name and a unit");
    Check(FindCommodity("GC=F") && CommodityName("GC=F") == "Gold" &&
                  CommodityUnitWords(FindCommodity("GC=F")->unit) == "US$ per troy ounce",
          "gold is priced by the troy ounce");
    Check(!FindCommodity("^GSPC") && CommodityName("AAPL").empty(), "an index or a share is no commodity");
    Check(StockChartUrl("GC=F").find("/chart/GC%3DF?") != std::string::npos, "a future's symbol in the address");
}

// Yahoo's answer for a currency and the dollar: a row for each day given, the last the running price.
StockQuote DollarRate(const std::string& code, const std::string& moments, const std::string& closes, double price,
                      double dayPercent, long long marketTime = 1798237740) {
    return ParseStockChart(R"({"chart":{"result":[{"meta":{"gmtoffset":0,"instrumentType":"CURRENCY","regularMarketPrice":)" +
                                   std::to_string(price) + R"(,"regularMarketTime":)" + std::to_string(marketTime) +
                                   R"(,"regularMarketChangePercent":)" + std::to_string(dayPercent) +
                                   R"(},"timestamp":[)" + moments + R"(],"indicators":{"quote":[{"close":[)" + closes +
                                   R"(]}]}}],"error":null}})",
                           CurrencySymbol(code));
}

void TestCurrencies() {
    std::cout << "Exchange rates\n";
    using Days = std::vector<std::string>;
    // What Yahoo sent on Friday, 25 December 2026: the row of the 24th is the
    // rate as that day began, the close of the 23rd; the 24th's has no row.
    const StockQuote eur = DollarRate("EUR", "1797897600,1797984000,1798070400,1798156800",
                                      "1.07066,1.0703,1.06746,1.07043", 1.0704, 0.0428);
    Check(eur.ok && Near(eur.changePercent, 0.0428) && std::fabs(eur.previousClose - 1.06994) < 1e-5,
          "a currency's change is Yahoo's own, against the last close, not over two days");
    Check(eur.closeDays == Days({"2026-12-21", "2026-12-22", "2026-12-23", "2026-12-24", "2026-12-25"}),
          "each past rate on the day it closed, the last close among them");
    Check(eur.closes.size() == 5 && Near(eur.closes[2], 1.06746) && std::fabs(eur.closes[3] - 1.06994) < 1e-5 &&
                  Near(eur.closes[4], 1.0704),
          "and the running price last");
    // Friday 18, Saturday 19 (a stray row) and Monday 21 December.
    const StockQuote monday = DollarRate("CHF", "1797552000,1797638400,1797811200", "0.91,0.92,0.93", 0.93, 1.0, 1797850000);
    Check(monday.closeDays == Days({"2026-12-17", "2026-12-18", "2026-12-21"}) &&
                  std::fabs(monday.closes[1] - 0.93 / 1.01) < 1e-9,
          "over a weekend: Monday against Friday, no day at the weekend");
    // The rupiah of 27 November, from another source, among true days.
    const std::string week = "1797811200,1797897600,1797984000,1798070400,1798156800";
    const StockQuote idr = DollarRate("IDR", week, "18214,18243,17708,18350,18425", 18425, 0.1);
    Check(idr.closes.size() == 5 && idr.closeDays == Days({"2026-12-18", "2026-12-21", "2026-12-23", "2026-12-24", "2026-12-25"}) &&
                  !idr.closesDoubtful,
          "a day that does not fit the days around it is left out");
    // The riyal is held at 3.75; its past days were not.
    const StockQuote sar = DollarRate("SAR", week, "3.6311,3.6385,3.6385,3.6375,3.7516", 3.7516, 0.01);
    Check(sar.ok && Near(sar.price, 3.7516) && sar.closes.empty() && sar.closeDays.empty() && sar.closesDoubtful,
          "a past that does not fit today's rate is not given, the rate is");
    const StockQuote brl = DollarRate("BRL", week, "5.904,5.822,5.65,5.558,5.567", 5.567, 0.1);
    Check(brl.closes.size() == 6 && !brl.closesDoubtful, "a currency on the move keeps its days");

    const StockQuote jpy = DollarRate("JPY", "1797897600,1798070400,1798156800", "161.0,161.77,161.8", 161.8, -0.0951);
    const CurrencyRate direct = RateBetween("EUR", "USD", &eur, nullptr);
    Check(direct.have && direct.quote.ok && direct.quote.price == eur.price && Near(direct.quote.changePercent, 0.0428) &&
                  direct.quote.closeDays == eur.closeDays && Near(direct.quote.closes[2], 1.06746),
          "the euro in dollars: as it was read");
    const CurrencyRate back = RateBetween("USD", "EUR", nullptr, &eur);
    Check(back.quote.ok && Near(back.quote.price, 1 / 1.0704) && back.quote.change < 0 && back.quote.closes.size() == 5 &&
                  Near(back.quote.closes[2], 1 / 1.06746),
          "the dollar in euros: the other way round, and so its change");
    const CurrencyRate yen = RateBetween("USD", "JPY", nullptr, &jpy);
    Check(yen.quote.ok && yen.quote.price == jpy.price && Near(yen.quote.changePercent, -0.0951), "the dollar in yen: as it was read");
    const CurrencyRate cross = RateBetween("EUR", "JPY", &eur, &jpy);
    Check(cross.quote.ok && Near(cross.quote.price, 1.0704 * 161.8) &&
                  Near(cross.quote.changePercent, (1.000428 * (1 - 0.000951) - 1) * 100) &&
                  Near(cross.quote.previousClose + cross.quote.change, cross.quote.price),
          "between two others: from both against the dollar");
    Check(cross.quote.closeDays == Days({"2026-12-21", "2026-12-23", "2026-12-24", "2026-12-25"}) &&
                  Near(cross.quote.closes[1], 161.77 * 1.06746),
          "over the days both have");
    Check(Near(RateBetween("JPY", "IDR", &jpy, &idr).quote.price, 18425 / 161.8), "of two that are both so many for a dollar");
    const StockQuote gbp = DollarRate("GBP", "1798156800", "1.2796", 1.2796, 0);
    Check(Near(RateBetween("EUR", "GBP", &eur, &gbp).quote.price, 1.0704 / 1.2796), "and of two in dollars");
    const CurrencyRate riyal = RateBetween("EUR", "SAR", &eur, &sar);
    Check(riyal.quote.ok && Near(riyal.quote.price, 1.0704 * 3.7516) && riyal.quote.closes.empty() && riyal.quote.closesDoubtful,
          "no past days for a rate where one has none that fit");

    // The European Central Bank's file: the newest day first, holidays left out.
    const OfficialRates ecb = ParseEcbRates(R"(<?xml version="1.0" encoding="UTF-8"?>
<gesmes:Envelope xmlns:gesmes="http://www.gesmes.org/xml/2002-08-01" xmlns="http://www.ecb.int/vocabulary/2002-08-01/eurofxref">
<gesmes:subject>Reference rates</gesmes:subject><gesmes:Sender><gesmes:name>European Central Bank</gesmes:name></gesmes:Sender>
<Cube><Cube time="2026-12-24"><Cube currency="USD" rate="1.0700"/><Cube currency="JPY" rate="173.34"/><Cube currency="IDR" rate="19688"/></Cube>
<Cube time='2026-12-23'><Cube currency='USD' rate='1.0680'/><Cube currency='JPY' rate='172.80'/><Cube currency='IDR' rate='N/A'/></Cube>
<Cube time="2026-11-25"><Cube currency="USD" rate="1.0960"/><Cube currency="JPY" rate="175.36"/><Cube currency="RUB" rate="99.5"/></Cube>
<Cube time="2026-11-24"><Cube currency="USD" rate="1.1"/><Cube currency="JPY" rate="176"/></Cube></Cube></gesmes:Envelope>)");
    Check(ecb.ok && ecb.days.size() == 4 && Near(ecb.days.at("2026-12-23").at("USD"), 1.068) &&
                  Near(ecb.days.at("2026-12-23").at("EUR"), 1) && ecb.days.at("2026-12-23").count("IDR") == 0,
          "the central bank's days: every rate against the euro, none where none was set");
    Check(ecb.Covers("IDR") && ecb.Covers("EUR") && !ecb.Covers("SAR") && !ecb.Covers("RUB"),
          "it covers what its newest day has");
    Check(!ParseEcbRates("<html>busy</html>").ok && !ParseEcbRates("").ok && !ParseEcbRates("<Cube time=").ok &&
                  !OfficialRates().Covers("EUR"),
          "an answer that is no such file");
    const CurrencyRate past = RateBetween("EUR", "USD", &eur, nullptr, {&ecb});
    Check(past.official == std::set<std::string>({"ecb"}) && past.quote.closeDays == Days({"2026-11-25", "2026-12-23", "2026-12-24", "2026-12-25"}) &&
                  Near(past.quote.closes[1], 1.068) && Near(past.quote.closes[3], 1.0704) &&
                  Near(past.quote.changePercent, 0.0428),
          "a month of the central bank's days, then the running price; the day's change stays");
    const CurrencyRate pastYen = RateBetween("EUR", "JPY", &eur, &jpy, {&ecb});
    Check(!pastYen.official.empty() && Near(pastYen.quote.closes[0], 175.36) && Near(pastYen.quote.closes[2], 173.34),
          "between two it covers: its own figures");
    const CurrencyRate mixed = RateBetween("EUR", "BRL", &eur, &brl, {&ecb});
    Check(!mixed.official.empty() && mixed.quote.closeDays == Days({"2026-12-23", "2026-12-24", "2026-12-25"}),
          "with one it does not cover: over the days both have");
    const CurrencyRate stillNone = RateBetween("EUR", "SAR", &eur, &sar, {&ecb});
    Check(stillNone.quote.closesDoubtful && stillNone.quote.closes.empty(), "and none where that one's days do not fit");
    StockQuote doubtful = idr;
    doubtful.closes.clear();
    doubtful.closeDays.clear();
    doubtful.closesDoubtful = true;
    const CurrencyRate saved = RateBetween("USD", "IDR", nullptr, &doubtful, {&ecb});
    Check(!saved.official.empty() && !saved.quote.closesDoubtful && saved.quote.closes.size() == 2 && Near(saved.quote.closes[0], 19688 / 1.07),
          "a currency whose own past days do not fit has the central bank's");
    StockQuote january = eur;
    january.day = "2027-01-04";
    Check(RateBetween("EUR", "USD", &january, nullptr, {&ecb}).quote.closeDays == Days({"2026-12-23", "2026-12-24", "2027-01-04"}),
          "a month back over the new year");
    january.day = "2027-06-01";
    Check(RateBetween("EUR", "USD", &january, nullptr, {&ecb}).official.empty(), "days long past are not used");

    // Of the other central banks, by frankfurter.dev: a rate for the weekend too.
    const OfficialRates banks = ParseBankRates(R"([{"date":"2026-12-18","base":"USD","quote":"SAR","rate":3.75},
{"date":"2026-12-19","base":"USD","quote":"SAR","rate":3.7501},{"date":"2026-12-20","base":"USD","quote":"SAR","rate":3.7502},
{"date":"2026-12-24","base":"USD","quote":"SAR","rate":3.75},{"date":"2026-12-25","base":"USD","quote":"SAR","rate":0},
{"date":"soon","base":"USD","quote":"SAR","rate":3.75},{"date":"2026-12-23","base":"EUR","quote":"SAR","rate":4.01}])");
    Check(banks.ok && banks.source == "frankfurter" && banks.days.size() == 2 && Near(banks.days.at("2026-12-18").at("SAR"), 3.75) &&
                  banks.Covers("SAR") && !banks.Covers("PKR"),
          "other central banks' rates: working days alone, nothing that is no rate for a dollar");
    Check(!ParseBankRates(R"({"status":422,"message":"invalid currency: XXX"})").ok && !ParseBankRates("[]").ok &&
                  !ParseBankRates("busy").ok,
          "a code they do not know, and no answer");
    Check(BankRatesUrl("SAR", "2026-12-26") == "https://api.frankfurter.dev/v2/rates?base=USD&quotes=SAR&from=2026-11-21",
          "one currency's last month asked for");
    const CurrencyRate riyalPast = RateBetween("USD", "SAR", nullptr, &sar, {&ecb, nullptr, &banks});
    Check(riyalPast.official == std::set<std::string>({"frankfurter"}) && !riyalPast.quote.closesDoubtful &&
                  riyalPast.quote.closeDays == Days({"2026-12-18", "2026-12-24", "2026-12-25"}) &&
                  Near(riyalPast.quote.closes[0], 3.75) && Near(riyalPast.quote.closes[2], 3.7516),
          "the riyal, whose own past days do not fit, has theirs");
    const CurrencyRate euroRiyal = RateBetween("EUR", "SAR", &eur, &sar, {&ecb, nullptr, &banks});
    Check(euroRiyal.official == std::set<std::string>({"ecb", "frankfurter"}) &&
                  euroRiyal.quote.closeDays == Days({"2026-12-24", "2026-12-25"}) && Near(euroRiyal.quote.closes[0], 3.75 * 1.07),
          "each from the first source that has it");

    // A cryptocurrency, on Saturday the 26th: every day a row, the price a day earlier 49184.6.
    const StockQuote btc = ParseStockChart(R"({"chart":{"result":[{"meta":{"gmtoffset":0,"instrumentType":"CRYPTOCURRENCY",
"currency":"USD","shortName":"Bitcoin USD","regularMarketPrice":49890,"regularMarketTime":1798244000,"regularMarketChangePercent":1.434},
"timestamp":[1797984000,1798070400,1798156800,1798243200],"indicators":{"quote":[{"close":[46998.8,49187.5,49700.3,49890]}]}}],
"error":null}})", CurrencySymbol("BTC"));
    Check(btc.ok && btc.day == "2026-12-26" && Near(btc.changePercent, 1.434) && Near(btc.previousClose, 49890 / 1.01434) &&
                  btc.closes.size() == 4 && !btc.closesDoubtful,
          "a cryptocurrency's change is of the last 24 hours; a day of 4 % is no error");
    const CurrencyRate inDollars = RateBetween("BTC", "USD", &btc, nullptr);
    Check(inDollars.quote.price == btc.price && inDollars.quote.closeDays == btc.closeDays && Near(inDollars.quote.changePercent, 1.434),
          "in dollars: as it was read");
    const CurrencyRate inEuros = RateBetween("BTC", "EUR", &btc, &eur, {&ecb});
    Check(Near(inEuros.quote.price, 49890 / 1.0704) && Near(inEuros.quote.changePercent, 1.434) &&
                  inEuros.quote.closeDays == Days({"2026-12-23", "2026-12-24", "2026-12-25", "2026-12-26"}) &&
                  Near(inEuros.quote.closes[1], 49187.5 / 1.07) && Near(inEuros.quote.closes[2], 49700.3 / 1.0704) &&
                  Near(inEuros.quote.closes[3], inEuros.quote.price),
          "in euros on a Saturday: the euro stands at Friday's rate, without Friday's change");
    const CurrencyRate ofEuros = RateBetween("EUR", "BTC", &eur, &btc, {&ecb});
    Check(Near(ofEuros.quote.price * inEuros.quote.price, 1) && ofEuros.quote.closeDays == inEuros.quote.closeDays &&
                  Near(ofEuros.quote.closes[1], 1.07 / 49187.5),
          "and a euro in it, the other way round");
    Check(CurrencySymbol("BTC") == "BTC-USD" && CurrencySymbol("SUI") == "SUI20947-USD" && IsCryptocurrency("DOGE") &&
                  !IsCryptocurrency("EUR") && CurrencyName("DOGE") == "Dogecoin",
          "its symbol, and its name");
    Check(AmountPlaces("BTC", 0.0021454) == 7 && AmountPlaces("BTC", 0.000021454) == 8 && AmountPlaces("BTC", 1.5) == 4 &&
                  AmountPlaces("USDT", 107.12) == 2 && AmountPlaces("BTC", 0) == 2,
          "an amount of it with five figures, to the eighth decimal");

    Check(!RateBetween("EUR", "JPY", &eur, nullptr).have && !RateBetween("USD", "JPY", nullptr, nullptr).have,
          "no rate before both were read");
    const StockQuote none = ParseStockChart(R"({"chart":{"result":null,"error":{"description":"No data found"}}})", "XXX=X");
    const CurrencyRate wrong = RateBetween("EUR", "XXX", &eur, &none);
    Check(wrong.have && !wrong.quote.ok && wrong.quote.error == "No data found", "a code there is no currency for");
    Check(Near(RateBetween("EUR", "EUR", &eur, &eur).quote.price, 1), "a currency in itself is one");
    Check(CurrencySymbol("JPY") == "JPY=X" && CurrencySymbol("EUR") == "EURUSD=X" && CurrencySymbol("USD").empty(),
          "the symbol a rate is read by");

    std::set<std::string> codes, names;
    bool valid = true;
    for (const Currency& currency : Currencies()) {
        codes.insert(currency.code);
        names.insert(CurrencyName(currency.code));
        valid = valid && WidgetSettings::IsCurrencyCode(currency.code) && !CurrencyName(currency.code).empty();
    }
    Check(valid && codes.size() == Currencies().size() && names.size() == codes.size(), "each currency once, with a name");
    Check(ParseCurrencyCodes(" usd, chf;EUR usd 12 AAPL doge") == Days({"USD", "CHF", "EUR", "DOGE"}), "codes as they are typed");

    Check(CurrencyOfLocale("de-DE") == "EUR" && CurrencyOfLocale("de_CH.UTF-8") == "CHF" &&
                  CurrencyOfLocale("en_GB") == "GBP" && CurrencyOfLocale("en") == "USD" && CurrencyOfLocale("ja") == "JPY" &&
                  CurrencyOfLocale("zh-Hant-TW") == "TWD" && CurrencyOfLocale("pt-BR") == "BRL" &&
                  CurrencyOfLocale("bg-BG") == "EUR" && CurrencyOfLocale("") == "USD",
          "what is paid with in a region, or where a language is spoken");
    bool offered = true;
    for (const char* tag : {"US", "CA", "MX", "BR", "DE", "GB", "CH", "SE", "NO", "DK", "IS", "PL", "CZ", "HU", "RO", "UA",
                            "TR", "RU", "JP", "CN", "HK", "TW", "KR", "IN", "PK", "SG", "TH", "VN", "ID", "MY", "PH", "AU",
                            "NZ", "AE", "SA", "IL", "EG", "MA", "NG", "KE", "ZA", "AR", "CL", "CO"}) {
        offered = offered && codes.count(CurrencyOfLocale(std::string("xx-") + tag)) == 1;
    }
    Check(offered, "every region's is one the board offers");

    Check(RatePlaces(1.0704) == 4 && RatePlaces(172.8) == 2 && RatePlaces(27815) == 2 && RatePlaces(0.9342) == 4 &&
                  RatePlaces(0.005787) == 6 && RatePlaces(0.00003595) == 8 && RatePlaces(0) == 4,
          "a rate's decimals: four, fewer for a large one, more for a tiny one");
    Check(AmountPlaces("USD", 267.6) == 2 && AmountPlaces("JPY", 43200) == 0 && AmountPlaces("USD", 0.0058) == 4 &&
                  AmountPlaces("JPY", 0.17) == 2 && AmountPlaces("KWD", 12) == 3 && AmountPlaces("USD", 0) == 2,
          "an amount's decimals: the currency's coins, more below the smallest");

    using UltraCanvas::UltraLocalisation;
    double amount = 7;
    for (const char* language : {"en", "de"}) {
        UltraLocalisation::OverrideSystemFormats(UltraLocalisation::LanguageFormats(language));
        const bool german = std::string(language) == "de";
        Check(ParseAmount("250", amount) && Near(amount, 250) && ParseAmount(german ? "1.234,50" : "1,234.50", amount) &&
                      Near(amount, 1234.5) && ParseAmount("0,5", amount) && Near(amount, 0.5) && ParseAmount("0.5", amount) &&
                      Near(amount, 0.5) && ParseAmount("12.", amount) && Near(amount, 12) && ParseAmount("0", amount),
              std::string("an amount as it is typed, ") + language);
    }
    UltraLocalisation::OverrideSystemFormats(std::nullopt);
    amount = 7;
    Check(!ParseAmount("", amount) && !ParseAmount("abc", amount) && !ParseAmount("-5", amount) &&
                  !ParseAmount("9999999999999", amount) && !ParseAmount(".", amount) && Near(amount, 7),
          "what is no amount leaves it as it was");

    DesktopSettings settings;
    settings.widgets.board.clear();
    DesktopWidget& card = settings.widgets.AddWidget("currencies");
    Check(card.display == "values" && Near(card.amount, 1), "the card shows values of one at first");
    card.base = "CHF";
    card.symbols = {"USD", "DOGE"};
    card.amount = 1234.56;
    card.display = "graphs";
    DesktopSettings loaded;
    Check(loaded.FromJson(settings.ToJson()) && loaded.widgets.board.size() == 1 &&
                  loaded.widgets.board[0].kind == "currencies" && loaded.widgets.board[0].base == "CHF" &&
                  loaded.widgets.board[0].symbols == Days({"USD", "DOGE"}) && Near(loaded.widgets.board[0].amount, 1234.56) &&
                  loaded.widgets.board[0].display == "graphs",
          "the currencies, the amount and its currency, across a save");
    Check(loaded.FromJson(R"({"widgets":{"board":[{"kind":"currencies","base":"euro","symbols":["USD","^GSPC"],"amount":-3}]}})") &&
                  loaded.widgets.board.size() == 1 && loaded.widgets.board[0].base.empty() &&
                  loaded.widgets.board[0].symbols == Days({"USD"}) && Near(loaded.widgets.board[0].amount, 1),
          "what is no currency or no amount is dropped");
}

void TestEarth() {
    std::cout << "The Earth\n";
    Check(MomentSeconds("1970-01-02") == 86400 && MomentSeconds("2026-12-24T16:00:00Z") == 1798128000,
          "a day's and a moment's seconds");
    Check(MomentSeconds("") == -1 && MomentSeconds("2026-13-01") == -1 && MomentSeconds("2026-12-24T16:00") == -1,
          "any other text is no moment");
    std::set<std::string> names;
    bool displays = true;
    for (const EarthView& view : EarthViews()) {
        names.insert(EarthViewName(view.id));
        displays = displays && WidgetSettings::IsWidgetDisplay("earth", view.id);
    }
    Check(EarthViews().size() == 10 && names.size() == 10 && !names.count("") && displays,
          "each picture has a name and can be kept in the settings");
    const EarthView& sea = *FindEarthView("sea");
    const EarthView& earth = *FindEarthView("earth");
    const EarthView& americas = *FindEarthView("americas");
    Check(!FindEarthView("moon"), "no other picture");
    Check(EarthTimesUrl(americas, "2026-12-30") ==
                  "https://gibs.earthdata.nasa.gov/wmts/epsg4326/best/1.0.0/GOES-East_ABI_GeoColor/default/1km/all/"
                  "2026-12-23--2026-12-31.xml",
          "the address of a layer's times, over the end of a month");

    // As GIBS answers: spans with a gap between them, here not in order.
    const std::string open = "<Domains xmlns:ows='http://www.opengis.net/ows/1.1'><DimensionDomain><ows:Identifier>time"
                             "</ows:Identifier><Domain>";
    const std::string close = "</Domain><Size>2</Size></DimensionDomain></Domains>";
    Check(ParseEarthTimes(open + "2026-12-24T16:20:00Z/2026-12-24T16:20:00Z/PT10M,2026-12-21/2026-12-24T16:00:00Z/PT10M" +
                                  close, americas, 3) ==
                  std::vector<std::string>({"2026-12-24T16:20:00Z", "2026-12-24T16:00:00Z", "2026-12-24T15:50:00Z"}),
          "the newest moments first, across a gap");
    const std::string days = open + "2026-12-28/2027-01-01/P1D" + close;
    Check(ParseEarthTimes(days, sea, 3) == std::vector<std::string>({"2027-01-01", "2026-12-31", "2026-12-30"}),
          "the newest days first, across the year's end");
    Check(ParseEarthTimes(days, earth, 2) == std::vector<std::string>({"2026-12-31", "2026-12-30"}),
          "a day still being put together is left out");
    Check(ParseEarthTimes(open + "2026-12-23/2026-12-23/P1D" + close, sea, 3).size() == 1, "one day alone");
    Check(ParseEarthTimes("<Domains/>", sea, 3).empty() && ParseEarthTimes("no answer", sea, 3).empty(),
          "no times in the answer");
    const std::string address = EarthPictureUrl(americas, "2026-12-24T16:00:00Z", 2);
    Check(address.find("&BBOX=-145,-60,-5,60&WIDTH=1792&HEIGHT=1536&") != std::string::npos &&
                  address.find("&TIME=2026-12-24T16:00:00Z") != std::string::npos,
          "the picture's address: its area, twice its size, its moment");

    // EUMETView's answer: one span, its seconds with thousandths.
    const EarthView& europe = *FindEarthView("europe");
    Check(EarthTimesUrl(europe, "2026-12-24") ==
                  "https://view.eumetsat.int/geoserver/mtg_fd/rgb_geocolour/ows?service=WMS&version=1.3.0"
                  "&request=GetCapabilities",
          "the address of Meteosat's times");
    Check(ParseEarthTimes("<Dimension name=\"time\" default=\"2026-12-24T17:30:00Z\" units=\"ISO8601\" "
                          "nearestValue=\"1\">2024-09-23T00:00:00.000Z/2026-12-24T17:30:00.000Z/PT10M</Dimension>",
                          europe, 2) == std::vector<std::string>({"2026-12-24T17:30:00Z", "2026-12-24T17:20:00Z"}),
          "Meteosat's newest moments");
    const std::string meteosat = EarthPictureUrl(europe, "2026-12-24T17:30:00Z");
    Check(meteosat.compare(0, 42, "https://view.eumetsat.int/geoserver/ows?SE") == 0 &&
                  meteosat.find("&LAYERS=mtg_fd:rgb_geocolour&") != std::string::npos &&
                  meteosat.find("&BBOX=-52,-38,62,70&WIDTH=912&HEIGHT=864&") != std::string::npos,
          "the address of Meteosat's picture");

    // JMA's map of Asia and Australia: its list of moments, and a tile of it.
    const EarthView& asiaMap = *FindEarthView("asia");
    Check(!asiaMap.globe && EarthTimesUrl(asiaMap, "2026-12-29") ==
                                    "https://www.jma.go.jp/bosai/himawari/data/satimg/targetTimes_fd.json",
          "the address of the map's times");
    const std::string moments = R"([{"basetime": "20261229005000", "validtime": "20261229005000"},
                                    {"basetime": "20261229035000", "validtime": "20261229035000"},
                                    {"basetime": "20261229040000", "validtime": "20261229040000"},
                                    {"basetime": "tomorrow"}, 7,
                                    {"basetime": "20261229041000", "validtime": "20261229041000"}])";
    Check(ParseEarthTimes(moments, asiaMap, 6) ==
                  std::vector<std::string>({"2026-12-29T04:00:00Z", "2026-12-29T03:50:00Z"}),
          "the map's newest moments by daylight");
    Check(ParseEarthTimes("<html>", asiaMap, 6).empty() && ParseEarthTimes("{}", asiaMap, 6).empty(),
          "no list of them in the answer");
    const std::string tile = "https://www.jma.go.jp/bosai/himawari/data/satimg/20261229040000/fd/20261229040000/REP/ETC/4/";
    Check(EarthTileUrl(asiaMap, "2026-12-29T04:00:00Z", 4, 13, 9) == tile + "13/9.jpg" &&
                  EarthTileUrl(asiaMap, "2026-12-29T04:00:00Z", 4, 16, 9) == tile + "0/9.jpg" &&
                  EarthTileUrl(asiaMap, "2026-12-29T04:00:00Z", 4, -1, 9) == tile + "15/9.jpg",
          "the address of a tile, also past 180 degrees");
    Check(EarthTileUrl(asiaMap, "soon", 4, 13, 9).empty() && EarthTileUrl(europe, "2026-12-29T04:00:00Z", 4, 1, 1).empty() &&
                  EarthPictureUrl(asiaMap, "2026-12-29T04:00:00Z").empty(),
          "no address where there is none");
    Check(EarthServiceName(asiaMap.service) == "JMA, NOAA/NESDIS, CSU/CIRA" &&
                  EarthServiceCredit(asiaMap, "2026-12-29T04:00:00Z").find("put together") != std::string::npos,
          "the map's makers, and that it is not as they published it");

    // The page of JMA's pictures: a file is named by the time its scan began.
    const EarthView& asia = *FindEarthView("asia-globe");
    const std::string page = "<option value=\"trm\">True Color Reproduction Image</option>"
                             "<option value=0600>06:10 UTC 1 January 2027</option>"
                             "<option value=0550>06:00 UTC 1 January 2027</option>"
                             "<option value=2350>00:00 UTC 1 January 2027</option>"
                             "<option value=2340>23:50 UTC 31 December 2026</option>";
    Check(ParseEarthTimes(page, asia, 6) == std::vector<std::string>({"2027-01-01T06:00:00Z", "2027-01-01T00:00:00Z"}),
          "Himawari's newest moments by daylight");
    Check(EarthPictureUrl(asia, "2027-01-01T06:00:00Z", 2) ==
                          "https://www.data.jma.go.jp/mscweb/data/himawari/img/fd_/fd__trm_0550.jpg" &&
                  EarthPictureUrl(asia, "2027-01-01T00:00:00Z").find("fd__trm_2350.jpg") != std::string::npos,
          "the address of Himawari's picture, across midnight");
    Check(EarthServiceName(europe.service) == "EUMETSAT" && EarthServiceName(asia.service) == "JMA, NOAA/NESDIS, CSU/CIRA" &&
                  EarthServiceName(sea.service) == "NASA" &&
                  EarthServiceCredit(europe, "2026-12-24T17:30:00Z").find("EUMETSAT Meteosat product 2026") == 0,
          "who a picture is from, in the words its terms ask for");

    // Europe alone, in metres of its own map; India by daylight.
    const EarthView& closeup = *FindEarthView("europe-closeup");
    const std::string alone = EarthPictureUrl(closeup, "2026-12-24T17:30:00Z");
    Check(alone.find("&LAYERS=mtg_fd:rgb_geocolour,backgrounds:ne_10m_coastline&") != std::string::npos &&
                  alone.find("&SRS=EPSG:3035&BBOX=1400000,1000000,6600000,5457000&WIDTH=1008&HEIGHT=864&") !=
                          std::string::npos,
          "the address of the picture of Europe, with its coastlines");
    const EarthView& india = *FindEarthView("india");
    Check(ParseEarthTimes("<Dimension name=\"time\">2026-12-23T00:00:00.000Z/2026-12-24T18:00:00.000Z/PT15M</Dimension>",
                          india, 2) == std::vector<std::string>({"2026-12-24T09:00:00Z", "2026-12-24T08:45:00Z"}),
          "India's newest moments by daylight, every quarter of an hour");
    Check(EarthServiceCredit(india, "2026-12-24T09:00:00Z") ==
                  "EUMETSAT Meteosat product 2026 (Natural Colour Enhanced, EUMETView), CC BY 4.0",
          "the picture's own name in its credit");
}

// `count` moments `minutes` apart, oldest first, the newest at `last` (within a month of 28 days or more).
std::vector<std::string> MomentsUntil(const std::string& last, int minutes, int count) {
    std::vector<std::string> times;
    const long long end = MomentSeconds(last);
    for (int i = count - 1; i >= 0; --i) {
        const long long at = end - i * 60LL * minutes;
        const std::chrono::year_month_day day{std::chrono::floor<std::chrono::days>(std::chrono::sys_seconds{std::chrono::seconds{at}})};
        char text[40];
        std::snprintf(text, sizeof(text), "%04d-%02u-%02uT%02lld:%02lld:00Z", static_cast<int>(day.year()),
                      static_cast<unsigned>(day.month()), static_cast<unsigned>(day.day()), at / 3600 % 24, at / 60 % 60);
        times.push_back(text);
    }
    return times;
}

// The pictures of the Earth that are kept, for the card's slider and its movie.
void TestEarthArchive() {
    namespace fs = std::filesystem;
    using Days = std::vector<std::string>;
    std::cout << "The Earth's kept pictures\n";
    Check(EarthFileName("2026-12-24T16:00:00Z") == "2026-12-24T160000Z.jpg" && EarthFileName("2026-12-23") == "2026-12-23.jpg",
          "a file named by its moment, with no colon");
    Check(EarthFileTime("2026-12-24T160000Z.jpg") == "2026-12-24T16:00:00Z" && EarthFileTime("2026-12-23.jpg") == "2026-12-23",
          "and its moment from the name");
    Check(EarthFileName("../../x").empty() && EarthFileTime("new.part").empty() && EarthFileTime("2026-13-23.jpg").empty() &&
                  EarthFileTime("2026-12-24T16:00:00Z.jpg").empty() && EarthFileTime(".jpg").empty(),
          "nothing else is a picture's name");

    // Forty days of a satellite's pictures, one every half hour.
    const std::string now = "2026-12-28T12:00:00Z";
    const std::vector<std::string> all = MomentsUntil(now, 30, 40 * 48);
    const std::vector<std::string> drop = EarthTimesToDrop(all, now);
    std::vector<std::string> kept;
    std::set_difference(all.begin(), all.end(), drop.begin(), drop.end(), std::back_inserter(kept));
    const auto within = [&](const std::vector<std::string>& times, int from, int until) {   // days before now
        return std::count_if(times.begin(), times.end(), [&](const std::string& time) {
            const long long age = MomentSeconds(now) - MomentSeconds(time);
            return age >= from * 86400LL && age < until * 86400LL;
        });
    };
    Check(within(kept, 0, 7) == 7 * 48, "every picture of the last week is kept");
    Check(std::abs(within(kept, 7, 31) - 24 * 8) <= 1 && within(kept, 31, 99) == 0,
          "one in three hours of the month before it, and none older");
    Check(EarthTimesToDrop(kept, now).empty(), "a second look removes nothing more");
    std::vector<std::string> days;
    for (int i = 1; i <= 31; ++i) days.push_back("2026-12-" + std::string(i < 10 ? "0" : "") + std::to_string(i));
    Check(EarthTimesToDrop(days, "2027-01-05") == Days({"2026-12-01", "2026-12-02", "2026-12-03", "2026-12-04", "2026-12-05"}),
          "a picture a day: each one, for a month");

    Check(EarthTimesOf(kept, "week").size() == 7 * 48 && EarthTimesOf(kept, "day").size() == 48, "the last week, the last day");
    const std::vector<std::string> month = EarthTimesOf(kept, "month");
    Check(std::abs(static_cast<int>(month.size()) - 31 * 8) <= 2 && month.back() == now, "the last month, evenly, up to the newest");
    Check(EarthTimesOf(days, "week").size() == 7 && EarthTimesOf(days, "day").size() == 7 && EarthTimesOf(days, "month").size() == 31,
          "a picture a day: a day alone is no movie, so a week");
    Check(EarthTimesOf({}, "week").empty() && EarthTimesOf({now}, "week") == Days({now}), "none, and one");
    Check(EarthMovieRate(7) == 3 && EarthMovieRate(48) == 8 && Near(EarthMovieRate(336), 22.4) && EarthMovieRate(5000) == 24,
          "a week of them plays in a quarter of a minute");

    // On the disk, in a folder with a name of its own.
    const fs::path folder = fs::temp_directory_path() / ("ultradesktop-earth-\xC3\xA4-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    const EarthArchive archive(folder);
    Check(archive.Times("europe").empty() && archive.Read("europe", now).empty(), "nothing kept yet");
    EarthPicture picture;
    picture.ok = true;
    picture.view = "europe";
    bool stored = true;
    for (const char* time : {"2026-12-28T11:30:00Z", "2026-12-28T12:00:00Z", "2026-11-20T12:00:00Z"}) {
        picture.time = time;
        picture.bytes = std::string("\xFF\xD8 ") + time;
        stored = archive.Keep(picture) && stored;
    }
    picture.time = now;
    picture.bytes = "\xFF\xD8 again";
    stored = archive.Keep(picture) && stored;
    Check(stored && archive.Times("europe") == Days({"2026-12-28T11:30:00Z", "2026-12-28T12:00:00Z"}),
          "two pictures, in their order; one five weeks old is gone");
    Check(archive.Read("europe", now) == "\xFF\xD8 again" && archive.Read("europe", "2026-12-28T11:30:00Z").size() == 23,
          "their bytes as they came, the later of one moment");
    Check(archive.Times("americas").empty(), "each view on its own");

    // A click on the picture: the large one as a file for UltraViewer.
    {
        const fs::path large = folder / "large";
        const EarthView& europe = *FindEarthView("europe");
        const std::string name = "Europe: north/south";   // a language may have anything in it
        int asked = 0;
        bool answers = true;
        const auto fetch = [&](const std::string& view, const std::string& time) {
            ++asked;
            EarthPicture big;
            big.view = view;
            big.time = time;
            big.ok = answers;
            if (answers) big.bytes = "\xFF\xD8 large";
            else big.error = "no network";
            return big;
        };
        std::string why;
        const auto open = [&](const std::string& time) {
            return EarthPictureToOpen(archive, large, europe, name, time, why, fetch);
        };
        const fs::path opened = open(now);
        Check(UltraCanvas::PathToUtf8(opened.filename()) == "Europe  north south 2026-12-28T120000Z.jpg" && why.empty() &&
                      fs::is_regular_file(opened) && fs::file_size(opened) == 8,
              "the large picture is fetched into a file with a name to read");
        Check(open(now) == opened && asked == 1, "clicked again, it is not fetched again");
        answers = false;
        const fs::path kept = open("2026-12-28T11:30:00Z");
        Check(asked == 2 && kept == archive.FileOf("europe", "2026-12-28T11:30:00Z") && fs::is_regular_file(kept) && why.empty(),
              "without a network, the one the card has");
        Check(open("2026-12-28T10:00:00Z").empty() && why == "no network", "with neither, the reason");
        Check(open("../x").empty() && archive.FileOf("europe", "../x").empty(), "no moment, no file");
        answers = true;
        for (const std::string& time : MomentsUntil(now, 30, 30)) open(time);
        Check(std::distance(fs::directory_iterator(large), fs::directory_iterator()) == static_cast<long>(kEarthLargeKept),
              "the large ones do not pile up");
        asked = 0;
        EarthPicture disc;
        disc.ok = true;
        disc.view = "asia-globe";
        disc.time = "2026-12-28T06:00:00Z";
        disc.bytes = "\xFF\xD8 disc";
        Check(archive.Keep(disc) &&
                      EarthPictureToOpen(archive, large, *FindEarthView("asia-globe"), "Asia", disc.time, why, fetch) ==
                              archive.FileOf("asia-globe", disc.time) && asked == 0,
              "a service with one size: the card's is the large one");
    }

    // Kept while "asia" was the globe.
    {
        const EarthArchive before(folder / "before");
        EarthPicture old;
        old.ok = true;
        old.view = "asia";
        old.bytes = "\xFF\xD8 old";
        old.time = "2026-12-28T04:00:00Z";
        before.Keep(old);
        before.MoveOldGlobes();
        const Days globe = {"2026-12-28T04:00:00Z"};
        Check(before.Times("asia").empty() && before.Times("asia-globe") == globe,
              "the globes kept as Asia go to Asia's globe");
        old.time = "2026-12-29T04:00:00Z";
        before.Keep(old);
        before.MoveOldGlobes();
        Check(before.Times("asia") == Days({"2026-12-29T04:00:00Z"}) && before.Times("asia-globe") == globe,
              "and the maps that follow stay");
        const EarthArchive fresh(folder / "fresh");
        fresh.MoveOldGlobes();
        fresh.Keep(old);
        fresh.MoveOldGlobes();
        Check(fresh.Times("asia").size() == 1 && fresh.Times("asia-globe").empty(), "the first pictures ever are maps");
        EarthArchive(fs::path()).MoveOldGlobes();
    }
    picture.view = "../elsewhere";
    Check(!archive.Keep(picture) && archive.Times("../elsewhere").empty(), "only the views there are");
    picture.view = "sea";
    picture.time = "2027-02-20";
    Check(archive.Keep(picture) && archive.Times("europe").empty() && archive.Times("sea").size() == 1,
          "a view no longer shown ages with the others");
    Check(!EarthArchive(fs::path()).Keep(picture) && EarthArchive(fs::path()).Times("sea").empty(), "with no folder nothing is kept");
    std::error_code ignored;
    fs::remove_all(folder, ignored);

    DesktopSettings settings, loaded;
    settings.widgets.board.clear();
    Check(settings.widgets.AddWidget("earth").period == "week", "a new card looks a week back");
    settings.widgets.board[0].period = "month";
    Check(loaded.FromJson(settings.ToJson()) && loaded.widgets.board.size() == 1 && loaded.widgets.board[0].period == "month",
          "what was chosen, across a save");
    Check(loaded.FromJson(R"({"widgets":{"board":[{"kind":"earth"},{"kind":"earth","period":"century"}]}})") &&
                  loaded.widgets.board.size() == 2 && loaded.widgets.board[0].period == "week" &&
                  loaded.widgets.board[1].period == "week",
          "none in the file, or an unknown one: a week");
}

// The picture asked for as the background of a screen.
void TestLiveEarth() {
    std::cout << "The live Earth behind the desktop\n";
    const EarthView& americas = *FindEarthView("americas");
    const EarthView& sea = *FindEarthView("sea");
    Check(WallpaperEarthFormat(americas, "fill", 1920, 1080, true) == EarthFormat{true, 1920, 1080},
          "filling a screen: the landscape in the screen's own pixels");
    Check(WallpaperEarthFormat(americas, "fill", 1920, 1080, false) == EarthFormat{true, 960, 540},
          "not in high resolution: half as many each way");
    Check(WallpaperEarthFormat(americas, "fill", 1920, 1200, true) == EarthFormat{true, 2133, 1200},
          "a squarer screen: tall enough, its sides cut off");
    Check(WallpaperEarthFormat(americas, "whole", 1920, 1080, true) == EarthFormat{false, 1260, 1080},
          "the whole picture: as high as the screen");
    Check(WallpaperEarthFormat(americas, "stretch", 1920, 1080, true) == EarthFormat{false, 1920, 1646},
          "stretched: the whole picture, no axis enlarged");
    Check(!WallpaperEarthFormat(americas, "fill", 1080, 1920, true).landscape, "an upright screen: no landscape");
    Check(WallpaperEarthFormat(sea, "fill", 1920, 1080, true) == EarthFormat{false, 2430, 1080},
          "a map of the world has no other landscape");
    bool withinScreen = true;
    for (const EarthView& view : EarthViews()) {
        if (view.globe) continue;
        for (const char* fit : {"fill", "whole", "stretch"}) {
            const EarthFormat format = WallpaperEarthFormat(view, fit, 7680, 4320, true);
            withinScreen = withinScreen && format.width * 1.0 * format.height <= kWallpaperEarthPixels * 1.001 &&
                    format.width * 1.0 * format.height > kWallpaperEarthPixels * 0.99;
        }
        if (view.landscape.Empty()) continue;
        // 16 to 9 on the map too, less what a degree of longitude is shorter by.
        const double shape = (view.landscape.east - view.landscape.west) / (view.landscape.north - view.landscape.south);
        Check(std::abs(shape - 16.0 / 9.0) < 0.01, "the landscape of \"" + view.id + "\" is 16 to 9");
    }
    Check(withinScreen, "at most a 4K screen's pixels, whatever the screen");
    const EarthView& asia = *FindEarthView("asia-globe");
    Check(asia.globe && EarthWallpaperFit(asia, "fill") == "whole" && EarthWallpaperFit(asia, "stretch") == "whole" &&
                  EarthWallpaperFit(americas, "fill") == "fill",
          "a round Earth is shown whole, a map the way the setting says");
    Check(WallpaperEarthFormat(asia, "fill", 3840, 2160, true) == EarthFormat{false, 601, 601} &&
                  WallpaperEarthFormat(asia, "whole", 1920, 1080, false) == EarthFormat{false, 601, 601},
          "Himawari's one size for every screen: never fetched twice");
    const EarthView& globe = *FindEarthView("europe-globe");
    Check(globe.globe && EarthWallpaperFit(globe, "fill") == "whole" &&
                  WallpaperEarthFormat(globe, "fill", 3840, 2160, true) == EarthFormat{false, 2160, 2160} &&
                  WallpaperEarthFormat(globe, "stretch", 3840, 2160, false) == EarthFormat{false, 1080, 1080},
          "Europe and Africa as a globe: whole, as high as the screen");
    const std::string disc = EarthPictureUrl(globe, "2026-12-24T12:00:00Z", EarthFormat{false, 2160, 2160});
    Check(disc.find("https://view.eumetsat.int/geoserver/ows?") == 0 &&
                  disc.find("&SRS=AUTO:42003,9001,0,0&") != std::string::npos &&
                  disc.find("&BBOX=-6600000,-6600000,6600000,6600000&WIDTH=2160&HEIGHT=2160&") != std::string::npos,
          "the address of it, as seen from straight above: " + disc);
    Check(EarthPictureUrl(americas, "2026-12-24T16:00:00Z", EarthFormat{true, 1920, 1080})
                          .find("&BBOX=-151,-28.5,1,57&WIDTH=1920&HEIGHT=1080&") != std::string::npos &&
                  EarthPictureUrl(americas, "2026-12-24T16:00:00Z", EarthFormat{}) ==
                          EarthPictureUrl(americas, "2026-12-24T16:00:00Z"),
          "the address of it; no format asks for the card's picture");

    DesktopSettings settings;
    Check(settings.wallpaperFit == "fill" && settings.liveEarth.empty(), "at first a picture that fills the screen");
    settings.wallpaperFit = "stretch";
    settings.liveEarth = "europe-closeup";
    settings.liveEarthMinutes = 1440;
    settings.liveEarthHighResolution = false;
    DesktopSettings again;
    Check(again.FromJson(settings.ToJson()) && again.wallpaperFit == "stretch" && again.liveEarth == "europe-closeup" &&
                  again.liveEarthMinutes == 1440 && !again.liveEarthHighResolution,
          "the background's settings across a save");
    DesktopSettings odd;
    Check(odd.FromJson(R"({"wallpaperFit":"tiled","liveEarth":"moon","liveEarthMinutes":0})") &&
                  odd.wallpaperFit == "fill" && odd.liveEarth.empty() && odd.liveEarthMinutes == 10,
          "values the desktop does not know");
    std::set<std::string> words;
    for (const int minutes : kLiveEarthMinutes) words.insert(LiveEarthEveryWords(minutes));
    Check(words.size() == std::size(kLiveEarthMinutes) && LiveEarthEveryWords(45) == "Every 45 minutes",
          "how often, in words");
}

void TestCo2() {
    std::cout << "The CO2 level\n";
    // NOAA's file: a header, then a row a day. A year of days, ending on the 29th of February.
    std::string file = "# USE OF NOAA GML DATA\n# year  month  day smoothed    trend\n";
    long long moment = MomentSeconds("2027-02-28");
    const long long last = MomentSeconds("2028-02-29");
    int row = 0;
    for (; moment <= last; moment += 86400, ++row) {
        const std::time_t t = static_cast<std::time_t>(moment);
        const std::tm* day = std::gmtime(&t);
        file += "  " + std::to_string(day->tm_year + 1900) + "    " + std::to_string(day->tm_mon + 1) + "    " +
                std::to_string(day->tm_mday) + "   " + std::to_string(430 + row / 100) + ".25   429.50\n";
    }
    file += "  2028     3     1  -999.99  -999.99\n  2028     3";
    const Co2Report co2 = ParseCo2(file);
    Check(co2.ok && co2.day == "2028-02-29" && Near(co2.level, 433.25), "the newest day with a figure");
    Check(Near(co2.yearBefore, 430.25), "a year before the 29th of February: the 28th or the 1st of March");
    Check(co2.decadeBefore == 0, "ten years before the file begins: not given");
    Check(co2.days.size() == static_cast<size_t>((row + 6) / 7) && co2.days.back() == co2.day &&
                  co2.levels.size() == co2.days.size() && co2.trend.size() == co2.days.size() &&
                  MomentSeconds(co2.days.back()) - MomentSeconds(co2.days[co2.days.size() - 2]) == 7 * 86400,
          "a day a week for the graph, ending with the newest");
    const std::vector<double>& history = Co2History();
    bool rising = true;
    for (size_t i = 10; i < history.size(); ++i) rising = rising && history[i] > history[i - 10];
    Check(history.size() == 2025 - kCo2FirstYear + 1 && Near(history.front(), 289.5) && Near(history.back(), 425.63) &&
                  Near(history[static_cast<size_t>(kCo2FirstMeasured - kCo2FirstYear)], 315.98),
          "a level for each year from 1880 to 2025, Mauna Loa's from 1959 on");
    Check(rising, "each year higher than the one ten years before");
    // The file above begins in February 2027: that year has no mean.
    Check(co2.years.size() == history.size() + 1 && co2.years.front() == 1880 && co2.years.back() == 2028 &&
                  co2.yearLevels.size() == co2.years.size() && Near(co2.yearLevels.back(), 429.5),
          "the years after them from the file, without the seasons");
    const Co2Report later = ParseCo2("2024 1 1 400.0 400.0\n2026 1 1 428.0 427.0\n2026 1 2 428.2 427.5\n");
    Check(later.years.size() == history.size() + 1 && later.years.back() == 2026 &&
                  Near(later.yearLevels.back(), 427.25) && Near(later.yearLevels[2024 - 1880], 422.79),
          "the running year so far; a year that is over keeps its level");
    Check(!ParseCo2("<html>404</html>").ok && !ParseCo2("").ok, "any other text fails");
}

void TestSettings() {
    std::cout << "Widget settings\n";
    DesktopSettings fresh;
    Check(!fresh.widgets.HasPlace() && fresh.widgets.weatherOnBar, "no place at first, the weather on the bar");
    Check(fresh.widgets.firstBoard && fresh.widgets.board.size() == 10 && fresh.widgets.board[9].kind == "ultranews",
          "a first board of ten cards, ULTRA OS News last");

    DesktopSettings settings;
    settings.widgets.placeName = "Berlin, Land Berlin, Germany";
    settings.widgets.latitude = 52.52437;
    settings.widgets.longitude = 13.41053;
    settings.widgets.units = "imperial";
    settings.widgets.refreshMinutes = 45;
    settings.widgets.boardVisible = true;
    settings.widgets.weatherOnBar = false;
    settings.widgets.stocksSource = "finnhub";
    settings.widgets.stocksKeyStamp = 3;
    settings.widgets.board.clear();
    settings.widgets.AddWidget("news").feed = "https://feeds.example.org/rss";
    settings.widgets.AddWidget("stocks").symbols = {"AAPL", "SAP.DE"};
    DesktopWidget& moved = settings.widgets.AddWidget("weather");
    moved.x = 412.5f;
    moved.y = 96;
    moved.width = 480;
    moved.height = 360;
    settings.widgets.AddWidget("air");
    settings.widgets.AddWidget("system");
    settings.widgets.AddWidget("ultranews");
    settings.widgets.AddWidget("memory");
    DesktopWidget& indexes = settings.widgets.AddWidget("indexes");
    indexes.symbols = {"^GSPC", "^GDAXI"};
    indexes.display = "graphs";
    const std::string removed = settings.widgets.AddWidget("clock").id;
    settings.widgets.RemoveWidget(removed);

    DesktopSettings loaded;
    Check(loaded.FromJson(settings.ToJson()), "the settings read back");
    const WidgetSettings& w = loaded.widgets;
    Check(w.placeName == "Berlin, Land Berlin, Germany" && Near(w.latitude, 52.52437) && Near(w.longitude, 13.41053),
          "the place");
    Check(w.units == "imperial" && w.refreshMinutes == 45 && w.boardVisible && !w.weatherOnBar, "units, refresh, flags");
    Check(w.stocksSource == "finnhub" && w.stocksKeyStamp == 3, "the stocks source and the key's stamp");
    Check(loaded.ToJson().find("finnhubKey") == std::string::npos, "no key in the file");
    Check(w.board.size() == 8 && w.board[0].kind == "news" && w.board[0].feed == "https://feeds.example.org/rss" &&
                  w.board[1].symbols == std::vector<std::string>({"AAPL", "SAP.DE"}) && w.board[2].kind == "weather" &&
                  w.board[3].kind == "air" && w.board[4].kind == "system",
          "the cards, in order, air quality and the system monitor among them");
    Check(w.board.size() == 8 && w.board[5].kind == "ultranews" && w.board[5].feed.empty(),
          "ULTRA OS News from the store's server");
    Check(w.board.size() == 8 && w.board[6].kind == "memory", "and the memory card");
    Check(w.board.size() == 8 && w.board[7].kind == "indexes" && w.board[7].display == "graphs" &&
                  w.board[7].symbols == std::vector<std::string>({"^GSPC", "^GDAXI"}),
          "stock indexes, shown as graphs");
    Check(w.board.size() == 8 && w.board[1].display.empty(), "no choice of how for the other cards");
    Check(w.board.size() == 8 && !w.board[2].ownPlace && w.board[2].placeName.empty(),
          "a weather card is for the desktop's place");
    Check(w.board.size() == 8 && w.board[0].id != w.board[1].id && w.board[1].id != w.board[2].id &&
                  w.board[3].id != w.board[4].id,
          "the ids differ");
    Check(w.board.size() == 8 && w.board[2].IsPlaced() && Near(w.board[2].x, 412.5) && Near(w.board[2].y, 96) &&
                  Near(w.board[2].width, 480) && Near(w.board[2].height, 360),
          "a card's place and size");
    Check(w.board.size() == 8 && !w.board[0].IsPlaced() && w.board[0].width == 0 && w.board[0].height == 0,
          "a card in the rows at its standard size");

    DesktopSettings odd;
    Check(odd.FromJson(R"({"widgets":{"units":"kelvin","refreshMinutes":1,"latitude":123,"placeName":"X",
                           "board":[{"kind":"horoscope"},{"kind":"clock","id":"c1","x":-5,"y":10,"width":-2}]}})"),
          "odd widget settings read");
    Check(odd.widgets.units == "metric" && odd.widgets.refreshMinutes == 10, "unknown units and a too short refresh");
    DesktopSettings oddSource;
    Check(oddSource.FromJson(R"({"widgets":{"stocksSource":"bloomberg"}})") &&
                  oddSource.widgets.stocksSource == "yahoo",
          "an unknown stocks source: Yahoo");
    DesktopSettings oddDisplay;
    Check(oddDisplay.FromJson(R"({"widgets":{"board":[{"kind":"indexes","display":"candles"}]}})") &&
                  oddDisplay.widgets.board.size() == 1 && oddDisplay.widgets.board[0].display == "values",
          "an unknown way to show the indexes: values");

    DesktopSettings nature;
    nature.widgets.board.clear();
    Check(nature.widgets.AddWidget("commodities").display == "values" &&
                  nature.widgets.AddWidget("earth").display == "sea" && nature.widgets.AddWidget("co2").display == "history",
          "what the commodities, Earth and CO2 cards show at first");
    nature.widgets.board[0].symbols = {"GC=F", "BZ=F"};
    nature.widgets.board[0].display = "graphs";
    nature.widgets.board[1].display = "americas";
    nature.widgets.board[2].display = "recent";
    DesktopSettings again;
    Check(again.FromJson(nature.ToJson()) && again.widgets.board.size() == 3 &&
                  again.widgets.board[0].symbols == std::vector<std::string>({"GC=F", "BZ=F"}) &&
                  again.widgets.board[0].display == "graphs" && again.widgets.board[1].display == "americas" &&
                  again.widgets.board[2].kind == "co2" && again.widgets.board[2].display == "recent",
          "and what was chosen on them, across a save");
    Check(again.FromJson(R"({"widgets":{"board":[{"kind":"earth","display":"graphs"}]}})") &&
                  again.widgets.board.size() == 1 && again.widgets.board[0].display == "sea",
          "a way to show prices is no picture of the Earth");
    DesktopSettings news;
    news.widgets.board.clear();
    Check(news.widgets.AddWidget("news").display == "summary", "a news card shows headlines with their text at first");
    news.widgets.AddWidget("news").display = "full";
    news.widgets.AddWidget("news").display = "short";
    news.widgets.AddWidget("earth").display = "europe-globe";
    Check(again.FromJson(news.ToJson()) && again.widgets.board.size() == 4 && again.widgets.board[0].display == "summary" &&
                  again.widgets.board[1].display == "full" && again.widgets.board[2].display == "short" &&
                  again.widgets.board[3].display == "europe-globe",
          "how each shows them, and Europe as a globe, across a save");
    Check(again.FromJson(R"({"widgets":{"board":[{"kind":"news","feed":"https://a.example/rss"}]}})") &&
                  again.widgets.board.size() == 1 && again.widgets.board[0].display == "summary",
          "a news card saved before there was a choice: with their text");
    Check(!odd.widgets.HasPlace(), "a latitude out of range drops the place");
    Check(odd.widgets.board.size() == 1 && odd.widgets.board[0].id == "c1", "an unknown kind is left out");
    Check(odd.widgets.board.size() == 1 && !odd.widgets.board[0].IsPlaced() && odd.widgets.board[0].width == 0,
          "a place or size out of reason is dropped");
    DesktopSettings emptied;
    Check(emptied.FromJson(R"({"widgets":{"board":[]}})") && emptied.widgets.board.empty(), "an empty board stays empty");
}

// The first board on screens of several sizes, and what is on it.
void TestFirstBoard() {
    std::cout << "The first board\n";
    const auto count = [](const WidgetSettings& w, const std::string& kind) {
        return std::count_if(w.board.begin(), w.board.end(), [&](const DesktopWidget& c) { return c.kind == kind; });
    };
    struct Screen {
        const char* name;
        float width, height;   // the board below its bar
        size_t columns;
    };
    for (const Screen& screen : {Screen{"a full-HD screen", 1820, 1028, 5}, Screen{"a small laptop", 1266, 716, 3},
                                 Screen{"a 2560 x 1440 screen", 2460, 1388, 6}, Screen{"a phone", 400, 700, 1}}) {
        WidgetSettings w;
        w.LayOutFirstBoard(screen.width, screen.height);
        bool placed = !w.firstBoard, inside = true, apart = true, onGrid = true, reaches = false;
        std::set<float> columns;
        for (size_t i = 0; i < w.board.size(); ++i) {
            const DesktopWidget& c = w.board[i];
            placed = placed && c.IsPlaced() && c.height > 0;
            inside = inside && c.x + WidgetSettings::kCardWidth + WidgetSettings::kCardGrid <= std::max(screen.width, 368.0f);
            onGrid = onGrid && std::fmod(c.x, WidgetSettings::kCardGrid) == 0 && std::fmod(c.y, WidgetSettings::kCardGrid) == 0 &&
                     std::fmod(c.height, WidgetSettings::kCardGrid) == 0;
            columns.insert(c.x);
            if (c.kind == "news") {
                const float left = screen.height - c.y - c.height;   // under it: the padding, on the grid
                reaches = left >= WidgetSettings::kCardGrid && left < 2 * WidgetSettings::kCardGrid;
            }
            for (size_t j = 0; j < i; ++j) {
                const DesktopWidget& other = w.board[j];
                if (c.x != other.x) continue;
                apart = apart && (c.y >= other.y + other.height + WidgetSettings::kCardGrid ||
                                  other.y >= c.y + c.height + WidgetSettings::kCardGrid);
            }
        }
        const std::string on = std::string(screen.name) + ": ";
        Check(placed && onGrid, on + "every card has a place on the grid");
        Check(inside && apart, on + "inside the board, and none over another");
        Check(columns.size() == screen.columns, on + std::to_string(columns.size()) + " columns, all of them used");
        if (screen.columns > 1) Check(reaches, on + "the news reaches down to the bottom");
    }
    WidgetSettings hd;
    hd.LayOutFirstBoard(1820, 1028);
    float lowest = 0;
    for (const DesktopWidget& c : hd.board) lowest = std::max(lowest, c.y + c.height);
    Check(hd.board.size() == 10 && lowest <= 1028 - WidgetSettings::kCardGrid, "full HD: ten cards, nothing to scroll");
    const auto of = [&hd](const std::string& kind) {
        return *std::find_if(hd.board.begin(), hd.board.end(), [&](const DesktopWidget& c) { return c.kind == kind; });
    };
    Check(of("air").x == of("clock").x && of("earth").x == of("weather").x && of("stocks").x == of("co2").x &&
                  of("currencies").x == of("memory").x,
          "the air under the clock, the Earth under the weather, the shares under the CO2, the rates under the memory");
    Check(of("earth").display == "asia" && of("stocks").symbols.size() == 5 && of("news").display == "summary",
          "Asia on the Earth card, five shares, the news with its text");
    WidgetSettings large;
    large.LayOutFirstBoard(2460, 1388);
    Check(count(large, "indexes") == 1 && count(large, "commodities") == 1 && count(large, "system") == 1,
          "more room, more cards");

    DesktopSettings unseen, back;
    Check(back.FromJson(unseen.ToJson()) && back.widgets.firstBoard && !back.widgets.board[0].IsPlaced(),
          "a board nobody has opened stays the first one across a save");
    back.widgets.LayOutFirstBoard(1820, 1028);
    DesktopSettings seen;
    Check(seen.FromJson(back.ToJson()) && !seen.widgets.firstBoard && seen.widgets.board[0].IsPlaced(),
          "one that was opened does not");
    Check(seen.FromJson(R"({"widgets":{"board":[{"kind":"clock"}]}})") && !seen.widgets.firstBoard &&
                  seen.widgets.board.size() == 1 && seen.widgets.board[0].display == "classic",
          "nor does a board from before there was one: it stays as it is, its clock too");

    Check(FirstNewsSource("de", "de-AT").address == "https://rss.orf.at/news.xml" &&
                  FirstNewsSource("de", "de-DE").name == "tagesschau" && FirstNewsSource("pt-BR", "").address == FirstNewsSource("pt", "pt-BR").address,
          "the news of the reader's language and country");
    Check(FirstNewsSource("tlh", "de-DE").address == "https://feeds.bbci.co.uk/news/world/rss.xml" &&
                  FirstNewsSource("en", "de-DE").name == "The Local Germany",
          "a language without feeds: the BBC's; English in Germany: German news in English");
}

// Where a new card goes: into the room in sight, and only without any under the others.
void TestRoomForNewCard() {
    std::cout << "Room for a new card\n";
    using Rect = WidgetSettings::CardRect;
    constexpr float kWidth = WidgetSettings::kCardWidth, kGap = WidgetSettings::kCardGrid;
    const auto find = [](const std::vector<Rect>& taken, const std::string& kind, float width = 1100, float height = 1028) {
        return WidgetSettings::FindPlace(taken, kWidth, WidgetSettings::UsualHeight(kind),
                                         WidgetSettings::LeastHeight(kind), width, height);
    };
    const auto at = [](const Rect& r, float x, float y, float height) { return r.x == x && r.y == y && r.height == height; };
    const auto apart = [](const Rect& r, const std::vector<Rect>& taken) {
        return std::all_of(taken.begin(), taken.end(), [&](const Rect& t) {
            return r.x >= t.x + t.width + kGap || t.x >= r.x + r.width + kGap || r.y >= t.y + t.height + kGap ||
                   t.y >= r.y + r.height + kGap;
        });
    };
    // Three columns: x = 16, 368 and 720; cards in sight end at 1008.
    const std::vector<Rect> full = {{16, 16, kWidth, 992}, {368, 16, kWidth, 992}, {720, 16, kWidth, 992}};
    Check(at(find({}, "clock"), 16, 16, 320), "an empty board: the top left");
    Check(at(find({full[0], full[2]}, "earth"), 368, 16, 512), "a column that is free");
    Check(at(find({full[0], full[1], {720, 16, kWidth, 400}}, "radio"), 720, 432, 464), "the room under a short card");
    const std::vector<Rect> between = {full[0], full[1], {720, 16, kWidth, 304}, {720, 656, kWidth, 352}};
    Check(at(find(between, "news"), 720, 336, 304) && at(find(between, "commodities"), 720, 336, 304),
          "a list is made lower for a gap of 304 between two cards");
    Check(at(find(between, "clock"), 16, 1024, 320), "a clock is not: it goes under the others");
    Check(at(find({full[0], full[1], {720, 16, kWidth, 304}, {720, 640, kWidth, 368}}, "news"), 16, 1024, 480),
          "nor is a list to less than can be read in");
    const std::vector<Rect> lower = {full[0], {368, 16, kWidth, 608}, {720, 16, kWidth, 656}};
    Check(at(find(lower, "radio"), 368, 640, 368), "of several such places it gets the tallest");
    Check(at(find(lower, "memory"), 368, 640, 352), "a card that fits it keeps its height");
    Check(at(find(full, "radio"), 16, 1024, 464), "a full board: under the others");
    Check(at(find({{16, 16, kWidth, 600}}, "clock", 360, 700), 16, 640, 320), "a board narrower than a card: under the others");
    Check(apart(find({{10, 20, 500, 333}, {640, 7, kWidth, 450}}, "co2"), {{10, 20, 500, 333}, {640, 7, kWidth, 450}}),
          "cards that are off the grid keep their gap too");
    // A card taken off the first board leaves its place to the next of its kind.
    bool back = true;
    WidgetSettings board;
    board.LayOutFirstBoard(1820, 1028);
    for (const DesktopWidget& gone : board.board) {
        std::vector<Rect> taken;
        for (const DesktopWidget& w : board.board) {
            if (w.id != gone.id) taken.push_back({w.x, w.y, kWidth, w.height});
        }
        const Rect place = find(taken, gone.kind, 1820);
        back = back && apart(place, taken) && place.x == gone.x && place.y == gone.y;
    }
    Check(back, "the first board: each card taken off and added again is back in its place");
}

// A weather card for a place of its own, and the clock's designs, across a save.
void TestPlacesAndDesigns() {
    std::cout << "Weather cards for other places, the clock's designs\n";
    DesktopSettings settings, loaded;
    settings.widgets.board.clear();
    settings.widgets.AddWidget("weather");
    DesktopWidget& other = settings.widgets.AddWidget("weather");
    other.ownPlace = true;
    other.placeName = "Tokyo, Japan";
    other.latitude = 35.6895;
    other.longitude = 139.69171;
    settings.widgets.AddWidget("weather").ownPlace = true;   // its place is not chosen yet
    for (const char* design : {"classic", "station", "minimal", "roman", "digital", "rings"}) {
        settings.widgets.AddWidget("clock").display = design;
    }
    Check(loaded.FromJson(settings.ToJson()) && loaded.widgets.board.size() == 9, "read back");
    const std::vector<DesktopWidget>& board = loaded.widgets.board;
    Check(board.size() == 9 && !board[0].ownPlace && board[1].ownPlace && board[1].placeName == "Tokyo, Japan" &&
                  Near(board[1].latitude, 35.6895) && Near(board[1].longitude, 139.69171),
          "the place a card has of its own");
    Check(board.size() == 9 && board[2].ownPlace && board[2].placeName.empty(), "one still asking for its place");
    bool designs = board.size() == 9;
    for (size_t i = 3; designs && i < 9; ++i) designs = board[i].display == settings.widgets.board[i].display;
    Check(designs, "six designs of the clock");
    Check(loaded.FromJson(R"({"widgets":{"board":[
                  {"kind":"weather","ownPlace":true,"placeName":"X","latitude":95,"longitude":0},
                  {"kind":"clock","display":"sundial"}]}})") &&
                  loaded.widgets.board.size() == 2 && loaded.widgets.board[0].placeName.empty() &&
                  loaded.widgets.board[1].display == "classic",
          "a latitude out of range is no place, an unknown design the classic one");
}

// A radio card's station, the stations it lists and its volume, across a save.
void TestRadioCard() {
    std::cout << "The radio card's settings\n";
    DesktopSettings settings, loaded;
    settings.widgets.board.clear();
    settings.widgets.AddWidget("radio").country = "AT";
    DesktopWidget& played = settings.widgets.AddWidget("radio");
    played.station = "https://sender.example/live.mp3";
    played.stationName = "Radio \"Größe\"";
    played.stationId = "0000-1";
    played.search = "größe";
    played.volume = 0.35f;
    settings.widgets.AddWidget("radio").language = "pt-BR";
    settings.widgets.AddWidget("clock");
    const std::string json = settings.ToJson();
    Check(loaded.FromJson(json) && loaded.widgets.board.size() == 4, "read back");
    const std::vector<DesktopWidget>& board = loaded.widgets.board;
    if (board.size() != 4) return;
    Check(board[0].country == "AT" && board[0].station.empty() && Near(board[0].volume, 0.7), "a country's stations");
    Check(board[1].station == played.station && board[1].stationName == played.stationName &&
                  board[1].stationId == "0000-1" && board[1].search == "größe" && board[1].country.empty() &&
                  Near(board[1].volume, 0.35),
          "the station played last, what was looked for, how loud");
    Check(board[2].language == "pt-BR" && json.find("0.34") == std::string::npos, "a language's; the volume in hundredths");
    Check(loaded.FromJson(R"({"widgets":{"board":[{"kind":"radio","volume":7},{"kind":"radio","volume":0}]}})") &&
                  loaded.widgets.board.size() == 2 && Near(loaded.widgets.board[0].volume, 0.7) &&
                  loaded.widgets.board[1].volume == 0,
          "a volume out of range is the usual one, none is none");
}

// The Finnhub key in its vault, in a settings folder of the test's own.
void TestStocksKey() {
    std::cout << "The stocks key\n";
    namespace fs = std::filesystem;
    const fs::path folder = fs::temp_directory_path() / ("ud-widgets-key-" + std::to_string(std::rand()));
    fs::create_directories(folder);
    // The settings root on every platform (UltraCanvasSettingsFolderRoot):
    // %APPDATA% on Windows, $HOME/Library/... on macOS, $XDG_CONFIG_HOME elsewhere.
#ifdef _WIN32
    _wputenv_s(L"APPDATA", folder.c_str());
#else
    setenv("XDG_CONFIG_HOME", folder.c_str(), 1);
    setenv("HOME", folder.c_str(), 1);
#endif
    std::string key = "unchanged";
    Check(LoadStocksKey(key) && key.empty(), "no vault yet: no key, and no error");
    std::string error;
    if (!SaveStocksKey("fh-secret-123", &error)) {
        // A build whose UltraCrypt has no libsodium has no vault at all.
        std::cout << "  [skip] no vault in this build: " << error << "\n";
        fs::remove_all(folder);
        return;
    }
    Check(LoadStocksKey(key) && key == "fh-secret-123", "the key read back");
    bool plain = false;
    for (const auto& entry : fs::recursive_directory_iterator(folder)) {
        if (!entry.is_regular_file()) continue;
        std::ifstream in(entry.path(), std::ios::binary);
        const std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        if (bytes.find("fh-secret-123") != std::string::npos) plain = true;
    }
    Check(!plain, "the key is nowhere in plain text");
    Check(SaveStocksKey("") && LoadStocksKey(key) && key.empty(), "the key removed");
    fs::remove_all(folder);
}

} // namespace

// ===== A PICTURE OUT OF TILES =====

// Tiles that say where they are: red two steps a degree of latitude from 60
// south, green three steps two degrees of longitude from 60 east, counted on
// past 180. So the picture made of them can be asked whether each part of it
// lies where the picture says.
void TestEarthTiles() {
    std::cout << "A picture out of tiles\n";
    const EarthView& asia = *FindEarthView("asia");
    const EarthTiles card = EarthTilesOf(asia.area, asia.width);
    Check(card.zoom == 4 && card.column == 11 && card.across == 6 && card.row == 5 && card.down == 6,
          "the tiles of the card's picture");
    Check(EarthTilesOf(asia.area, asia.width * 2).zoom == 5 && EarthTilesOf(asia.area, 100).zoom == 3 &&
                  EarthTilesOf(asia.area, 100000).zoom == 5,
          "a larger picture is of smaller tiles, as far as there are any");
    Check(EarthTilesOf(EarthView::Area{}, 912).Count() == 0 && EarthTilesOf(asia.area, 0).Count() == 0,
          "no tiles of nothing");

    constexpr int kTile = UltraCanvas::WebMercator::kTileSize;
    for (const auto& [area, width, height] : {std::tuple{asia.area, 456, 415}, {asia.landscape, 1600, 900}}) {
        const EarthTiles where = EarthTilesOf(area, width);
        std::vector<std::string> tiles;
        for (int row = 0; row < where.down; ++row) {
            for (int column = 0; column < where.across; ++column) {
                std::vector<uint8_t> pixels;
                for (int y = 0; y < kTile; ++y) {
                    for (int x = 0; x < kTile; ++x) {
                        const auto at = UltraCanvas::WebMercator::FromWorld(
                                {(where.column + column) * kTile + x + 0.5, (where.row + row) * kTile + y + 0.5}, where.zoom);
                        const double east = at.longitude < 0 ? at.longitude + 360 : at.longitude;
                        pixels.push_back(static_cast<uint8_t>(std::lround(std::clamp((at.latitude + 60) * 2, 0.0, 255.0))));
                        pixels.push_back(static_cast<uint8_t>(std::lround(std::clamp((east - 60) * 1.5, 0.0, 255.0))));
                        pixels.push_back(90);
                    }
                }
                const auto file = PixelFX::FileIO::SaveToBuffer(
                        PixelFX::Conversion::FromMemory(pixels.data(), kTile, kTile, 3, PixelFX::BandFormat::FmtUChar),
                        ".jpg[Q=98,subsample-mode=off]");
                tiles.emplace_back(file.begin(), file.end());
            }
        }
        const std::string jpeg = EarthPictureOfTiles(where, tiles, area, width, height);
        std::vector<uint8_t> bytes(jpeg.begin(), jpeg.end());
        double offNorth = 0, offEast = 0;
        bool sized = false;
        if (jpeg.compare(0, 2, "\xFF\xD8") == 0) {
            const PixelFX::PFXImage picture = PixelFX::FileIO::LoadFromMemory(bytes);
            sized = picture.width() == width && picture.height() == height && picture.bands() == 3;
            const std::vector<uint8_t> pixels = PixelFX::Conversion::ToMemory(picture);
            // A block at a time: a JPEG's single pixels are a few steps off.
            constexpr int kBlock = 16;
            for (int top = 0; sized && top + kBlock <= height; top += kBlock) {
                for (int left = 0; left + kBlock <= width; left += kBlock) {
                    double red = 0, green = 0;
                    for (int y = top; y < top + kBlock; ++y) {
                        for (int x = left; x < left + kBlock; ++x) {
                            const uint8_t* pixel = &pixels[(static_cast<size_t>(y) * width + x) * 3];
                            red += pixel[0];
                            green += pixel[1];
                        }
                    }
                    const double north = area.north - (area.north - area.south) * (top + kBlock / 2.0) / height;
                    const double east = area.west + (area.east - area.west) * (left + kBlock / 2.0) / width;
                    offNorth = std::max(offNorth, std::fabs(red / (kBlock * kBlock) / 2 - 60 - north));
                    offEast = std::max(offEast, std::fabs(green / (kBlock * kBlock) / 1.5 + 60 - east));
                }
            }
        }
        std::cout << "  farthest off: " << offNorth << " degrees of latitude, " << offEast << " of longitude\n";
        Check(sized && offNorth < 1 && offEast < 1, "every part lies where the picture says");

        std::vector<std::string> broken = tiles;
        broken.back() = "<html>404</html>";
        Check(EarthPictureOfTiles(where, broken, area, width, height).empty(), "a tile that is no picture");
        broken.pop_back();
        Check(EarthPictureOfTiles(where, broken, area, width, height).empty(), "a tile that is missing");
    }
}

int main(int argc, char** argv) {
    if (argc > 1 && std::string(argv[1]) == "--check-sources") return CheckSources(argc > 2 ? argv[2] : "");
    UltraCanvas::UCImage::InitializeImageSubsysterm(argv[0]);
    TestWeather();
    TestAddresses();
    TestNews();
    TestNewsSources();
    TestUltraNews();
    TestStocks();
    TestIndexes();
    TestCommodities();
    TestCurrencies();
    TestEarth();
    TestEarthTiles();
    TestEarthArchive();
    TestLiveEarth();
    TestCo2();
    TestAirQuality();
    TestSystemReading();
    TestTraffic();
    TestSettings();
    TestFirstBoard();
    TestRoomForNewCard();
    TestPlacesAndDesigns();
    TestRadioCard();
    TestStocksKey();
    std::cout << (g_failures == 0 ? "All widget feed tests passed\n" : "Widget feed tests FAILED\n");
    return g_failures == 0 ? 0 : 1;
}
