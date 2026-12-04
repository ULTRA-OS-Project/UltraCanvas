// Apps/UltraDesktop/ui/UltraDesktopWidgetHub.h
// The widgets' data, kept once for the whole desktop: the weather the bar's
// item, the weather panel and the widget board's weather cards all show, the
// headlines of each news feed on the board and the price of each share.
//
// What is wanted follows the settings (the place, the units, the board's
// cards); `Tick`, called by the desktop's UI timer, fetches whatever is
// wanted and is missing or older than refreshMinutes, each on a thread of
// its own (UltraDesktopPanelWork), and tells the listeners on the UI thread
// when an answer has come in. A failed fetch is tried again after two
// minutes. Nothing here draws.
// Version: 0.2.0 - share prices from the settings' source, the Finnhub key read
//                  from its vault on a worker thread; read again when either changes
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraDesktopPanelWork.h"
#include "UltraDesktopWidgetFeeds.h"

#include <chrono>
#include <functional>
#include <map>
#include <memory>
#include <string>

namespace UltraDesktop {

struct DesktopSettings;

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
    bool WeatherLoading() const;
    // A feed's headlines; nullptr before the first answer.
    const NewsFeed* News(const std::string& url) const;
    bool NewsLoading(const std::string& url) const;
    // A share's price; nullptr before the first answer.
    const StockQuote* Quote(const std::string& symbol) const;
    bool QuoteLoading(const std::string& symbol) const;

private:
    template <typename Data>
    struct Slot {
        Data data;
        bool have = false;          // an answer came, ok or not
        bool inFlight = false;
        int generation = 0;         // quotes: the source and key it was asked with
        std::chrono::steady_clock::time_point fetched{};   // when the answer came
    };
    // The Finnhub key, read from its vault on a worker thread - slow, so once
    // per stocksKeyStamp, shared by the quotes' threads.
    struct StocksKey;

    bool Due(bool have, bool ok, bool inFlight, std::chrono::steady_clock::time_point fetched) const;
    std::string WeatherKey() const;
    void Notify();

    const DesktopSettings& settings_;
    UltraDesktopPanelWork work_;
    std::map<std::string, Slot<WeatherReport>> weather_;   // by "lat,lon,units"
    std::map<std::string, Slot<NewsFeed>> news_;          // by address
    std::map<std::string, Slot<StockQuote>> quotes_;      // by symbol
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
