// Apps/UltraDesktop/ui/UltraDesktopWidgetFeeds.cpp
// The widgets' data: parsers and fetches. See the header.
// Version: 0.16.0 - Asia and Australia as a map, put together from the tiles of JMA's (JmaMap); the disc of
//                  the same satellite is "asia-globe"
// Version: 0.15.0 - one moment's picture of the Earth in large (FetchLargeEarthPicture)
// Version: 0.14.1 - a news feed is asked for under UltraDesktop's own name, which publishers answer that refuse
//                  half a browser's; one that refuses it is not a wrong key
// Version: 0.14.0 - the daily rates of the European Central Bank and of other central banks; a
//                  cryptocurrency's change over the last 24 hours
// Version: 0.13.0 - a currency's day against the close in New York, and each past rate on the day it closed
// Version: 0.12.0 - Europe and Africa as a globe, from straight above it; a news feed's logo, found by
//                  UltraNet and kept in the cache folder
// Version: 0.11.0 - Asia and Australia is a globe: shown whole as a background, asked for in its one size
// Version: 0.10.0 - the Earth over Europe alone and over India and the Middle East, with coastlines;
//                  pictures as large as a screen, which take the services longer
// Version: 0.9.0 - the Earth's pictures over Europe and Africa (EUMETSAT) and Asia and Australia (JMA)
// Version: 0.8.0 - the CO2 level of every year since 1880
// Version: 0.7.0 - commodities, pictures of the Earth from NASA's GIBS, the CO2 level from NOAA
// Version: 0.6.1 - the day's change over one day when Yahoo has no close for it yet; futures
//                  against their settlement
// Version: 0.6.0 - stock indexes: the list the board offers, the closes' days, the month's change
// Version: 0.5.0 - ULTRA OS News: the pinned posts' covers fetched with the feed
// Version: 0.4.0 - ULTRA OS News: the store server's JSON (ParseUltraNews, FetchUltraNews)
// Version: 0.3.0 - air quality from Open-Meteo's air quality API
// Version: 0.2.0 - Finnhub beside Yahoo, each the other's fallback; FetchBody takes headers
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopWidgetFeeds.h"
#include "UltraDesktopEarthTiles.h"

#include "DataFormats/UltraCanvasJSON.h"
#include "HTMLReader/HTMLDocument.h"
#include "HTMLReader/HTMLParser.h"
#include "UltraCanvasDiskCache.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasTextUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#ifdef ULTRADESKTOP_HAVE_NET
#include "UltraNet/UltraNetCore.h"
#include "UltraNet/UltraNetCookieJar.h"   // SiteOf
#include "UltraNet/UltraNetHttp.h"
#include "UltraNet/UltraNetSiteIcon.h"
#endif

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <utility>

using namespace UltraCanvas;

namespace UltraDesktop {

namespace {

// A query parameter's value, percent-encoded (RFC 3986's unreserved set kept).
std::string EncodeQueryValue(const std::string& text) {
    static const char kHex[] = "0123456789ABCDEF";
    std::string out;
    for (unsigned char c : text) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
            out += static_cast<char>(c);
        } else {
            out += '%';
            out += kHex[c >> 4];
            out += kHex[c & 15];
        }
    }
    return out;
}

std::string Trimmed(const std::string& text) {
    size_t begin = 0, end = text.size();
    while (begin < end && std::isspace(static_cast<unsigned char>(text[begin]))) ++begin;
    while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1]))) --end;
    return text.substr(begin, end - begin);
}

// Cut at a word near `limit` bytes, never inside a UTF-8 sequence.
std::string Shortened(const std::string& text, size_t limit) {
    if (text.size() <= limit) return text;
    size_t cut = limit;
    while (cut > 0 && (static_cast<unsigned char>(text[cut]) & 0xC0) == 0x80) --cut;
    const size_t space = text.rfind(' ', cut);
    if (space != std::string::npos && space > limit / 2) cut = space;
    return Trimmed(text.substr(0, cut)) + "\xE2\x80\xA6";   // …
}

// A number in a JSON array at `index`, or `fallback`.
double NumberAt(const JSONValue& array, size_t index, double fallback = 0) {
    const JSONValue& v = array.At(index);
    return v.IsNumber() ? v.GetNumber(fallback) : fallback;
}

// ----- feeds: element names with or without their namespace prefix -----

// "dc:date" and "date" both answer "date"; tag names are lower-cased by the parser.
std::string LocalName(const std::string& tag) {
    const size_t colon = tag.find(':');
    return colon == std::string::npos ? tag : tag.substr(colon + 1);
}

HTML::Node* ChildNamed(HTML::Node& parent, const std::string& local) {
    for (const auto& child : parent.children) {
        if (child->IsElement() && LocalName(child->tag) == local) return child.get();
    }
    return nullptr;
}

std::string ChildText(HTML::Node& parent, const std::string& local) {
    HTML::Node* child = ChildNamed(parent, local);
    return child ? Trimmed(child->TextContent()) : std::string();
}

// RSS's <link>https://...</link>. The HTML parser knows <link> as an empty
// element, so the address lands as the text right after it rather than in
// it: take that. Atom's <link href="..." rel="alternate"/> carries it as an
// attribute; the alternate (or unnamed) one is the page.
std::string ItemLink(HTML::Node& item) {
    std::string fallback;
    for (size_t i = 0; i < item.children.size(); ++i) {
        HTML::Node& child = *item.children[i];
        if (!child.IsElement() || LocalName(child.tag) != "link") continue;
        const std::string href = Trimmed(child.GetAttribute("href"));
        if (!href.empty()) {
            const std::string rel = child.GetAttribute("rel");
            if (rel.empty() || rel == "alternate") return href;
            if (fallback.empty()) fallback = href;
            continue;
        }
        std::string text = Trimmed(child.TextContent());
        if (text.empty() && i + 1 < item.children.size() && item.children[i + 1]->IsText()) {
            text = Trimmed(item.children[i + 1]->text);
        }
        if (!text.empty()) return text;
    }
    if (!fallback.empty()) return fallback;
    // RSS 1.0 names the item's page in rdf:about; an RSS 2.0 guid may be one.
    const std::string about = item.GetAttribute("rdf:about");
    if (!about.empty()) return about;
    HTML::Node* guid = ChildNamed(item, "guid");
    if (guid && guid->GetAttribute("ispermalink") != "false") {
        const std::string text = Trimmed(guid->TextContent());
        if (text.rfind("http", 0) == 0) return text;
    }
    return {};
}

// A description holds HTML as text (escaped, or in CDATA): its words, on one line.
std::string SummaryText(const std::string& html) {
    return Shortened(Trimmed(HTML::ExtractPlainText(html)), 300);
}

} // namespace

// ===== THE WEATHER =====

std::string DescribePlace(const WeatherPlace& place) {
    std::string out = place.name;
    for (const std::string* part : {&place.region, &place.country}) {
        if (part->empty() || *part == place.name || (part == &place.country && *part == place.region)) continue;
        if (!out.empty()) out += ", ";
        out += *part;
    }
    return out;
}

bool IsWeatherUnits(const std::string& units) { return units == "metric" || units == "imperial"; }

std::string WeatherForecastUrl(double latitude, double longitude, const std::string& units, int days) {
    std::string url = "https://api.open-meteo.com/v1/forecast?latitude=" + FormatFixedClassic(latitude, 4) +
                      "&longitude=" + FormatFixedClassic(longitude, 4) +
                      "&current=temperature_2m,apparent_temperature,relative_humidity_2m,weather_code,"
                      "wind_speed_10m,is_day"
                      "&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max"
                      "&timezone=auto&forecast_days=" +
                      std::to_string(std::clamp(days, 1, 16));
    if (units == "imperial") url += "&temperature_unit=fahrenheit&wind_speed_unit=mph";
    return url;
}

std::string WeatherSearchUrl(const std::string& name, const std::string& language, int count) {
    std::string url = "https://geocoding-api.open-meteo.com/v1/search?name=" + EncodeQueryValue(Trimmed(name)) +
                      "&count=" + std::to_string(std::clamp(count, 1, 100)) + "&format=json";
    if (!language.empty()) url += "&language=" + EncodeQueryValue(language);
    return url;
}

WeatherReport ParseWeatherReport(const std::string& json) {
    WeatherReport report;
    JSONParseResult parsed;
    const JSONValue root = JSON::Parse(json, &parsed);
    if (!parsed.success || !root.IsObject()) {
        report.error = Tr("The weather service's answer could not be read");
        return report;
    }
    if (root.Get("error").GetBoolean(false)) {
        report.error = root.Get("reason").GetString(Tr("The weather service refused the request"));
        return report;
    }
    const JSONValue& current = root.Get("current");
    if (!current.IsObject() || !current.Get("temperature_2m").IsNumber()) {
        report.error = Tr("The weather service sent no reading");
        return report;
    }
    report.time = current.Get("time").GetString();
    report.temperature = current.Get("temperature_2m").GetNumber();
    report.feelsLike = current.Get("apparent_temperature").GetNumber(report.temperature);
    report.wind = current.Get("wind_speed_10m").GetNumber();
    report.humidity = static_cast<int>(current.Get("relative_humidity_2m").GetInteger(-1));
    report.code = static_cast<int>(current.Get("weather_code").GetInteger(-1));
    report.day = current.Get("is_day").GetInteger(1) != 0;
    const JSONValue& units = root.Get("current_units");
    report.temperatureUnit = units.Get("temperature_2m").GetString("\xC2\xB0" "C");
    report.windUnit = units.Get("wind_speed_10m").GetString("km/h");

    const JSONValue& daily = root.Get("daily");
    const JSONValue& dates = daily.Get("time");
    const JSONValue& codes = daily.Get("weather_code");
    const JSONValue& highs = daily.Get("temperature_2m_max");
    const JSONValue& lows = daily.Get("temperature_2m_min");
    const JSONValue& rain = daily.Get("precipitation_probability_max");
    for (size_t i = 0; i < dates.GetSize(); ++i) {
        if (!highs.At(i).IsNumber() || !lows.At(i).IsNumber()) continue;   // a day the model has no figures for
        WeatherDay day;
        day.date = dates.At(i).GetString();
        day.code = static_cast<int>(codes.At(i).GetInteger(-1));
        day.high = NumberAt(highs, i);
        day.low = NumberAt(lows, i);
        day.precipitationChance = rain.At(i).IsNumber() ? static_cast<int>(std::lround(NumberAt(rain, i))) : -1;
        report.days.push_back(std::move(day));
    }
    report.ok = true;
    return report;
}

