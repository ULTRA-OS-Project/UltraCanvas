// Apps/UltraDesktop/ui/UltraDesktopWidgetHub.cpp
// The widgets' data, fetched in the background. See the header.
// Version: 0.11.1 - the kept globes of Asia go to the view they are now (EarthArchive::MoveOldGlobes)
// Version: 0.11.0 - every picture of the Earth is kept (EarthArchive); the newest from before is shown at once
// Version: 0.10.0 - the weather of every place on the board; nothing for a board never opened
// Version: 0.9.0 - currencies, and the daily rates of central banks
// Version: 0.8.0 - the logo of each news feed's website, asked for once
// Version: 0.7.0 - commodities, the pictures of the Earth and the CO2 level
// Version: 0.6.0 - stock indexes
// Version: 0.5.0 - the memory card: read with the system monitor
// Version: 0.4.0 - ULTRA OS News
// Version: 0.3.0 - air quality; the system monitor every few seconds
// Version: 0.2.0 - the stocks source and the Finnhub key
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopWidgetHub.h"
#include "UltraDesktopCurrencies.h"
#include "UltraDesktopSettings.h"

#include "UltraCanvasTextUtils.h"   // FormatFixedClassic

#include <algorithm>
#include <climits>
#include <mutex>
#include <set>
#include <vector>

namespace UltraDesktop {

namespace {
// A failed fetch (no network, a mistyped feed) waits this long before the
// next try, rather than the whole refresh interval.
constexpr auto kRetryAfter = std::chrono::minutes(2);
// Tick runs four times a second; what is due is looked at once a second.
constexpr auto kCheckEvery = std::chrono::seconds(1);
// What its service brings once a day - a daily picture of the Earth, the CO2
// level, a central bank's rates - at an hour of its own: a few looks a day find it soon enough.
constexpr auto kDailyEvery = std::chrono::hours(3);

// A picture of the Earth, and the moments of those kept of its view by now.
struct EarthAnswer {
    EarthPicture picture;
    std::vector<std::string> kept;
};
} // namespace

struct UltraDesktopWidgetHub::StocksKey {
    std::mutex mutex;
    int stamp = INT_MIN;   // none read yet
    std::string key;

