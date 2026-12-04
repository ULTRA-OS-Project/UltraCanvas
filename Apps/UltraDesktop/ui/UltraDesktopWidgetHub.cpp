// Apps/UltraDesktop/ui/UltraDesktopWidgetHub.cpp
// The widgets' data, fetched in the background. See the header.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopWidgetHub.h"
#include "UltraDesktopSettings.h"

#include "UltraCanvasTextUtils.h"   // FormatFixedClassic

#include <set>
#include <vector>

namespace UltraDesktop {

namespace {
// A failed fetch (no network, a mistyped feed) waits this long before the
// next try, rather than the whole refresh interval.
constexpr auto kRetryAfter = std::chrono::minutes(2);
// Tick runs four times a second; what is due is looked at once a second.
constexpr auto kCheckEvery = std::chrono::seconds(1);
} // namespace

UltraDesktopWidgetHub::UltraDesktopWidgetHub(const DesktopSettings& settings) : settings_(settings) {}

int UltraDesktopWidgetHub::AddListener(std::function<void()> changed) {
    const int id = nextListener_++;
    listeners_[id] = std::move(changed);
    return id;
}

void UltraDesktopWidgetHub::RemoveListener(int id) { listeners_.erase(id); }

void UltraDesktopWidgetHub::Notify() {
    // A listener may remove itself (a panel closing): call a copy.
    const auto listeners = listeners_;
    for (const auto& [id, changed] : listeners) {
        if (changed) changed();
    }
}

bool UltraDesktopWidgetHub::Due(bool have, bool ok, bool inFlight,
                                std::chrono::steady_clock::time_point fetched) const {
    if (inFlight) return false;
    if (!have || forceAll_) return true;
    const auto age = std::chrono::steady_clock::now() - fetched;
    if (!ok) return age >= kRetryAfter;
    return age >= std::chrono::minutes(settings_.widgets.refreshMinutes);
}

std::string UltraDesktopWidgetHub::WeatherKey() const {
    const WidgetSettings& w = settings_.widgets;
    if (!w.HasPlace()) return {};
    return UltraCanvas::FormatFixedClassic(w.latitude, 4) + "," + UltraCanvas::FormatFixedClassic(w.longitude, 4) +
           "," + w.units;
}

void UltraDesktopWidgetHub::RefreshAll() {
    forceAll_ = true;
    nextCheck_ = {};
    Tick();
}

void UltraDesktopWidgetHub::Tick() {
    const auto now = std::chrono::steady_clock::now();
    if (now < nextCheck_ && !forceAll_) return;
    nextCheck_ = now + kCheckEvery;
    const WidgetSettings& w = settings_.widgets;

    // What the settings want: the weather (the bar or a card shows it), the
    // board's feeds and shares.
    bool weatherShown = w.weatherOnBar;
    std::set<std::string> feeds;
    std::set<std::string> symbols;
    for (const DesktopWidget& card : w.board) {
        if (card.kind == "weather") weatherShown = true;
        else if (card.kind == "news" && !card.feed.empty()) feeds.insert(card.feed);
        else if (card.kind == "stocks") symbols.insert(card.symbols.begin(), card.symbols.end());
    }

    const std::string key = WeatherKey();
    if (weatherShown && !key.empty()) {
        Slot<WeatherReport>& slot = weather_[key];
        if (Due(slot.have, slot.data.ok, slot.inFlight, slot.fetched)) {
            slot.inFlight = true;
            const double latitude = w.latitude, longitude = w.longitude;
            const std::string units = w.units;
            work_.Run<WeatherReport>([latitude, longitude, units]() { return FetchWeather(latitude, longitude, units); },
                                     [this, key](WeatherReport report) {
                                         Slot<WeatherReport>& done = weather_[key];
                                         done.inFlight = false;
                                         // A failure keeps the last good reading on show.
                                         if (report.ok || !done.data.ok) done.data = std::move(report);
                                         else done.data.error = report.error;
                                         done.have = true;
                                         done.fetched = std::chrono::steady_clock::now();
                                         Notify();
                                     });
        }
    }
    for (const std::string& url : feeds) {
        Slot<NewsFeed>& slot = news_[url];
        if (!Due(slot.have, slot.data.ok, slot.inFlight, slot.fetched)) continue;
        slot.inFlight = true;
        work_.Run<NewsFeed>([url]() { return FetchNewsFeed(url, 12); }, [this, url](NewsFeed feed) {
            Slot<NewsFeed>& done = news_[url];
            done.inFlight = false;
            if (feed.ok || !done.data.ok) done.data = std::move(feed);
            else done.data.error = feed.error;
            done.have = true;
            done.fetched = std::chrono::steady_clock::now();
            Notify();
        });
    }
    for (const std::string& symbol : symbols) {
        Slot<StockQuote>& slot = quotes_[symbol];
        if (!Due(slot.have, slot.data.ok, slot.inFlight, slot.fetched)) continue;
        slot.inFlight = true;
        work_.Run<StockQuote>([symbol]() { return FetchStockQuote(symbol); }, [this, symbol](StockQuote quote) {
            Slot<StockQuote>& done = quotes_[symbol];
            done.inFlight = false;
            if (quote.ok || !done.data.ok) done.data = std::move(quote);
            else done.data.error = quote.error;
            done.have = true;
            done.fetched = std::chrono::steady_clock::now();
            Notify();
        });
    }
    forceAll_ = false;
}

const WeatherReport* UltraDesktopWidgetHub::Weather() const {
    const auto it = weather_.find(WeatherKey());
    return it != weather_.end() && it->second.have ? &it->second.data : nullptr;
}

bool UltraDesktopWidgetHub::WeatherLoading() const {
    const auto it = weather_.find(WeatherKey());
    return it != weather_.end() && it->second.inFlight;
}

const NewsFeed* UltraDesktopWidgetHub::News(const std::string& url) const {
    const auto it = news_.find(url);
    return it != news_.end() && it->second.have ? &it->second.data : nullptr;
}

bool UltraDesktopWidgetHub::NewsLoading(const std::string& url) const {
    const auto it = news_.find(url);
    return it != news_.end() && it->second.inFlight;
}

const StockQuote* UltraDesktopWidgetHub::Quote(const std::string& symbol) const {
    const auto it = quotes_.find(symbol);
    return it != quotes_.end() && it->second.have ? &it->second.data : nullptr;
}

bool UltraDesktopWidgetHub::QuoteLoading(const std::string& symbol) const {
    const auto it = quotes_.find(symbol);
    return it != quotes_.end() && it->second.inFlight;
}

} // namespace UltraDesktop