std::vector<WeatherPlace> ParseWeatherPlaces(const std::string& json) {
    std::vector<WeatherPlace> places;
    JSONParseResult parsed;
    const JSONValue root = JSON::Parse(json, &parsed);
    if (!parsed.success) return places;
    const JSONValue& results = root.Get("results");
    for (const JSONValue& r : results.GetElements()) {
        if (!r.Get("latitude").IsNumber() || !r.Get("longitude").IsNumber()) continue;
        WeatherPlace place;
        place.name = r.Get("name").GetString();
        place.region = r.Get("admin1").GetString();
        place.country = r.Get("country").GetString(r.Get("country_code").GetString());
        place.latitude = r.Get("latitude").GetNumber();
        place.longitude = r.Get("longitude").GetNumber();
        if (!place.name.empty()) places.push_back(std::move(place));
    }
    return places;
}

std::string WeatherIconName(int code, bool day) {
    switch (code) {
        case 0: case 1: return day ? "clear-day" : "clear-night";
        case 2: return day ? "partly-cloudy-day" : "partly-cloudy-night";
        case 3: return "cloudy";
        case 45: case 48: return "fog";
        case 51: case 53: case 55: case 56: case 57: return "drizzle";
        case 61: case 63: case 65: case 66: case 67: case 80: case 81: case 82: return "rain";
        case 71: case 73: case 75: case 77: case 85: case 86: return "snow";
        case 95: case 96: case 99: return "thunderstorm";
        default: return "unknown";
    }
}

std::string WeatherWords(int code) {
    switch (code) {
        case 0: return Tr("Clear sky");
        case 1: return Tr("Mainly clear");
        case 2: return Tr("Partly cloudy");
        case 3: return Tr("Overcast");
        case 45: return Tr("Fog");
        case 48: return Tr("Freezing fog");
        case 51: return Tr("Light drizzle");
        case 53: return Tr("Drizzle");
        case 55: return Tr("Heavy drizzle");
        case 56: case 57: return Tr("Freezing drizzle");
        case 61: return Tr("Light rain");
        case 63: return Tr("Rain");
        case 65: return Tr("Heavy rain");
        case 66: case 67: return Tr("Freezing rain");
        case 71: return Tr("Light snow");
        case 73: return Tr("Snow");
        case 75: return Tr("Heavy snow");
        case 77: return Tr("Snow grains");
        case 80: return Tr("Light showers");
        case 81: return Tr("Showers");
        case 82: return Tr("Violent showers");
        case 85: case 86: return Tr("Snow showers");
        case 95: return Tr("Thunderstorm");
        case 96: case 99: return Tr("Thunderstorm with hail");
        default: return Tr("Unknown weather");
    }
}

std::string FormatTemperature(double value) {
    long rounded = std::lround(value);
    if (rounded == 0) rounded = 0;   // never "-0°"
    return std::to_string(rounded) + "\xC2\xB0";   // a whole number: no decimal separator to localise
}

// ===== NEWS =====

// ===== AIR QUALITY =====

namespace {
const char* const kPollenKinds[] = {"alder", "birch", "grass", "mugwort", "olive", "ragweed"};
}

std::string AirQualityUrl(double latitude, double longitude) {
    std::string url = "https://air-quality-api.open-meteo.com/v1/air-quality?latitude=" +
                      FormatFixedClassic(latitude, 4) + "&longitude=" + FormatFixedClassic(longitude, 4) +
                      "&current=european_aqi,us_aqi,pm2_5,pm10,ozone,nitrogen_dioxide,uv_index";
    for (const char* kind : kPollenKinds) url += std::string(",") + kind + "_pollen";
    return url + "&timezone=auto";
}

AirQualityReport ParseAirQuality(const std::string& json) {
    AirQualityReport report;
    JSONParseResult parsed;
    const JSONValue root = JSON::Parse(json, &parsed);
    if (!parsed.success || !root.IsObject()) {
        report.error = Tr("The air quality service's answer could not be read");
        return report;
    }
    if (root.Get("error").GetBoolean(false)) {
        report.error = root.Get("reason").GetString(Tr("The air quality service refused the request"));
        return report;
    }
    const JSONValue& current = root.Get("current");
    if (!current.IsObject()) {
        report.error = Tr("The air quality service sent no reading");
        return report;
    }
    auto number = [&current](const char* name) {
        const JSONValue& v = current.Get(name);
        return v.IsNumber() ? std::max(0.0, v.GetNumber()) : -1.0;
    };
    report.time = current.Get("time").GetString();
    const double european = number("european_aqi");
    const double us = number("us_aqi");
    report.europeanAqi = european < 0 ? -1 : static_cast<int>(std::lround(european));
    report.usAqi = us < 0 ? -1 : static_cast<int>(std::lround(us));
    report.pm25 = number("pm2_5");
    report.pm10 = number("pm10");
    report.ozone = number("ozone");
    report.nitrogenDioxide = number("nitrogen_dioxide");
    report.uvIndex = number("uv_index");
    for (const char* kind : kPollenKinds) {
        const double grains = number((std::string(kind) + "_pollen").c_str());
        if (grains >= 0) report.pollen.push_back({kind, grains});
    }
    if (report.europeanAqi < 0 && report.usAqi < 0 && report.pm25 < 0 && report.pm10 < 0) {
        report.error = Tr("The air quality service has no figures for this place");
        return report;
    }
    report.ok = true;
    return report;
}

std::string AirQualityScale(const std::string& units) { return units == "imperial" ? "us" : "european"; }

int AirQualityBand(const std::string& scale, int index) {
    if (index < 0) return -1;
    static const int european[] = {20, 40, 60, 80, 100};
    static const int us[] = {50, 100, 150, 200, 300};
    const int* limits = scale == "us" ? us : european;
    for (int band = 0; band < 5; ++band) {
        if (index <= limits[band]) return band;
    }
    return 5;
}

std::string AirQualityWords(const std::string& scale, int band) {
    if (scale == "us") {
        switch (band) {
            case 0: return Tr("Good");
            case 1: return TrC("air quality", "Moderate");
            case 2: return Tr("Unhealthy for sensitive groups");
            case 3: return Tr("Unhealthy");
            case 4: return Tr("Very unhealthy");
            case 5: return Tr("Hazardous");
            default: return std::string();
        }
    }
    switch (band) {
        case 0: return Tr("Good");
        case 1: return TrC("air quality", "Fair");
        case 2: return TrC("air quality", "Moderate");
        case 3: return TrC("air quality", "Poor");
        case 4: return TrC("air quality", "Very poor");
        case 5: return TrC("air quality", "Extremely poor");
        default: return std::string();
    }
}

int UvBand(double index) {
    if (index < 0) return -1;
    if (index < 3) return 0;
    if (index < 6) return 1;
    if (index < 8) return 2;
    if (index < 11) return 3;
    return 4;
}

std::string UvWords(int band) {
    switch (band) {
        case 0: return TrC("UV index", "Low");
        case 1: return TrC("UV index", "Moderate");
        case 2: return TrC("UV index", "High");
        case 3: return TrC("UV index", "Very high");
        case 4: return TrC("UV index", "Extreme");
        default: return std::string();
    }
}

int PollenBand(const std::string& kind, double grains) {
    if (grains < 1) return 0;
    const bool tree = kind == "alder" || kind == "birch" || kind == "olive";
    const double moderate = tree ? 30 : 10;
    const double high = tree ? 100 : 50;
    if (grains < moderate) return 1;
    if (grains < high) return 2;
    return 3;
}

std::string PollenWords(int band) {
    switch (band) {
        case 0: return TrC("pollen", "None");
        case 1: return TrC("pollen", "Low");
        case 2: return TrC("pollen", "Moderate");
        case 3: return TrC("pollen", "High");
        default: return std::string();
    }
}

std::string PollenName(const std::string& kind) {
    if (kind == "alder") return Tr("Alder");
    if (kind == "birch") return Tr("Birch");
    if (kind == "grass") return Tr("Grass");
    if (kind == "mugwort") return Tr("Mugwort");
    if (kind == "olive") return Tr("Olive");
    if (kind == "ragweed") return Tr("Ragweed");
    return kind;
}

NewsFeed ParseNewsFeed(const std::string& xml, size_t maxItems) {
    NewsFeed feed;
    HTML::Parser parser;
    // Feeds wrap titles and descriptions in CDATA, which HTML would drop.
    // Whitespace-only text stays out: the text node after RSS's <link> is
    // then the address itself.
    HTML::ParseOptions options;
    options.cdataAsText = true;
    HTML::Document document = parser.Parse(xml, options);
    if (!document.root) {
        feed.error = Tr("The news feed could not be read");
        return feed;
    }
    // The channel (RSS 2.0), the feed (Atom) or the RDF root (RSS 1.0) holds
    // the title; the items are its <item> or <entry> descendants.
    HTML::Node* channel = document.root->FindFirst("channel");
    if (!channel) channel = document.root->FindFirst("feed");
    if (channel) {
        feed.title = ChildText(*channel, "title");
        feed.link = ItemLink(*channel);
    }
    document.root->ForEachElement([&](HTML::Node& node) {
        if (feed.items.size() >= maxItems) return false;
        const std::string local = LocalName(node.tag);
        if (local != "item" && local != "entry") return true;
        NewsItem item;
        item.title = HTML::ExtractPlainText(ChildText(node, "title"));
        item.link = ItemLink(node);
        std::string summary = ChildText(node, "description");
        if (summary.empty()) summary = ChildText(node, "summary");
        if (summary.empty()) summary = ChildText(node, "content");
        item.summary = SummaryText(summary);
        item.published = ChildText(node, "pubdate");
        if (item.published.empty()) item.published = ChildText(node, "updated");
        if (item.published.empty()) item.published = ChildText(node, "published");
        if (item.published.empty()) item.published = ChildText(node, "date");   // dc:date
        if (!item.title.empty() || !item.link.empty()) feed.items.push_back(std::move(item));
        return true;
    });
    // RSS 1.0 keeps its <channel> beside the items rather than around them.
    if (feed.title.empty()) {
        if (HTML::Node* title = document.root->FindFirst("title")) feed.title = Trimmed(title->TextContent());
    }
    if (feed.items.empty() && feed.title.empty()) {
        feed.error = Tr("This is not a news feed");
        return feed;
    }
    feed.ok = true;
    return feed;
}