    // On a worker thread: the key as of `wanted`, read from the vault the
    // first time it is asked for.
    std::string Get(int wanted) {
        std::lock_guard<std::mutex> lock(mutex);
        if (stamp != wanted) {
            std::string read;
            if (!LoadStocksKey(read)) read.clear();   // no vault: Yahoo alone
            key = std::move(read);
            stamp = wanted;
        }
        return key;
    }
};

UltraDesktopWidgetHub::UltraDesktopWidgetHub(const DesktopSettings& settings)
    : settings_(settings), sampler_(std::make_shared<SystemSampler>()), stocksKey_(std::make_shared<StocksKey>()) {
    quoteSource_ = settings.widgets.stocksSource;
    quoteKeyStamp_ = settings.widgets.stocksKeyStamp;
}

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

bool UltraDesktopWidgetHub::Due(bool have, bool ok, bool inFlight, std::chrono::steady_clock::time_point fetched,
                                std::chrono::minutes atLeast) const {
    if (inFlight) return false;
    if (!have || forceAll_) return true;
    const auto age = std::chrono::steady_clock::now() - fetched;
    if (!ok) return age >= kRetryAfter;
    return age >= std::max(atLeast, std::chrono::minutes(settings_.widgets.refreshMinutes));
}

std::string UltraDesktopWidgetHub::WeatherKey(double latitude, double longitude) const {
    return UltraCanvas::FormatFixedClassic(latitude, 4) + "," + UltraCanvas::FormatFixedClassic(longitude, 4) + "," +
           settings_.widgets.units;
}

std::string UltraDesktopWidgetHub::WeatherKey() const {
    const WidgetSettings& w = settings_.widgets;
    return w.HasPlace() ? WeatherKey(w.latitude, w.longitude) : std::string();
}

std::string UltraDesktopWidgetHub::PlaceKey() const {
    const WidgetSettings& w = settings_.widgets;
    if (!w.HasPlace()) return {};
    return UltraCanvas::FormatFixedClassic(w.latitude, 4) + "," + UltraCanvas::FormatFixedClassic(w.longitude, 4);
}

void UltraDesktopWidgetHub::RefreshAll() {
    forceAll_ = true;
    nextCheck_ = {};
    Tick();
}

void UltraDesktopWidgetHub::TickSystem(std::chrono::steady_clock::time_point now) {
    if (systemInFlight_ || now < nextSystem_) return;
    nextSystem_ = now + std::chrono::seconds(kSystemEverySeconds);
    systemInFlight_ = true;
    std::shared_ptr<SystemSampler> sampler = sampler_;
    work_.Run<SystemReading>([sampler]() { return sampler->Read(); }, [this](SystemReading reading) {
        systemInFlight_ = false;
        if (reading.cpuPercent) {
            cpuHistory_.push_back(*reading.cpuPercent);
            while (cpuHistory_.size() > kSystemHistory) cpuHistory_.pop_front();
        }
        if (const auto shares = SharesOfMemory(reading)) {
            memoryHistory_.push_back(*shares);
            while (memoryHistory_.size() > kSystemHistory) memoryHistory_.pop_front();
        }
        system_ = std::move(reading);
        haveSystem_ = true;
        Notify();
    });
}

void UltraDesktopWidgetHub::Tick() {
    const auto now = std::chrono::steady_clock::now();
    if (now < nextCheck_ && !forceAll_) return;
    nextCheck_ = now + kCheckEvery;
    const WidgetSettings& w = settings_.widgets;

    // What the settings want: the weather (the bar or a card shows it), the
    // board's feeds and shares.
    std::map<std::string, std::pair<double, double>> places;   // the weather's, by WeatherKey
    const auto wantWeather = [&]() {
        if (w.HasPlace()) places[WeatherKey()] = {w.latitude, w.longitude};
    };
    if (w.weatherOnBar) wantWeather();
    bool airShown = false;
    bool systemShown = false;
    bool co2Shown = false;
    std::set<std::string> pastRates;       // the currencies whose past days a graph shows
    std::set<std::string> earthViews;
    std::set<std::string> feeds;
    std::set<std::string> ultraFeeds;
    std::map<std::string, bool> symbols;   // true: wanted with its past closes (an index, a commodity, a currency)
    // A board that was never opened is laid out, and its feed and currencies
    // chosen, when it is: until then there is nothing to read for it.
    static const std::vector<DesktopWidget> none;
    for (const DesktopWidget& card : w.firstBoard ? none : w.board) {
        if (card.kind == "currencies" && card.display == "graphs") {
            pastRates.insert(card.base.empty() ? "EUR" : card.base);
            pastRates.insert(card.symbols.begin(), card.symbols.end());
        }
        if (card.kind == "weather" && !card.ownPlace) wantWeather();
        else if (card.kind == "weather") {
            if (!card.placeName.empty()) places[WeatherKey(card.latitude, card.longitude)] = {card.latitude, card.longitude};
        }
        else if (card.kind == "air") airShown = true;
        else if (card.kind == "system" || card.kind == "memory") systemShown = true;
        else if (card.kind == "news" && !card.feed.empty()) feeds.insert(card.feed);
        else if (card.kind == "ultranews") ultraFeeds.insert(card.feed);
        else if (card.kind == "earth") earthViews.insert(card.display);
        else if (card.kind == "co2") co2Shown = true;
        else for (const std::string& symbol : QuoteSymbols(card)) symbols[symbol] |= card.kind != "stocks";
    }

    for (const auto& [key, place] : places) {
        Slot<WeatherReport>& slot = weather_[key];
        if (!Due(slot.have, slot.data.ok, slot.inFlight, slot.fetched)) continue;
        slot.inFlight = true;
        const std::string units = w.units;
        work_.Run<WeatherReport>([place = place, units]() { return FetchWeather(place.first, place.second, units); },
                                 [this, key = key](WeatherReport report) {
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
    const std::string place = PlaceKey();
    if (airShown && !place.empty()) {
        Slot<AirQualityReport>& slot = air_[place];
        if (Due(slot.have, slot.data.ok, slot.inFlight, slot.fetched)) {
            slot.inFlight = true;
            const double latitude = w.latitude, longitude = w.longitude;
            work_.Run<AirQualityReport>([latitude, longitude]() { return FetchAirQuality(latitude, longitude); },
                                        [this, place](AirQualityReport report) {
                                            Slot<AirQualityReport>& done = air_[place];
                                            done.inFlight = false;
                                            if (report.ok || !done.data.ok) done.data = std::move(report);
                                            else done.data.error = report.error;
                                            done.have = true;
                                            done.fetched = std::chrono::steady_clock::now();
                                            Notify();
                                        });
        }
    }
    if (systemShown) TickSystem(now);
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
    // Each feed's site is known once the feed is read. Its logo is asked for
    // once; where there was none, again hours later.
    for (const std::string& url : feeds) {
        const NewsFeed& feed = news_[url].data;
        const std::string host = feed.ok ? NewsSiteHost(feed.link, url) : std::string();
        if (host.empty()) continue;
        Slot<Logo>& slot = newsLogos_[host];
        if (slot.inFlight || slot.data.ok || (slot.have && now - slot.fetched < kDailyEvery)) continue;
        slot.inFlight = true;
        work_.Run<std::string>([host]() { return FetchNewsLogo(host); }, [this, host](std::string file) {
            Slot<Logo>& done = newsLogos_[host];
            done.inFlight = false;
            done.have = true;
            done.fetched = std::chrono::steady_clock::now();
            done.data.ok = !file.empty();
            done.data.file = std::move(file);
            if (done.data.ok) Notify();
        });
    }
    for (const std::string& url : ultraFeeds) {
        Slot<NewsFeed>& slot = ultraNews_[url];
        if (!Due(slot.have, slot.data.ok, slot.inFlight, slot.fetched)) continue;
        slot.inFlight = true;
        work_.Run<NewsFeed>([url]() { return FetchUltraNews(url, 20); }, [this, url](NewsFeed feed) {
            Slot<NewsFeed>& done = ultraNews_[url];
            done.inFlight = false;
            if (feed.ok || !done.data.ok) done.data = std::move(feed);
            else done.data.error = feed.error;
            done.have = true;
            done.fetched = std::chrono::steady_clock::now();
            Notify();
        });
    }
    for (const std::string& view : earthViews) {
        Slot<EarthPicture>& slot = earth_[view];
        EarthKept& kept = earthKept_[view];
        if (slot.inFlight) continue;
        if (!kept.listed) {
            // What there is from before is shown at once, and the newest of it
            // is not fetched again.
            slot.inFlight = true;
            work_.Run<EarthAnswer>([view, archive = earthArchive_]() {
                EarthAnswer answer;
                archive.MoveOldGlobes();
                answer.kept = archive.Times(view);
                if (answer.kept.empty()) return answer;
                answer.picture.view = view;
                answer.picture.time = answer.kept.back();
                answer.picture.bytes = archive.Read(view, answer.picture.time);
                answer.picture.ok = !answer.picture.bytes.empty();
                return answer;
            }, [this, view](EarthAnswer answer) {
                earth_[view].inFlight = false;
                earthKept_[view].listed = true;
                if (answer.picture.ok) {
                    earth_[view].data = std::move(answer.picture);
                    earthKept_[view].times = std::move(answer.kept);
                    Notify();
                }
                nextCheck_ = {};
                Tick();
            });
            continue;
        }
        const EarthView* known = FindEarthView(view);
        const std::chrono::minutes atLeast =
                known && known->everyMinutes > 0 ? std::chrono::minutes(known->everyMinutes) : kDailyEvery;
        if (!Due(slot.have, kept.answered, slot.inFlight, slot.fetched, atLeast)) continue;
        slot.inFlight = true;
        const std::string have = slot.data.ok ? slot.data.time : std::string();
        work_.Run<EarthAnswer>([view, have, archive = earthArchive_]() {
            EarthAnswer answer;
            answer.picture = FetchEarthPicture(view, have);
            if (answer.picture.ok && !answer.picture.unchanged) archive.Keep(answer.picture);
            answer.kept = archive.Times(view);
            return answer;
        }, [this, view](EarthAnswer answer) {
            Slot<EarthPicture>& done = earth_[view];
            EarthKept& kept = earthKept_[view];
            EarthPicture& picture = answer.picture;
            done.inFlight = false;
            kept.answered = kept.answered || picture.ok;
            if (picture.unchanged) done.data.error.clear();
            else if (picture.ok || !done.data.ok) done.data = std::move(picture);
            else done.data.error = picture.error;
            done.have = true;
            done.fetched = std::chrono::steady_clock::now();
            // The one on show is among them even where nothing can be written.
            kept.times = std::move(answer.kept);
            if (done.data.ok) {
                const auto at = std::lower_bound(kept.times.begin(), kept.times.end(), done.data.time);
                if (at == kept.times.end() || *at != done.data.time) kept.times.insert(at, done.data.time);
            }
            Notify();
        });
    }
    if (co2Shown && Due(co2_.have, co2_.data.ok, co2_.inFlight, co2_.fetched, kDailyEvery)) {
        co2_.inFlight = true;
        work_.Run<Co2Report>([]() { return FetchCo2(); }, [this](Co2Report report) {
            co2_.inFlight = false;
            if (report.ok || !co2_.data.ok) co2_.data = std::move(report);
            else co2_.data.error = report.error;
            co2_.have = true;
            co2_.fetched = std::chrono::steady_clock::now();
            Notify();
        });
    }
    // A cryptocurrency has its past days with its price.
    std::erase_if(pastRates, [](const std::string& code) { return code == "USD" || IsCryptocurrency(code); });
    if (!pastRates.empty() &&
        Due(ecbRates_.have, ecbRates_.data.ok, ecbRates_.inFlight, ecbRates_.fetched, kDailyEvery)) {
        ecbRates_.inFlight = true;
        work_.Run<OfficialRates>([]() { return FetchEcbRates(); }, [this](OfficialRates rates) {
            ecbRates_.inFlight = false;
            if (rates.ok || !ecbRates_.data.ok) ecbRates_.data = std::move(rates);
            else ecbRates_.data.error = rates.error;
            ecbRates_.have = true;
            ecbRates_.fetched = std::chrono::steady_clock::now();
            Notify();
        });
    }
    // The currencies it has none for - or, while it cannot be read, all of
    // them - of the other central banks; not a code no price came for.
    for (const std::string& code : pastRates) {
        const StockQuote* quote = Quote(CurrencySymbol(code));
        if (!ecbRates_.have || ecbRates_.data.Covers(code) || !quote || !quote->ok) continue;
        Slot<OfficialRates>& slot = bankRates_[code];
        if (!Due(slot.have, slot.data.ok, slot.inFlight, slot.fetched, kDailyEvery)) continue;
        slot.inFlight = true;
        work_.Run<OfficialRates>([code]() { return FetchBankRates(code); }, [this, code](OfficialRates rates) {
            Slot<OfficialRates>& done = bankRates_[code];
            done.inFlight = false;
            if (rates.ok || !done.data.ok) done.data = std::move(rates);
            else done.data.error = rates.error;
            done.have = true;
            done.fetched = std::chrono::steady_clock::now();
            Notify();
        });
    }
    // Another source or key (UOS-Settings): every price is asked for again.
    if (w.stocksSource != quoteSource_ || w.stocksKeyStamp != quoteKeyStamp_) {
        quoteSource_ = w.stocksSource;
        quoteKeyStamp_ = w.stocksKeyStamp;
        ++quoteGeneration_;
    }
    for (const auto& [symbol, withHistory] : symbols) {
        // An index, a commodity or a currency is asked of Yahoo Finance first whatever the
        // settings prefer: Finnhub's free quotes have neither, and no past closes.
        const bool history = withHistory || quoteSource_ == "yahoo";
        Slot<StockQuote>& slot = quotes_[symbol];
        const bool stale = slot.have && (slot.generation != quoteGeneration_ || (history && !slot.history));
        if (!stale && !Due(slot.have, slot.data.ok, slot.inFlight, slot.fetched)) continue;
        if (slot.inFlight) continue;
        slot.inFlight = true;
        const std::string source = history ? std::string("yahoo") : quoteSource_;
        const int stamp = quoteKeyStamp_;
        const int generation = quoteGeneration_;
        std::shared_ptr<StocksKey> keys = stocksKey_;
        work_.Run<StockQuote>([symbol = symbol, source, stamp, keys]() {
            StockSourceOptions options;
            options.preferred = source;
            options.finnhubKey = keys->Get(stamp);
            return FetchStockQuote(symbol, options);
        }, [this, symbol = symbol, generation, history](StockQuote quote) {
            Slot<StockQuote>& done = quotes_[symbol];
            done.inFlight = false;
            done.generation = generation;
            done.history = history;
            if (quote.ok || !done.data.ok) done.data = std::move(quote);
            else done.data.error = quote.error;
            done.have = true;
            done.fetched = std::chrono::steady_clock::now();
            Notify();
        });
    }
    forceAll_ = false;
}

std::vector<std::string> UltraDesktopWidgetHub::QuoteSymbols(const DesktopWidget& card) {
    if (card.kind == "stocks" || card.kind == "indexes" || card.kind == "commodities") return card.symbols;
    std::vector<std::string> symbols;
    if (card.kind != "currencies") return symbols;
    auto add = [&symbols](const std::string& code) {
        const std::string symbol = CurrencySymbol(code);
        if (!symbol.empty()) symbols.push_back(symbol);
    };
    add(card.base.empty() ? "EUR" : card.base);
    for (const std::string& code : card.symbols) add(code);
    return symbols;
}

const WeatherReport* UltraDesktopWidgetHub::Weather() const {
    const auto it = weather_.find(WeatherKey());
    return it != weather_.end() && it->second.have ? &it->second.data : nullptr;
}

const WeatherReport* UltraDesktopWidgetHub::Weather(const DesktopWidget& card) const {
    if (!card.ownPlace) return Weather();
    const auto it = card.placeName.empty() ? weather_.end() : weather_.find(WeatherKey(card.latitude, card.longitude));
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

const NewsFeed* UltraDesktopWidgetHub::UltraNews(const std::string& url) const {
    const auto it = ultraNews_.find(url);
    return it != ultraNews_.end() && it->second.have ? &it->second.data : nullptr;
}

bool UltraDesktopWidgetHub::NewsLoading(const std::string& url) const {
    const auto it = news_.find(url);
    return it != news_.end() && it->second.inFlight;
}

std::string UltraDesktopWidgetHub::NewsLogo(const std::string& url) const {
    const auto feed = news_.find(url);
    if (feed == news_.end() || !feed->second.data.ok) return {};
    const auto logo = newsLogos_.find(NewsSiteHost(feed->second.data.link, url));
    return logo != newsLogos_.end() ? logo->second.data.file : std::string();
}

const StockQuote* UltraDesktopWidgetHub::Quote(const std::string& symbol) const {
    const auto it = quotes_.find(symbol);
    return it != quotes_.end() && it->second.have ? &it->second.data : nullptr;
}

const AirQualityReport* UltraDesktopWidgetHub::AirQuality() const {
    const auto it = air_.find(PlaceKey());
    return it != air_.end() && it->second.have ? &it->second.data : nullptr;
}

const EarthPicture* UltraDesktopWidgetHub::Earth(const std::string& view) const {
    const auto it = earth_.find(view);
    return it != earth_.end() && (it->second.have || it->second.data.ok) ? &it->second.data : nullptr;
}

const std::vector<std::string>& UltraDesktopWidgetHub::EarthTimes(const std::string& view) const {
    static const std::vector<std::string> none;
    const auto it = earthKept_.find(view);
    return it != earthKept_.end() ? it->second.times : none;
}

const OfficialRates* UltraDesktopWidgetHub::EcbRates() const { return ecbRates_.have ? &ecbRates_.data : nullptr; }

const OfficialRates* UltraDesktopWidgetHub::BankRates(const std::string& code) const {
    const auto it = bankRates_.find(code);
    return it != bankRates_.end() && it->second.have ? &it->second.data : nullptr;
}

const Co2Report* UltraDesktopWidgetHub::Co2() const { return co2_.have ? &co2_.data : nullptr; }

const SystemReading* UltraDesktopWidgetHub::System() const { return haveSystem_ ? &system_ : nullptr; }

bool UltraDesktopWidgetHub::QuoteLoading(const std::string& symbol) const {
    const auto it = quotes_.find(symbol);
    return it != quotes_.end() && it->second.inFlight;
}

} // namespace UltraDesktop
