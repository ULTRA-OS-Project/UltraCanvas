// Apps/UltraDesktop/ui/UltraDesktopWidgetHub.h
// The widgets' data, kept once for the whole desktop: the weather the bar's
// item, the weather panel and the widget board's weather cards all show, the
// headlines of each news feed on the board, ULTRA OS News, the price of each
// share, stock index, commodity and currency, the pictures of the Earth, the CO2 level,
// the air quality at the weather's place and the readings of the system
// monitor and the memory card.
//
// What is wanted follows the settings (the place, the units, the board's
// cards); `Tick`, called by the desktop's UI timer, fetches whatever is
// wanted and is missing or older than refreshMinutes, each on a thread of
// its own (UltraDesktopPanelWork), and tells the listeners on the UI thread
// when an answer has come in. A failed fetch is tried again after two
// minutes, and what its service brings once a day is asked for less often than
// that. Nothing here draws. The system monitor is read more often - every
// few seconds while a system or a memory card is on the board - and keeps a
// short history of the processor's load and of what the memory is used for,
// for the cards' graphs. The pictures of the Earth are kept on the disk
// (UltraDesktopEarthArchive.h), so the card can look back at them.
// Version: 0.11.0 - the pictures of the Earth are kept (EarthTimes, EarthPictures)
// Version: 0.10.0 - the weather of more than one place (Weather(card)); nothing is read for a board
//                  nobody has opened yet
// Version: 0.9.0 - currencies, each against the dollar, and the daily rates of central banks (EcbRates, BankRates)
// Version: 0.8.0 - the logo of each news feed's website (NewsLogo)
// Version: 0.7.0 - commodities, the pictures of the Earth (Earth) and the CO2 level (Co2), asked
//                  for every few hours
// Version: 0.6.0 - stock indexes: quotes asked for with their past closes, from Yahoo Finance first
// Version: 0.5.0 - what the memory is used for, over the last readings (MemoryHistory)
// Version: 0.4.0 - ULTRA OS News (UltraNews), read from the store's server
// Version: 0.3.0 - air quality (AirQuality) and the system monitor (System, CpuHistory)
// Version: 0.2.0 - share prices from the settings' source, the Finnhub key read
//                  from its vault on a worker thread; read again when either changes
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraDesktopEarthArchive.h"
#include "UltraDesktopPanelWork.h"
#include "UltraDesktopSystemReading.h"
#include "UltraDesktopWidgetFeeds.h"

#include <chrono>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace UltraDesktop {

struct DesktopSettings;
struct DesktopWidget;

class UltraDesktopWidgetHub {
public:
    explicit UltraDesktopWidgetHub(const DesktopSettings& settings);

    // Called on the UI thread whenever an answer arrived. Returns an id for
    // RemoveListener.
    int AddListener(std::function<void()> changed);
    void RemoveListener(int id);

    // Fetches what is due. Cheap when nothing is.
    void Tick();
    // Everything wanted read again now, whatever its age (the board's Refresh).
    void RefreshAll();

    // The weather at the settings' place in its units; nullptr before the
    // first answer for them (or with no place chosen).
    const WeatherReport* Weather() const;
    // The same for a weather card: at its own place when it has one.
    const WeatherReport* Weather(const DesktopWidget& card) const;
    bool WeatherLoading() const;
    // A feed's headlines; nullptr before the first answer.
    const NewsFeed* News(const std::string& url) const;
    bool NewsLoading(const std::string& url) const;
    // The logo of the website a feed comes from, as a picture file; "" before
    // it is read and for a site that has none.
    std::string NewsLogo(const std::string& url) const;
    // ULTRA OS News from `url` ("" : kUltraNewsUrl); nullptr before the first answer.
    const NewsFeed* UltraNews(const std::string& url) const;
    // A share's or a commodity's price or an index's level; nullptr before the first answer.
    const StockQuote* Quote(const std::string& symbol) const;
    bool QuoteLoading(const std::string& symbol) const;
    // The symbols a card's prices are read by: its own, or for a currencies
    // card those of each of its currencies and of its base (CurrencySymbol).
    static std::vector<std::string> QuoteSymbols(const DesktopWidget& card);
    // The European Central Bank's rates of the last months, read while a
    // currencies card shows graphs; nullptr before the first answer.
    const OfficialRates* EcbRates() const;
    // Other central banks' rates of one currency, read when the European
    // Central Bank has none; nullptr before the first answer.
    const OfficialRates* BankRates(const std::string& code) const;
    // The air quality at the settings' place; nullptr before the first answer.
    const AirQualityReport* AirQuality() const;
    // The newest picture of a view (EarthView::id) - before the first answer
    // the newest one kept from before; nullptr with neither.
    const EarthPicture* Earth(const std::string& view) const;
    // The moments of its pictures kept on this computer, oldest first, that
    // one among them; and where they are kept.
    const std::vector<std::string>& EarthTimes(const std::string& view) const;
    const EarthArchive& EarthPictures() const { return earthArchive_; }
    // The CO2 in the air; nullptr before the first answer.
    const Co2Report* Co2() const;
    // The newest system reading; nullptr before the first.
    const SystemReading* System() const;
    // The processor's load of the last readings, oldest first, 0..100.
    const std::deque<double>& CpuHistory() const { return cpuHistory_; }
    // What the memory was used for in the last readings, oldest first; empty
    // where the platform does not say.
    const std::deque<MemoryShares>& MemoryHistory() const { return memoryHistory_; }