std::string NewsSiteHost(const std::string& feedLink, const std::string& feedAddress) {
    for (const std::string& address : {feedLink, feedAddress}) {
        const size_t scheme = address.find("://");
        if (scheme == std::string::npos) continue;
        std::string host = address.substr(scheme + 3, address.find_first_of("/?#", scheme + 3) - scheme - 3);
        host.erase(0, host.rfind('@') + 1);   // npos + 1 is 0
        host = ToLowerCase(host.substr(0, host.find(':')));
        if (host.find('.') != std::string::npos) return host;
    }
    return {};
}

// ===== ULTRA OS NEWS =====

NewsFeed ParseUltraNews(const std::string& json, size_t maxItems) {
    NewsFeed feed;
    JSONParseResult parsed;
    const JSONValue root = JSON::Parse(json, &parsed);
    const JSONValue& posts = root.Get("posts");
    if (!parsed.success || !root.IsObject() || !posts.IsArray()) {
        const std::string why = root.Get("error_description").GetString();
        feed.error = why.empty() ? Tr("The news could not be read") : why;
        return feed;
    }
    feed.title = root.Get("title").GetString();
    feed.link = root.Get("link").GetString();
    for (const JSONValue& post : posts.GetElements()) {
        if (feed.items.size() >= maxItems) break;
        NewsItem item;
        item.title = post.Get("title").GetString();
        if (item.title.empty()) continue;
        item.link = post.Get("link").GetString(post.Get("url").GetString());
        item.summary = post.Get("summary").GetString();
        item.published = post.Get("published").GetString();
        item.category = post.Get("category").GetString();
        item.categoryName = post.Get("category_name").GetString();
        item.pinned = post.Get("pinned").GetBoolean(false);
        const JSONValue& image = post.Get("image");
        if (image.IsObject()) item.image = image.Get("small").GetString(image.Get("thumb").GetString());
        feed.items.push_back(std::move(item));
    }
    feed.ok = true;
    return feed;
}

std::string NewsDay(const std::string& published) {
    // An ISO time starts with its day; anything else is shown as written.
    if (published.size() >= 10 && published[4] == '-' && published[7] == '-') return published.substr(0, 10);
    return published;
}

// ===== SHARE PRICES =====

namespace {

// "2026-12-04" for a moment in seconds since 1970, UTC.
std::string IsoDay(long long seconds) {
    using namespace std::chrono;
    const year_month_day day{floor<days>(sys_seconds{std::chrono::seconds{seconds}})};
    char text[32];
    std::snprintf(text, sizeof(text), "%04d-%02u-%02u", static_cast<int>(day.year()),
                  static_cast<unsigned>(day.month()), static_cast<unsigned>(day.day()));
    return text;
}

// The working day before an ISO day; "" for a text that is none.
std::string WorkingDayBefore(const std::string& isoDay) {
    using namespace std::chrono;
    if (isoDay.size() != 10) return {};
    sys_days day = year{std::atoi(isoDay.substr(0, 4).c_str())} /
                   month{static_cast<unsigned>(std::atoi(isoDay.substr(5, 2).c_str()))} /
                   std::chrono::day{static_cast<unsigned>(std::atoi(isoDay.substr(8, 2).c_str()))};
    do day -= days{1};
    while (weekday{day} == Saturday || weekday{day} == Sunday);
    return IsoDay(duration_cast<seconds>(day.time_since_epoch()).count());
}

// Yahoo's row of a day holds a currency's rate as the day began (its opening
// and its close are the same), which is the working day's before; only the
// newest row is the running price. So each rate goes to the day it closed,
// and the last close, which no row has, is the one Yahoo reckons its own
// change of the day against.
void DateCurrencyCloses(StockQuote& quote, const std::string& today) {
    std::vector<double> closes;
    std::vector<std::string> days;
    auto add = [&](const std::string& day, double rate) {
        if (day.empty() || rate <= 0) return;
        while (!days.empty() && days.back() >= day) {   // Saturday's row and Monday's: both Friday's close
            days.pop_back();
            closes.pop_back();
        }
        days.push_back(day);
        closes.push_back(rate);
    };
    for (size_t i = 0; i < quote.closes.size(); ++i) {
        if (quote.closeDays[i] < today) add(WorkingDayBefore(quote.closeDays[i]), quote.closes[i]);
    }
    add(WorkingDayBefore(today), quote.previousClose);
    add(today, quote.price);

    // For many smaller currencies some of the rows come from another source
    // that is about 3 % off (a Saudi riyal, held at 3.75 to the dollar, was
    // 3.64 for weeks): a day away from the middle of the days around it is
    // left out, and when what is left still has a step no currency makes in
    // a day, the past is not given at all. The last two are Yahoo's own.
    constexpr double kOffItsNeighbours = 0.02, kTooLargeAStep = 0.03;
    quote.closes.clear();
    quote.closeDays.clear();
    for (size_t i = 0; i < closes.size(); ++i) {
        const auto from = closes.begin() + static_cast<std::ptrdiff_t>(i < 2 ? 0 : i - 2);
        const auto to = closes.begin() + static_cast<std::ptrdiff_t>(std::min(i + 3, closes.size()));
        std::vector<double> around(from, to);
        std::sort(around.begin(), around.end());
        const size_t half = around.size() / 2;
        const double middle = around.size() % 2 ? around[half] : (around[half - 1] + around[half]) / 2;
        if (i + 2 < closes.size() && std::fabs(closes[i] / middle - 1) > kOffItsNeighbours) continue;
        quote.closes.push_back(closes[i]);
        quote.closeDays.push_back(days[i]);
    }
    for (size_t i = 1; i < quote.closes.size(); ++i) {
        if (std::fabs(quote.closes[i] / quote.closes[i - 1] - 1) <= kTooLargeAStep) continue;
        quote.closesDoubtful = true;
        quote.closes.clear();
        quote.closeDays.clear();
        break;
    }
}

} // namespace

double StockQuote::MonthPercent() const {
    if (closes.size() < 2 || closes.front() <= 0) return 0;
    return (price - closes.front()) / closes.front() * 100.0;
}

std::string StockChartUrl(const std::string& symbol) {
    return "https://query1.finance.yahoo.com/v8/finance/chart/" + EncodeQueryValue(symbol) +
           "?range=1mo&interval=1d";
}

StockQuote ParseStockChart(const std::string& json, const std::string& symbol) {
    StockQuote quote;
    quote.symbol = symbol;
    JSONParseResult parsed;
    const JSONValue root = JSON::Parse(json, &parsed);
    const JSONValue& chart = root.Get("chart");
    if (!parsed.success || !chart.IsObject()) {
        quote.error = Tr("The price service's answer could not be read");
        return quote;
    }
    const JSONValue& result = chart.Get("result").At(0);
    if (!result.IsObject()) {
        const std::string why = chart.Get("error").Get("description").GetString();
        quote.error = why.empty() ? Tr("No such symbol") : why;
        return quote;
    }
    const JSONValue& meta = result.Get("meta");
    quote.name = meta.Get("longName").GetString(meta.Get("shortName").GetString());
    quote.currency = meta.Get("currency").GetString();
    const JSONValue& closes = result.Get("indicators").Get("quote").At(0).Get("close");
    // Each close's moment (the exchange's opening), in the exchange's own time.
    const JSONValue& moments = result.Get("timestamp");
    const bool dated = moments.IsArray() && moments.GetSize() == closes.GetSize();
    const long long zone = static_cast<long long>(meta.Get("gmtoffset").GetNumber(0));
    for (size_t i = 0; i < closes.GetSize(); ++i) {
        const JSONValue& c = closes.At(i);
        if (!c.IsNumber()) continue;   // null on a day without trading
        const std::string day = dated ? IsoDay(static_cast<long long>(NumberAt(moments, i)) + zone) : std::string();
        // While an exchange is open its day may come twice, once as the day's
        // row and once as the live price: the later one is the day's, or the
        // day would be compared with itself.
        if (dated && !quote.closeDays.empty() && quote.closeDays.back() == day) {
            quote.closes.back() = c.GetNumber();
            continue;
        }
        quote.closes.push_back(c.GetNumber());
        if (dated) quote.closeDays.push_back(day);
    }
    quote.price = meta.Get("regularMarketPrice").GetNumber(quote.closes.empty() ? 0.0 : quote.closes.back());
    // Yahoo may leave the running day's close empty for hours after an
    // exchange has closed (Asia's, mostly). The price is that day's then:
    // without it the last close here is the day before's, and the change
    // would be reckoned over two days.
    if (!quote.closeDays.empty() && quote.price > 0 && meta.Get("regularMarketTime").IsNumber()) {
        const std::string day =
                IsoDay(static_cast<long long>(meta.Get("regularMarketTime").GetNumber(0)) + zone);
        if (day > quote.closeDays.back()) {
            quote.closes.push_back(quote.price);
            quote.closeDays.push_back(day);
        }
    }
    if (!quote.closeDays.empty()) quote.day = quote.closeDays.back();
    // The previous close: the close before the last one in the chart, which
    // is today's (or the last trading day's) - the meta's chartPreviousClose
    // is the close before the whole month.
    if (quote.closes.size() >= 2) quote.previousClose = quote.closes[quote.closes.size() - 2];
    else quote.previousClose = meta.Get("chartPreviousClose").GetNumber(meta.Get("previousClose").GetNumber(0));
    // A futures price is compared with the last settlement, which is not the
    // day's last trade the closes hold - and those are another contract's
    // after a change to the next one. Yahoo reckons that change itself.
    // So it does for a currency, against the close in New York, and for a
    // cryptocurrency, against its price a day earlier to the minute.
    const JSONValue& settled = meta.Get("regularMarketChangePercent");
    const std::string instrument = meta.Get("instrumentType").GetString();
    if ((instrument == "FUTURE" || instrument == "CURRENCY" || instrument == "CRYPTOCURRENCY") && settled.IsNumber() && settled.GetNumber(0) > -100) {
        quote.previousClose = quote.price / (1.0 + settled.GetNumber(0) / 100.0);
        if (instrument == "CURRENCY" && dated && !quote.closeDays.empty()) {
            DateCurrencyCloses(quote, quote.day);
        }
    }
    if (quote.price <= 0 && quote.closes.empty()) {
        quote.error = Tr("No price for this symbol");
        return quote;
    }
    if (quote.previousClose > 0) {
        quote.change = quote.price - quote.previousClose;
        quote.changePercent = quote.change / quote.previousClose * 100.0;
    }
    quote.ok = true;
    quote.source = "yahoo";
    return quote;
}

std::string FinnhubQuoteUrl(const std::string& symbol) {
    return "https://finnhub.io/api/v1/quote?symbol=" + EncodeQueryValue(symbol);
}

StockQuote ParseFinnhubQuote(const std::string& json, const std::string& symbol) {
    StockQuote quote;
    quote.symbol = symbol;
    quote.name = symbol;   // the quote carries no name
    JSONParseResult parsed;
    const JSONValue root = JSON::Parse(json, &parsed);
    if (!parsed.success || !root.IsObject()) {
        quote.error = Tr("The price service's answer could not be read");
        return quote;
    }
    const std::string why = root.Get("error").GetString();
    if (!why.empty()) {
        quote.error = why;
        return quote;
    }
    quote.price = root.Get("c").GetNumber(0);
    quote.previousClose = root.Get("pc").GetNumber(0);
    // An unknown symbol - or one the free plan does not cover - is all zeros.
    if (quote.price <= 0) {
        quote.error = Tr("No price for this symbol");
        return quote;
    }
    if (quote.previousClose > 0) {
        quote.change = quote.price - quote.previousClose;
        quote.changePercent = quote.change / quote.previousClose * 100.0;
    }
    quote.ok = true;
    quote.source = "finnhub";
    return quote;
}

std::vector<std::string> StockSourceOrder(const StockSourceOptions& options) {
    std::vector<std::string> order;
    const bool finnhub = !options.finnhubKey.empty();
    if (options.preferred == "finnhub" && finnhub) order.push_back("finnhub");
    order.push_back("yahoo");
    if (options.preferred != "finnhub" && finnhub) order.push_back("finnhub");
    return order;
}

std::vector<std::string> ParseStockSymbols(const std::string& text, size_t max) {
    std::vector<std::string> symbols;
    std::string current;
    auto flush = [&]() {
        std::string symbol = Trimmed(current);
        current.clear();
        if (symbol.empty() || symbols.size() >= max) return;
        for (char& c : symbol) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        if (std::find(symbols.begin(), symbols.end(), symbol) == symbols.end()) symbols.push_back(symbol);
    };
    for (char c : text) {
        if (c == ',' || c == ';' || std::isspace(static_cast<unsigned char>(c))) flush();
        else current += c;
    }
    flush();
    return symbols;
}

const std::vector<StockIndex>& StockIndexes() {
    using Region = StockIndex::Region;
    static const std::vector<StockIndex> indexes = {
            {"^GSPC", "S&P 500", Region::Americas},
            {"^DJI", "Dow Jones", Region::Americas},
            {"^IXIC", "Nasdaq Composite", Region::Americas},
            {"^NDX", "Nasdaq 100", Region::Americas},
            {"^RUT", "Russell 2000", Region::Americas},
            {"^GSPTSE", "S&P/TSX Composite", Region::Americas},
            {"^BVSP", "Bovespa", Region::Americas},
            {"^MXX", "S&P/BMV IPC", Region::Americas},
            {"^STOXX50E", "Euro Stoxx 50", Region::Europe},
            {"^GDAXI", "DAX", Region::Europe},
            {"^FTSE", "FTSE 100", Region::Europe},
            {"^FCHI", "CAC 40", Region::Europe},
            {"^SSMI", "SMI", Region::Europe},
            {"^AEX", "AEX", Region::Europe},
            {"^IBEX", "IBEX 35", Region::Europe},
            {"FTSEMIB.MI", "FTSE MIB", Region::Europe},
            {"^ATX", "ATX", Region::Europe},
            {"^OMX", "OMX Stockholm 30", Region::Europe},
            {"^N225", "Nikkei 225", Region::AsiaPacific},
            {"^HSI", "Hang Seng", Region::AsiaPacific},
            {"000001.SS", "SSE Composite", Region::AsiaPacific},
            {"^KS11", "KOSPI", Region::AsiaPacific},
            {"^TWII", "TAIEX", Region::AsiaPacific},
            {"^BSESN", "BSE Sensex", Region::AsiaPacific},
            {"^NSEI", "Nifty 50", Region::AsiaPacific},
            {"^STI", "Straits Times", Region::AsiaPacific},
            {"^AXJO", "S&P/ASX 200", Region::AsiaPacific},
    };
    return indexes;
}

const StockIndex* FindStockIndex(const std::string& symbol) {
    for (const StockIndex& index : StockIndexes()) {
        if (index.symbol == symbol) return &index;
    }
    return nullptr;
}

// ===== COMMODITIES =====

const std::vector<Commodity>& Commodities() {
    using Group = Commodity::Group;
    using Unit = Commodity::Unit;
    static const std::vector<Commodity> commodities = {
            {"GC=F", Group::Metals, Unit::TroyOunce},
            {"SI=F", Group::Metals, Unit::TroyOunce},
            {"PL=F", Group::Metals, Unit::TroyOunce},
            {"PA=F", Group::Metals, Unit::TroyOunce},
            {"HG=F", Group::Metals, Unit::Pound},
            {"ALI=F", Group::Metals, Unit::Tonne},
            {"CL=F", Group::Energy, Unit::Barrel},
            {"BZ=F", Group::Energy, Unit::Barrel},
            {"NG=F", Group::Energy, Unit::MillionBtu},
            {"ZW=F", Group::Crops, Unit::CentsPerBushel},
            {"ZC=F", Group::Crops, Unit::CentsPerBushel},
            {"ZS=F", Group::Crops, Unit::CentsPerBushel},
            {"KC=F", Group::Crops, Unit::CentsPerPound},
            {"SB=F", Group::Crops, Unit::CentsPerPound},
            {"CT=F", Group::Crops, Unit::CentsPerPound},
    };
    return commodities;
}

const Commodity* FindCommodity(const std::string& symbol) {
    for (const Commodity& commodity : Commodities()) {
        if (commodity.symbol == symbol) return &commodity;
    }
    return nullptr;
}

std::string CommodityName(const std::string& symbol) {
    if (symbol == "GC=F") return Tr("Gold");
    if (symbol == "SI=F") return Tr("Silver");
    if (symbol == "PL=F") return Tr("Platinum");
    if (symbol == "PA=F") return Tr("Palladium");
    if (symbol == "HG=F") return Tr("Copper");
    if (symbol == "ALI=F") return Tr("Aluminium");
    if (symbol == "CL=F") return Tr("Crude oil (WTI)");
    if (symbol == "BZ=F") return Tr("Crude oil (Brent)");
    if (symbol == "NG=F") return Tr("Natural gas");
    if (symbol == "ZW=F") return Tr("Wheat");
    if (symbol == "ZC=F") return Tr("Corn");
    if (symbol == "ZS=F") return Tr("Soybeans");
    if (symbol == "KC=F") return Tr("Coffee");
    if (symbol == "SB=F") return Tr("Sugar");
    if (symbol == "CT=F") return Tr("Cotton");
    return {};
}

std::string CommodityUnitWords(Commodity::Unit unit) {
    switch (unit) {
        case Commodity::Unit::TroyOunce: return Tr("US$ per troy ounce");
        case Commodity::Unit::Pound: return Tr("US$ per pound");
        case Commodity::Unit::Tonne: return Tr("US$ per tonne");
        case Commodity::Unit::Barrel: return Tr("US$ per barrel");
        case Commodity::Unit::MillionBtu: return Tr("US$ per million BTU");
        case Commodity::Unit::CentsPerBushel: return Tr("US cents per bushel");
        case Commodity::Unit::CentsPerPound: return Tr("US cents per pound");
    }
    return {};
}

// ===== THE EARTH =====

namespace {

constexpr long long kDaySeconds = 24 * 60 * 60;

// "2026-12-24T16:00:00Z" for a moment in seconds since 1970, UTC.
std::string IsoMoment(long long seconds) {
    const long long inDay = seconds - MomentSeconds(IsoDay(seconds));
    char text[32];
    std::snprintf(text, sizeof(text), "T%02d:%02d:%02dZ", static_cast<int>(inDay / 3600),
                  static_cast<int>(inDay / 60 % 60), static_cast<int>(inDay % 60));
    return IsoDay(seconds) + text;
}

} // namespace

long long MomentSeconds(const std::string& iso) {
    using namespace std::chrono;
    int y = 0, h = 0, min = 0, sec = 0;
    unsigned m = 0, d = 0;
    if (iso.size() == 10) {
        if (std::sscanf(iso.c_str(), "%4d-%2u-%2u", &y, &m, &d) != 3) return -1;
    } else if (iso.size() != 20 || iso.back() != 'Z' ||
               std::sscanf(iso.c_str(), "%4d-%2u-%2uT%2d:%2d:%2d", &y, &m, &d, &h, &min, &sec) != 6) {
        return -1;
    }
    const year_month_day date{year{y}, month{m}, day{d}};
    if (!date.ok()) return -1;
    return duration_cast<seconds>(sys_days{date}.time_since_epoch()).count() + h * 3600LL + min * 60LL + sec;
}