    // How often the system is read, and how many readings the graphs keep:
    // two minutes of them.
    static constexpr int kSystemEverySeconds = 3;
    static constexpr size_t kSystemHistory = 40;

private:
    template <typename Data>
    struct Slot {
        Data data;
        bool have = false;          // an answer came, ok or not
        bool inFlight = false;
        int generation = 0;         // quotes: the source and key it was asked with
        bool history = false;       // quotes: asked of the source that has past closes first
        std::chrono::steady_clock::time_point fetched{};   // when the answer came
    };
    // The Finnhub key, read from its vault on a worker thread - slow, so once
    // per stocksKeyStamp, shared by the quotes' threads.
    struct StocksKey;

    // `atLeast`: not more often than that, whatever the settings say.
    bool Due(bool have, bool ok, bool inFlight, std::chrono::steady_clock::time_point fetched,
             std::chrono::minutes atLeast = {}) const;
    std::string WeatherKey(double latitude, double longitude) const;
    std::string WeatherKey() const;   // the settings' place's; "" with none chosen
    std::string PlaceKey() const;   // "lat,lon": the air quality's
    void TickSystem(std::chrono::steady_clock::time_point now);
    void Notify();

    const DesktopSettings& settings_;
    UltraDesktopPanelWork work_;
    std::map<std::string, Slot<WeatherReport>> weather_;   // by "lat,lon,units"
    std::map<std::string, Slot<NewsFeed>> news_;          // by address
    struct Logo {
        std::string file;
        bool ok = false;            // `file` is there
    };
    std::map<std::string, Slot<Logo>> newsLogos_;         // by the site's host
    std::map<std::string, Slot<NewsFeed>> ultraNews_;     // by address ("" : kUltraNewsUrl)
    std::map<std::string, Slot<StockQuote>> quotes_;      // by symbol
    std::map<std::string, Slot<AirQualityReport>> air_;   // by "lat,lon"
    std::map<std::string, Slot<EarthPicture>> earth_;     // by view
    // What is kept of each view: looked for once, before its first picture is
    // asked for, and again after every one that was.
    struct EarthKept {
        bool listed = false;
        bool answered = false;      // the service gave a picture since the desktop started
        std::vector<std::string> times;
    };
    std::map<std::string, EarthKept> earthKept_;
    EarthArchive earthArchive_;
    Slot<Co2Report> co2_;
    Slot<OfficialRates> ecbRates_;
    std::map<std::string, Slot<OfficialRates>> bankRates_;   // by the currency's code
    // The system monitor: one sampler (it keeps the snapshot between
    // readings), read on a worker thread one reading at a time.
    std::shared_ptr<SystemSampler> sampler_;
    SystemReading system_;
    bool haveSystem_ = false;
    bool systemInFlight_ = false;
    std::chrono::steady_clock::time_point nextSystem_{};
    std::deque<double> cpuHistory_;
    std::deque<MemoryShares> memoryHistory_;
    std::map<int, std::function<void()>> listeners_;
    int nextListener_ = 1;
    bool forceAll_ = false;
    std::shared_ptr<StocksKey> stocksKey_;
    // Raised when the stocks source or the key changes: every quote is read again.
    int quoteGeneration_ = 0;
    std::string quoteSource_;
    int quoteKeyStamp_ = 0;
    std::chrono::steady_clock::time_point nextCheck_{};
};

} // namespace UltraDesktop