namespace {

const std::string kJmaHimawari = "https://www.data.jma.go.jp/mscweb/data/himawari/";
const std::string kJmaMapTiles = "https://www.jma.go.jp/bosai/himawari/data/satimg/";

// The spans of moments, a step apart, a service lists, in its order: GIBS as
// <Domain>2026-12-21/2026-12-24T15:30:00Z/PT10M,2026-12-24T15:50:00Z/...</Domain>,
// EUMETView as <Dimension name="time" ...>2024-09-23T00:00:00.000Z/...</Dimension>.
using MomentSpans = std::vector<std::pair<long long, long long>>;

MomentSpans ListedSpans(const std::string& xml, const std::string& element) {
    MomentSpans spans;
    auto moment = [](std::string text) {
        if (const size_t dot = text.find(".000Z"); dot != std::string::npos) text.replace(dot, 5, "Z");
        return MomentSeconds(text);
    };
    for (size_t at = 0; (at = xml.find("<" + element, at)) != std::string::npos;) {
        at += element.size() + 1;
        if (at < xml.size() && xml[at] != '>' && xml[at] != ' ') continue;   // <Domains>
        const size_t open = xml.find('>', at);
        const size_t end = xml.find("</" + element + ">", at);
        if (open == std::string::npos || end == std::string::npos || open > end) break;
        const std::string list = xml.substr(open + 1, end - open - 1) + ",";
        for (size_t from = 0, comma; (comma = list.find(',', from)) != std::string::npos; from = comma + 1) {
            const std::string span = Trimmed(list.substr(from, comma - from));
            const size_t slash = span.find('/');
            const long long first = moment(span.substr(0, slash));
            const long long last = slash == std::string::npos
                                           ? first
                                           : moment(span.substr(slash + 1, span.find('/', slash + 1) - slash - 1));
            if (first >= 0 && last >= first) spans.emplace_back(first, last);
        }
        at = end;
    }
    return spans;
}

// The moments on the page of JMA's pictures, each its own span:
// <option value=1740>17:50 UTC 24 December 2026</option>
MomentSpans ListedOptions(const std::string& page) {
    static const std::string kMonths = "JanFebMarAprMayJunJulAugSepOctNovDec";
    MomentSpans spans;
    for (size_t at = 0; (at = page.find("<option value=", at)) != std::string::npos; ++at) {
        const size_t open = page.find('>', at);
        if (open == std::string::npos) break;
        int hour = 0, minute = 0, day = 0, year = 0;
        char month[16] = {};
        if (std::sscanf(page.c_str() + open + 1, "%2d:%2d UTC %2d %15[A-Za-z] %4d", &hour, &minute, &day, month,
                        &year) != 5) {
            continue;
        }
        const size_t index = kMonths.find(std::string(month).substr(0, 3));
        if (index == std::string::npos || index % 3 != 0) continue;
        char text[32];
        std::snprintf(text, sizeof(text), "%04d-%02d-%02dT%02d:%02d:00Z", year, static_cast<int>(index / 3) + 1, day,
                      hour, minute);
        if (const long long moment = MomentSeconds(text); moment >= 0) spans.emplace_back(moment, moment);
    }
    return spans;
}

// The moments of JMA's map, each its own span:
// [{"basetime": "20261229040000", "validtime": "20261229040000"}, ...]
MomentSpans ListedBaseTimes(const std::string& json) {
    MomentSpans spans;
    JSONParseResult result;
    const JSONValue list = JSON::Parse(json, &result);
    if (!result.success || !list.IsArray()) return spans;
    for (size_t i = 0; i < list.GetSize(); ++i) {
        const std::string text = list[i].Get("basetime").GetString();
        if (text.size() != 14) continue;
        const long long moment =
                MomentSeconds(text.substr(0, 4) + "-" + text.substr(4, 2) + "-" + text.substr(6, 2) + "T" +
                              text.substr(8, 2) + ":" + text.substr(10, 2) + ":" + text.substr(12, 2) + "Z");
        if (moment >= 0) spans.emplace_back(moment, moment);
    }
    return spans;
}

} // namespace

const std::vector<EarthView>& EarthViews() {
    static const std::vector<EarthView> views = {
            // The sea's surface against the usual for the day of the year: El
            // Nino is the warm band along the equator west of South America.
            {"sea", "BlueMarble_ShadedRelief,GHRSST_L4_MUR_Sea_Surface_Temperature_Anomalies,Coastlines_15m",
             "GHRSST_L4_MUR_Sea_Surface_Temperature_Anomalies", "1km"},
            // Rain and snow of a day, seen by the GPM satellites, which reach
            // the oceans no weather radar does.
            {"rain", "BlueMarble_NextGeneration,IMERG_Precipitation_Rate,Coastlines_15m", "IMERG_Precipitation_Rate",
             "2km"},
            {.id = "earth",
             .layers = "VIIRS_NOAA20_CorrectedReflectance_TrueColor",
             .timeLayer = "VIIRS_NOAA20_CorrectedReflectance_TrueColor",
             .tileSet = "250m",
             .fillsDuringDay = true},
            // The weather satellite over the equator at 75 degrees west.
            {.id = "americas",
             .layers = "GOES-East_ABI_GeoColor",
             .timeLayer = "GOES-East_ABI_GeoColor",
             .tileSet = "1km",
             .area = {-145, -60, -5, 60},
             .width = 896,
             .height = 768,
             .everyMinutes = 10,
             .landscape = {-151, -28.5, 1, 57}},
            // Meteosat, at 0 degrees; the lights of the cities show at night.
            {.id = "europe",
             .layers = "mtg_fd:rgb_geocolour",
             .timeLayer = "mtg_fd/rgb_geocolour",
             .area = {-52, -38, 62, 70},
             .width = 912,
             .height = 864,
             .everyMinutes = 10,
             .service = EarthView::Service::Eumetsat,
             .landscape = {-68, -16.75, 72, 62},
             .product = "Geo Colour"},
            // The same as the satellite sees it, straight below it: the whole
            // disc, in metres from its middle, with a little space around it.
            {.id = "europe-globe",
             .layers = "mtg_fd:rgb_geocolour",
             .timeLayer = "mtg_fd/rgb_geocolour",
             .area = {-6600000, -6600000, 6600000, 6600000},
             .width = 864,
             .height = 864,
             .everyMinutes = 10,
             .service = EarthView::Service::Eumetsat,
             .srs = "AUTO:42003,9001,0,0",
             .product = "Geo Colour",
             .globe = true},
            // The same satellite over Europe alone. In winter clouds hide most
            // of the land, so the coastlines are drawn over them; in degrees
            // the north would be twice as wide as it is, hence Europe's own
            // equal-area map, in metres.
            {.id = "europe-closeup",
             .layers = "mtg_fd:rgb_geocolour,backgrounds:ne_10m_coastline",
             .timeLayer = "mtg_fd/rgb_geocolour",
             .area = {1400000, 1000000, 6600000, 5457000},
             .width = 1008,
             .height = 864,
             .everyMinutes = 10,
             .service = EarthView::Service::Eumetsat,
             .srs = "EPSG:3035",
             .landscape = {-100000, 1200000, 7200000, 5306250},
             .product = "Geo Colour"},
            // The Meteosat over the Indian Ocean, at 45.5 degrees east: nothing
            // at night. From Turkey to Burma all is lit from 6 to 9 o'clock UTC.
            {.id = "india",
             .layers = "msg_iodc:rgb_naturalenhncd,backgrounds:ne_10m_coastline",
             .timeLayer = "msg_iodc/rgb_naturalenhncd",
             .area = {25, -10, 110, 55},
             .width = 1008,
             .height = 772,
             .everyMinutes = 15,
             .service = EarthView::Service::Eumetsat,
             .daylightFrom = 6 * 60,
             .daylightUntil = 9 * 60,
             .landscape = {14, -8, 110, 46},
             .product = "Natural Colour Enhanced"},
            // Himawari's pictures as a map, by the hours in which the least of it
            // lies in the night: noon is at 2:40 UTC in its middle. The last one
            // stays until the next morning.
            {.id = "asia",
             .layers = "REP/ETC",
             .area = {72, -48, 184, 54},
             .width = 912,
             .height = 831,
             .everyMinutes = 10,
             .service = EarthView::Service::JmaMap,
             .daylightFrom = 1 * 60,
             .daylightUntil = 4 * 60,
             .landscape = {67, -42, 216.3333, 42}},
            // The whole disc from 140.7 degrees east, in the colours an eye
            // would see, so nothing at night. East Asia and Australia are
            // both lit from 0 to 6 o'clock UTC.
            {.id = "asia-globe",
             .layers = "trm",
             .width = 601,
             .height = 601,
             .everyMinutes = 10,
             .service = EarthView::Service::Jma,
             .daylightUntil = 6 * 60,
             .globe = true},
    };
    return views;
}

const EarthView* FindEarthView(const std::string& id) {
    for (const EarthView& view : EarthViews()) {
        if (view.id == id) return &view;
    }
    return nullptr;
}

std::string EarthViewName(const std::string& id) {
    if (id == "sea") return Tr("Sea temperature against normal");
    if (id == "rain") return Tr("Rain and snow");
    if (id == "earth") return Tr("The whole Earth");
    if (id == "americas") return Tr("The Americas");
    if (id == "europe") return Tr("Europe and Africa");
    if (id == "europe-globe") return Tr("Europe and Africa as a globe");
    if (id == "europe-closeup") return Tr("Europe");
    if (id == "india") return Tr("India and the Middle East");
    if (id == "asia") return Tr("Asia and Australia");
    if (id == "asia-globe") return Tr("Asia and Australia as a globe");
    return {};
}

std::string EarthServiceName(EarthView::Service service) {
    switch (service) {
        case EarthView::Service::Eumetsat: return "EUMETSAT";
        // The three names JMA asks for with its true colour pictures.
        case EarthView::Service::Jma:
        case EarthView::Service::JmaMap: return "JMA, NOAA/NESDIS, CSU/CIRA";
        case EarthView::Service::Nasa: break;
    }
    return "NASA";
}

std::string EarthServiceCredit(const EarthView& view, const std::string& time) {
    // Names and wordings the services ask for, the same in every language.
    switch (view.service) {
        case EarthView::Service::Eumetsat:
            return "EUMETSAT Meteosat product " + time.substr(0, 4) + " (" + view.product + ", EUMETView), CC BY 4.0";
        case EarthView::Service::Jma:
        case EarthView::Service::JmaMap:
            return (view.service == EarthView::Service::Jma
                            ? "Source: Meteorological Satellite Center of JMA website (" + kJmaHimawari + ")."
                            : "Source: Japan Meteorological Agency website (https://www.jma.go.jp/bosai/map.html"
                              "#contents=himawari), put together from its map tiles by UltraDesktop.") +
                   " The imagery was developed on the basis of collaboration between the JMA Meteorological "
                   "Satellite Center and the NOAA/NESDIS/STAR GOES-R Algorithm Working Group imagery team.";
        case EarthView::Service::Nasa: break;
    }
    return "NASA Global Imagery Browse Services (GIBS), Earth Science Data and Information System (ESDIS)";
}

std::string EarthTimesUrl(const EarthView& view, const std::string& today) {
    if (view.service == EarthView::Service::Eumetsat) {
        return "https://view.eumetsat.int/geoserver/" + view.timeLayer +
               "/ows?service=WMS&version=1.3.0&request=GetCapabilities";
    }
    if (view.service == EarthView::Service::Jma) return kJmaHimawari + "sat_img.php?area=fd_";
    if (view.service == EarthView::Service::JmaMap) return kJmaMapTiles + "targetTimes_fd.json";
    // Back far enough for a layer that has fallen behind by a few days.
    const long long now = MomentSeconds(today);
    return "https://gibs.earthdata.nasa.gov/wmts/epsg4326/best/1.0.0/" + view.timeLayer + "/default/" + view.tileSet +
           "/all/" + IsoDay(now - 7 * kDaySeconds) + "--" + IsoDay(now + kDaySeconds) + ".xml";
}

std::vector<std::string> ParseEarthTimes(const std::string& xml, const EarthView& view, size_t count) {
    MomentSpans spans = view.service == EarthView::Service::Jma        ? ListedOptions(xml)
                        : view.service == EarthView::Service::JmaMap   ? ListedBaseTimes(xml)
                        : view.service == EarthView::Service::Eumetsat ? ListedSpans(xml, "Dimension")
                                                                       : ListedSpans(xml, "Domain");
    const auto byDaylight = [&view](long long moment) {
        const int minute = static_cast<int>(moment % kDaySeconds / 60);
        return view.daylightUntil <= view.daylightFrom ||
               (minute >= view.daylightFrom && minute <= view.daylightUntil);
    };
    std::sort(spans.begin(), spans.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
    const long long step = view.everyMinutes > 0 ? view.everyMinutes * 60LL : kDaySeconds;
    std::vector<std::string> times;
    bool newest = true;
    for (const auto& [first, last] : spans) {
        for (long long moment = last; moment >= first && times.size() < count; moment -= step) {
            if (newest && view.fillsDuringDay) {
                newest = false;
                continue;
            }
            newest = false;
            if (!byDaylight(moment)) continue;
            times.push_back(view.everyMinutes > 0 ? IsoMoment(moment) : IsoDay(moment));
        }
    }
    return times;
}

std::string EarthPictureUrl(const EarthView& view, const std::string& time, int scale) {
    return EarthPictureUrl(view, time, EarthFormat{false, view.width * scale, view.height * scale});
}

std::string EarthPictureUrl(const EarthView& view, const std::string& time, const EarthFormat& format) {
    if (view.service == EarthView::Service::Jma) {
        // A file is named by the time its scan began, ten minutes before the
        // one it is listed at, and is replaced a day later.
        const std::string began = IsoMoment(MomentSeconds(time) - view.everyMinutes * 60LL);
        return kJmaHimawari + "img/fd_/fd__" + view.layers + "_" + began.substr(11, 2) + began.substr(14, 2) + ".jpg";
    }
    if (view.service == EarthView::Service::JmaMap) return {};
    auto edge = [](double value) { return FormatFixedClassic(value, 4); };
    const EarthView::Area& area = format.landscape && !view.landscape.Empty() ? view.landscape : view.area;
    const std::string server = view.service == EarthView::Service::Eumetsat
                                       ? "https://view.eumetsat.int/geoserver/ows"
                                       : "https://gibs.earthdata.nasa.gov/wms/epsg4326/best/wms.cgi";
    return server + "?SERVICE=WMS&REQUEST=GetMap&VERSION=1.1.1"
           "&LAYERS=" + view.layers + "&STYLES=&SRS=" + view.srs + "&BBOX=" + edge(area.west) + "," + edge(area.south) +
           "," + edge(area.east) + "," + edge(area.north) +
           "&WIDTH=" + std::to_string(format.width > 0 ? format.width : view.width) +
           "&HEIGHT=" + std::to_string(format.height > 0 ? format.height : view.height) +
           "&FORMAT=image/jpeg&BGCOLOR=0x000000&TIME=" + time;
}

std::string EarthTileUrl(const EarthView& view, const std::string& time, int zoom, int column, int row) {
    const long long moment = MomentSeconds(time);
    if (view.service != EarthView::Service::JmaMap || moment < 0) return {};
    std::string stamp;
    for (const char c : IsoMoment(moment)) {
        if (c >= '0' && c <= '9') stamp += c;
    }
    const int round = 1 << zoom;
    return kJmaMapTiles + stamp + "/fd/" + stamp + "/" + view.layers + "/" + std::to_string(zoom) + "/" +
           std::to_string((column % round + round) % round) + "/" + std::to_string(row) + ".jpg";
}

std::string EarthWallpaperFit(const EarthView& view, const std::string& fit) {
    return view.globe ? "whole" : fit;
}

EarthFormat WallpaperEarthFormat(const EarthView& view, const std::string& chosenFit, int screenWidth,
                                 int screenHeight, bool highResolution) {
    const std::string fit = EarthWallpaperFit(view, chosenFit);
    EarthFormat format;
    if (view.service == EarthView::Service::Jma) {   // one size, whatever is asked
        format.width = view.width;
        format.height = view.height;
        return format;
    }
    const double across = std::max(screenWidth, 1);
    const double down = std::max(screenHeight, 1);
    // An upright screen shows more of the view's own, squarer picture.
    format.landscape = fit == "fill" && !view.landscape.Empty() && across > down;
    const double shape = format.landscape ? 16.0 / 9.0 : static_cast<double>(view.width) / view.height;
    // The whole picture fits into the screen; else it covers the screen.
    double width = fit == "whole" ? std::min(across, down * shape) : std::max(across, down * shape);
    width = std::min(width, std::sqrt(kWallpaperEarthPixels * shape));
    if (!highResolution) width /= 2;
    format.width = std::max(1, static_cast<int>(std::lround(width)));
    format.height = std::max(1, static_cast<int>(std::lround(width / shape)));
    return format;
}

// ===== CARBON DIOXIDE =====

const std::vector<double>& Co2History() {
    // Years that are over do not change any more, so they need no download.
    //   1880-1958  M. Meinshausen et al., Historical greenhouse gas
    //              concentrations for climate modelling (CMIP6), Geosci. Model
    //              Dev. 10, 2057-2116, 2017, doi:10.5194/gmd-10-2057-2017
    //              (CC BY 3.0): the worldwide yearly mean.
    //   1959-1978  NOAA GML, co2_annmean_mlo.txt
    //   1979-2025  NOAA GML, co2_annmean_gl.txt, of 16 December 2026
    // Where the first runs on beside NOAA's worldwide means (1979 to 2014) the
    // two agree within 0.4 ppm.
    static const std::vector<double> levels = {
            // Air in ice cores.
            289.5, 289.7, 290.0, 290.3, 290.5, 290.8, 291.1, 291.4, 291.8, 292.1,   // 1880
            292.5, 292.8, 293.2, 293.5, 293.8, 294.1, 294.4, 294.6, 295.0, 295.3,   // 1890
            295.7, 296.0, 296.3, 296.7, 297.0, 297.3, 297.7, 298.1, 298.5, 298.9,   // 1900
            299.4, 299.8, 300.4, 300.9, 301.4, 301.9, 302.5, 303.0, 303.4, 303.8,   // 1910
            304.2, 304.6, 304.9, 305.3, 305.6, 305.8, 306.0, 306.2, 306.3, 306.5,   // 1920
            306.6, 306.8, 307.1, 307.4, 307.8, 308.2, 309.0, 309.8, 310.3, 310.9,   // 1930
            311.4, 311.8, 312.2, 312.4, 312.4, 312.4, 312.4, 312.5, 312.5, 312.6,   // 1940
            312.8, 313.0, 313.3, 313.7, 314.1, 314.4, 314.7, 315.0, 315.3,   // 1950
            // Mauna Loa.
            315.98,   // 1959
            316.91, 317.64, 318.45, 318.99, 319.62, 320.04, 321.37, 322.18, 323.05, 324.62,   // 1960
            325.68, 326.32, 327.46, 329.68, 330.19, 331.13, 332.03, 333.84, 335.41,   // 1970
            // Worldwide.
            336.86,   // 1979
            338.91, 340.11, 340.85, 342.53, 344.07, 345.54, 346.97, 348.68, 351.16, 352.79,   // 1980
            354.06, 355.40, 356.09, 356.83, 358.33, 360.18, 361.93, 363.04, 365.70, 367.79,   // 1990
            368.96, 370.57, 372.58, 375.14, 376.94, 378.98, 381.15, 382.90, 385.02, 386.50,   // 2000
            388.75, 390.62, 392.65, 395.40, 397.34, 399.65, 403.07, 405.22, 407.61, 410.08,   // 2010
            412.44, 414.70, 417.08, 419.35, 422.79, 425.63,   // 2020
    };
    return levels;
}

Co2Report ParseCo2(const std::string& text) {
    struct Row {
        long long moment;
        double level;
        double trend;
    };
    std::vector<Row> rows;
    for (size_t from = 0; from < text.size();) {
        const size_t end = std::min(text.find('\n', from), text.size());
        const char* at = text.data() + from;
        const char* last = text.data() + end;
        from = end + 1;
        double fields[5];
        size_t count = 0;
        while (count < 5) {
            while (at < last && std::isspace(static_cast<unsigned char>(*at))) ++at;
            const char* after = at < last ? ParseFloatClassic(at, last, fields[count]) : at;
            if (after == at) break;
            at = after;
            ++count;
        }
        // A comment, a line cut short, or a day without a figure (-999.99).
        if (count < 5 || fields[3] <= 0 || fields[4] <= 0) continue;
        char day[32];
        std::snprintf(day, sizeof(day), "%04d-%02d-%02d", static_cast<int>(fields[0]), static_cast<int>(fields[1]),
                      static_cast<int>(fields[2]));
        const long long moment = MomentSeconds(day);
        if (moment >= 0) rows.push_back({moment, fields[3], fields[4]});
    }
    Co2Report report;
    if (rows.empty()) {
        report.error = Tr("The service's answer could not be read");
        return report;
    }
    std::sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) { return a.moment < b.moment; });
    report.day = IsoDay(rows.back().moment);
    report.level = rows.back().level;
    // The same day so many years earlier; the last one before it within a week
    // when that day has no row (the 29th of February).
    auto yearsBefore = [&](int years) {
        using namespace std::chrono;
        const year_month_day then{year_month_day{floor<days>(sys_seconds{seconds{rows.back().moment}})} -
                                  std::chrono::years{years}};
        const long long wanted =
                duration_cast<seconds>(sys_days{then.year() / then.month() / 1}.time_since_epoch()).count() +
                (static_cast<long long>(static_cast<unsigned>(then.day())) - 1) * kDaySeconds;
        const auto after = std::upper_bound(rows.begin(), rows.end(), wanted,
                                            [](long long moment, const Row& row) { return moment < row.moment; });
        if (after == rows.begin() || wanted - std::prev(after)->moment > 7 * kDaySeconds) return 0.0;
        return std::prev(after)->level;
    };
    report.yearBefore = yearsBefore(1);
    report.decadeBefore = yearsBefore(10);
    for (size_t i = (rows.size() - 1) % 7; i < rows.size(); i += 7) {
        report.days.push_back(IsoDay(rows[i].moment));
        report.levels.push_back(rows[i].level);
        report.trend.push_back(rows[i].trend);
    }
    report.yearLevels = Co2History();
    for (size_t i = 0; i < report.yearLevels.size(); ++i) report.years.push_back(kCo2FirstYear + static_cast<int>(i));
    for (size_t i = 0; i < rows.size();) {
        const std::string first = IsoDay(rows[i].moment);
        double sum = 0;
        size_t count = 0;
        for (; i < rows.size() && IsoDay(rows[i].moment).compare(0, 4, first, 0, 4) == 0; ++i, ++count) {
            sum += rows[i].trend;
        }
        // A year the file begins in the middle of has no mean.
        const int year = std::atoi(first.c_str());
        if (year <= report.years.back() || first.compare(5, 2, "01") != 0) continue;
        report.years.push_back(year);
        report.yearLevels.push_back(sum / static_cast<double>(count));
    }
    report.ok = true;
    return report;
}

// ===== OFFICIAL EXCHANGE RATES =====

bool OfficialRates::Covers(const std::string& code) const {
    return ok && !days.empty() && days.rbegin()->second.count(code) > 0;
}

OfficialRates ParseEcbRates(const std::string& xml) {
    // <Cube><Cube time="2026-12-24"><Cube currency="USD" rate="1.0703"/>...</Cube>...
    // A day's element comes before its rates; attributes in either quotes.
    auto attribute = [](const std::string& tag, const std::string& name) {
        const size_t at = tag.find(" " + name + "=");
        if (at == std::string::npos) return std::string();
        const size_t from = at + name.size() + 2;
        const size_t end = from < tag.size() ? tag.find(tag[from], from + 1) : std::string::npos;
        return end == std::string::npos ? std::string() : tag.substr(from + 1, end - from - 1);
    };
    OfficialRates rates;
    rates.source = "ecb";
    std::string day;
    for (size_t at = xml.find("<Cube"); at != std::string::npos; at = xml.find("<Cube", at + 1)) {
        const size_t end = xml.find('>', at);
        if (end == std::string::npos) break;
        const std::string tag = xml.substr(at, end - at);
        if (const std::string time = attribute(tag, "time"); !time.empty()) {
            day = MomentSeconds(time) >= 0 ? time.substr(0, 10) : std::string();
        }
        const std::string code = attribute(tag, "currency"), figure = attribute(tag, "rate");
        double rate = 0;
        const char* last = figure.data() + figure.size();
        if (day.empty() || code.size() != 3 || figure.empty() ||
            ParseFloatClassic(figure.data(), last, rate) != last || !(rate > 0)) {   // "N/A": not set that day
            continue;
        }
        rates.days[day][code] = rate;
        rates.days[day]["EUR"] = 1;
    }
    rates.ok = !rates.days.empty();
    if (!rates.ok) rates.error = Tr("The service's answer could not be read");
    return rates;
}

std::string BankRatesUrl(const std::string& code, const std::string& today) {
    // A month and some days.
    return "https://api.frankfurter.dev/v2/rates?base=USD&quotes=" + EncodeQueryValue(code) +
           "&from=" + IsoDay(MomentSeconds(today) - 35 * kDaySeconds);
}

OfficialRates ParseBankRates(const std::string& json) {
    OfficialRates rates;
    rates.source = "frankfurter";
    // [{"date":"2026-12-24","base":"USD","quote":"SAR","rate":3.75}, ...]
    const JSONValue root = JSON::Parse(json);
    for (const JSONValue& row : root.GetElements()) {
        const std::string day = row.Get("date").GetString(), code = row.Get("quote").GetString();
        const double rate = row.Get("rate").GetNumber(0);
        const long long moment = day.size() == 10 ? MomentSeconds(day) : -1;
        if (moment < 0 || code.empty() || rate <= 0 || row.Get("base").GetString() != "USD") continue;
        using namespace std::chrono;
        const weekday on{sys_days{days{moment / kDaySeconds}}};
        if (on == Saturday || on == Sunday) continue;
        rates.days[day][code] = rate;
        rates.days[day]["USD"] = 1;
    }
    rates.ok = !rates.days.empty();
    if (!rates.ok) rates.error = Tr("The service's answer could not be read");
    return rates;
}

// ===== FETCHING =====

namespace {

// The body of a GET, or "" with `error` set.
using Headers = std::vector<std::pair<std::string, std::string>>;

// A picture as large as a 4K screen: EUMETSAT's servers draw it for a minute,
// longer when busy, and it comes to a few megabytes.
constexpr int kLargePictureTimeoutMs = 240000;
constexpr int kLargePictureMegabytes = 24;

// Yahoo answers a request with no browser-like agent with 429. A publisher does the opposite: The Guardian and the
// New Straits Times refuse (403) a program that half calls itself a browser and answer one that gives its name.
constexpr const char* kBrowserLikeAgent = "Mozilla/5.0 (compatible; UltraDesktop widgets)";
constexpr const char* kOwnNameAgent = "UltraDesktop/1.0";

std::string FetchBody(const std::string& url, std::string& error, const Headers& headers = {}, int timeoutMs = 15000,
                      int megabytes = 4, const char* agent = kBrowserLikeAgent) {
#ifdef ULTRADESKTOP_HAVE_NET
    if (!UltraNet_IsInitialized()) UltraNet_Initialize();
    UltraNetHttpRequest request;
    request.url = url;
    request.method = UltraNetHttpMethod::Get;
    request.options.timeoutMs = timeoutMs;
    request.options.httpsOnlyRedirects = false;   // a feed may well move to http
    request.options.maxReceiveSize = int64_t(megabytes) << 20;
    request.headers.Set("User-Agent", agent);
    request.headers.Set("Accept", "application/json, application/rss+xml, application/atom+xml, text/xml, */*");
    for (const auto& [name, value] : headers) request.headers.Set(name, value);
    UltraNetResponse response;
    const UltraNetResult result = UltraNet_HttpRequest(request, response);
    if (!response.IsComplete()) {
        error = response.transferError;
        return {};
    }
    if (!result && result.code != UltraNetResultCode::HttpError) {
        error = result.message.empty() ? Tr("No answer from the server") : result.message;
        return {};
    }
    // Only a request that carries a key can have a wrong one.
    if (!headers.empty() && (response.statusCode == 401 || response.statusCode == 403)) {
        error = TrF("The server refused the request ({0}): check the key", response.statusCode);
        return {};
    }
    if (response.statusCode == 429) {
        error = Tr("The server asks to wait: too many requests");
        return {};
    }
    if (response.statusCode < 200 || response.statusCode >= 300) {
        error = TrF("The server answered {0}", response.statusCode);
        return {};
    }
    return response.GetBodyAsString();
#else
    (void)url;
    (void)headers;
    (void)timeoutMs;
    (void)megabytes;
    (void)agent;
    error = Tr("This build has no network support");
    return {};
#endif
}

} // namespace

bool WidgetNetworkAvailable() {
#ifdef ULTRADESKTOP_HAVE_NET
    return true;
#else
    return false;
#endif
}

WeatherReport FetchWeather(double latitude, double longitude, const std::string& units) {
    std::string error;
    const std::string body = FetchBody(WeatherForecastUrl(latitude, longitude, units), error);
    if (!error.empty()) {
        WeatherReport report;
        report.error = error;
        return report;
    }
    return ParseWeatherReport(body);
}

std::vector<WeatherPlace> SearchWeatherPlaces(const std::string& name, const std::string& language,
                                              std::string* error) {
    std::string why;
    const std::string body = FetchBody(WeatherSearchUrl(name, language), why);
    if (error) *error = why;
    if (!why.empty()) return {};
    return ParseWeatherPlaces(body);
}

NewsFeed FetchNewsFeed(const std::string& url, size_t maxItems) {
    std::string error;
    const std::string body = FetchBody(url, error, {}, 15000, 4, kOwnNameAgent);
    if (!error.empty()) {
        NewsFeed feed;
        feed.error = error;
        return feed;
    }
    return ParseNewsFeed(body, maxItems);
}

std::string FetchNewsLogo(const std::string& host) {
#ifdef ULTRADESKTOP_HAVE_NET
    namespace fs = std::filesystem;
    if (!UltraNet_IsSiteHost(host)) return {};
    const std::string directory = DiskCache::Directory("site-icons");
    if (directory.empty()) return {};
    static const std::vector<std::string> kKinds = {"png", "ico", "svg", "jpg", "gif", "webp"};
    // Never touched when used, so a logo goes two weeks after it was read and
    // the site's present one comes in its place.
    static std::once_flag swept;
    std::call_once(swept, [&directory]() {
        std::vector<std::string> extensions = {".part"};
        for (const std::string& kind : kKinds) extensions.push_back("." + kind);
        DiskCache::Sweep(directory, extensions);
    });
    const fs::path folder = PathFromUtf8(directory);
    std::error_code failed;
    for (const std::string& kind : kKinds) {
        const fs::path known = folder / PathFromUtf8(host + "." + kind);
        if (fs::exists(known, failed)) return PathToUtf8(known);
    }
    // The site itself (a blog on a host of its own), then the domain it is on.
    if (!UltraNet_IsInitialized()) UltraNet_Initialize();
    const std::string site = UltraNetCookieJar::SiteOf(host);
    std::vector<std::string> pages;
    for (const std::string& name : {host, site, "www." + site}) {
        const std::string page = "https://" + name + "/";
        if (std::find(pages.begin(), pages.end(), page) == pages.end()) pages.push_back(page);
    }
    std::vector<uint8_t> logo;
    if (!UltraNet_FetchSiteIcon(pages, UltraNet_SiteIconFetchers(kBrowserLikeAgent),
                                logo)) {
        return {};
    }
    // Written beside its place and renamed, so a half-written one is never read.
    const fs::path file = folder / PathFromUtf8(host + "." + UltraNet_ImageExtension(logo));
    const fs::path part = folder / PathFromUtf8(host + ".part");
    {
        std::ofstream out(part, std::ios::binary | std::ios::trunc);
        out.write(reinterpret_cast<const char*>(logo.data()), static_cast<std::streamsize>(logo.size()));
        if (!out) return {};
    }
    fs::rename(part, file, failed);
    return failed ? std::string() : PathToUtf8(file);
#else
    (void)host;
    return {};
#endif
}

NewsFeed FetchUltraNews(const std::string& url, size_t maxItems) {
    std::string error;
    const std::string body = FetchBody(url.empty() ? std::string(kUltraNewsUrl) : url, error);
    if (!error.empty()) {
        NewsFeed feed;
        feed.error = error;
        return feed;
    }
    NewsFeed feed = ParseUltraNews(body, maxItems);
    // A pinned post's cover stands beside its title: its small file comes
    // with the feed (a few kilobytes, the first three pinned posts at most).
    int covers = 0;
    for (NewsItem& item : feed.items) {
        if (!item.pinned || item.image.empty() || covers >= 3) continue;
        ++covers;
        std::string why;
        item.imageBytes = FetchBody(item.image, why);   // none on an error: the title alone
    }
    return feed;
}

namespace {

// The newest moments are listed a little before their pictures are there: one
// of a single colour is a small file. A refusal is an XML text with the
// status of a success.
bool IsEarthPicture(const std::string& bytes) {
    constexpr size_t kEmptyPicture = 20000;
    return bytes.compare(0, 2, "\xFF\xD8") == 0 && bytes.size() >= kEmptyPicture;
}

// Several files of one server at once, over the same connections. False where
// one is missing, without an `error` when the server has it not (yet).
bool FetchTiles(const std::vector<std::string>& urls, std::vector<std::string>& files, std::string& error) {
    files.assign(urls.size(), {});
#ifdef ULTRADESKTOP_HAVE_NET
    constexpr size_t kAtOnce = 6;   // as many as a browser asks of one server
    struct Answers {
        std::mutex mutex;
        std::condition_variable arrived;
        std::vector<std::string> files;
        size_t open = 0;
        bool missing = false;
        std::string error;
    };
    const auto answers = std::make_shared<Answers>();
    answers->files.resize(urls.size());
    std::unique_lock<std::mutex> lock(answers->mutex);
    for (size_t i = 0; i < urls.size() && !answers->missing; ++i) {
        ++answers->open;
        lock.unlock();   // a request that cannot start is answered at once
        UltraNetHttpRequest request;
        request.url = urls[i];
        request.options.timeoutMs = 20000;
        request.options.maxReceiveSize = int64_t(1) << 20;
        request.headers.Set("User-Agent", kOwnNameAgent);
        UltraNet_HttpRequestAsync(request, [answers, i](const UltraNetResponse& response) {
            {
                std::lock_guard<std::mutex> hold(answers->mutex);
                --answers->open;
                if (response.IsComplete() && response.IsSuccess() && !response.body.empty()) {
                    answers->files[i] = response.GetBodyAsString();
                } else {
                    answers->missing = true;
                    if (!response.IsComplete()) answers->error = response.transferError;
                    else if (response.statusCode != 404 && !response.IsSuccess())
                        answers->error = TrF("The server answered {0}", response.statusCode);
                }
            }
            answers->arrived.notify_one();
        });
        lock.lock();
        answers->arrived.wait(lock, [&answers] { return answers->open < kAtOnce; });
    }
    answers->arrived.wait(lock, [&answers] { return answers->open == 0; });
    if (answers->missing) {
        error = answers->error;
        return false;
    }
    files = std::move(answers->files);
    return true;
#else
    error = Tr("This build has no network support");
    return false;
#endif
}

// The JPEG of a moment; no `error` where it is only not there (yet).
std::string FetchEarthBytes(const EarthView& view, const std::string& time, const EarthFormat& format,
                            std::string& error) {
    if (view.service != EarthView::Service::JmaMap) {
        return FetchBody(EarthPictureUrl(view, time, format), error, {}, kLargePictureTimeoutMs,
                         kLargePictureMegabytes);
    }
    const EarthView::Area& area = format.landscape && !view.landscape.Empty() ? view.landscape : view.area;
    const int width = format.width > 0 ? format.width : view.width;
    const int height = format.height > 0 ? format.height : view.height;
    const EarthTiles where = EarthTilesOf(area, width);
    std::vector<std::string> urls, tiles;
    for (int row = 0; row < where.down; ++row) {
        for (int column = 0; column < where.across; ++column) {
            urls.push_back(EarthTileUrl(view, time, where.zoom, where.column + column, where.row + row));
        }
    }
    if (!FetchTiles(urls, tiles, error)) return {};
    return EarthPictureOfTiles(where, tiles, area, width, height);
}

} // namespace

EarthPicture FetchEarthPicture(const std::string& viewId, const std::string& known, const EarthFormat& format) {
    EarthPicture picture;
    picture.view = viewId;
    const EarthView* view = FindEarthView(viewId);
    if (!view) {
        picture.error = Tr("No picture at the moment");
        return picture;
    }
    using namespace std::chrono;
    const std::string today =
            IsoDay(duration_cast<seconds>(system_clock::now().time_since_epoch()).count());
    const std::string times = FetchBody(EarthTimesUrl(*view, today), picture.error);
    if (!picture.error.empty()) return picture;
    // Where a moment's picture is not there yet the one before it is asked for.
    for (const std::string& time : ParseEarthTimes(times, *view, view->everyMinutes > 0 ? 6 : 3)) {
        picture.time = time;
        if (time == known) {
            picture.ok = picture.unchanged = true;
            return picture;
        }
        picture.bytes = FetchEarthBytes(*view, time, format, picture.error);
        if (!picture.error.empty()) return picture;
        if (IsEarthPicture(picture.bytes)) {
            picture.ok = true;
            return picture;
        }
    }
    picture.bytes.clear();
    picture.time.clear();
    picture.error = Tr("No picture at the moment");
    return picture;
}

EarthPicture FetchLargeEarthPicture(const std::string& viewId, const std::string& time) {
    EarthPicture picture;
    picture.view = viewId;
    picture.time = time;
    if (const EarthView* view = FindEarthView(viewId); view && MomentSeconds(time) >= 0) {
        picture.bytes = FetchEarthBytes(*view, time, EarthFormat{false, view->width * 2, view->height * 2},
                                        picture.error);
        picture.ok = picture.error.empty() && IsEarthPicture(picture.bytes);
    }
    if (!picture.ok) {
        picture.bytes.clear();
        if (picture.error.empty()) picture.error = Tr("No picture at the moment");
    }
    return picture;
}

Co2Report FetchCo2() {
    std::string error;
    const std::string body = FetchBody(kCo2Url, error);
    if (!error.empty()) {
        Co2Report report;
        report.error = error;
        return report;
    }
    return ParseCo2(body);
}

OfficialRates FetchEcbRates() {
    std::string error;
    const std::string body = FetchBody(kEcbRatesUrl, error);
    if (!error.empty()) {
        OfficialRates rates;
        rates.error = error;
        return rates;
    }
    return ParseEcbRates(body);
}

OfficialRates FetchBankRates(const std::string& code) {
    using namespace std::chrono;
    std::string error;
    const std::string body = FetchBody(
            BankRatesUrl(code, IsoDay(duration_cast<seconds>(system_clock::now().time_since_epoch()).count())), error);
    if (!error.empty()) {
        OfficialRates rates;
        rates.error = error;
        return rates;
    }
    return ParseBankRates(body);
}

AirQualityReport FetchAirQuality(double latitude, double longitude) {
    std::string error;
    const std::string body = FetchBody(AirQualityUrl(latitude, longitude), error);
    if (!error.empty()) {
        AirQualityReport report;
        report.error = error;
        return report;
    }
    return ParseAirQuality(body);
}

namespace {

StockQuote FetchStockQuoteFrom(const std::string& source, const std::string& symbol,
                               const StockSourceOptions& options) {
    std::string error;
    const bool finnhub = source == "finnhub";
    const std::string body = finnhub ? FetchBody(FinnhubQuoteUrl(symbol), error,
                                                 {{"X-Finnhub-Token", options.finnhubKey}})
                                     : FetchBody(StockChartUrl(symbol), error);
    if (!error.empty()) {
        StockQuote quote;
        quote.symbol = symbol;
        quote.error = error;
        return quote;
    }
    return finnhub ? ParseFinnhubQuote(body, symbol) : ParseStockChart(body, symbol);
}

std::string SourceName(const std::string& source) {
    return source == "finnhub" ? std::string("Finnhub") : std::string("Yahoo Finance");
}

} // namespace

StockQuote FetchStockQuote(const std::string& symbol, const StockSourceOptions& options) {
    const std::vector<std::string> order = StockSourceOrder(options);
    StockQuote first;
    for (size_t i = 0; i < order.size(); ++i) {
        StockQuote quote = FetchStockQuoteFrom(order[i], symbol, options);
        if (quote.ok) return quote;
        if (i == 0) {
            first = std::move(quote);
            if (order.size() > 1) first.error = SourceName(order[0]) + ": " + first.error;
        } else {
            first.error += "; " + SourceName(order[i]) + ": " + quote.error;
        }
    }
    return first;
}

} // namespace UltraDesktop
