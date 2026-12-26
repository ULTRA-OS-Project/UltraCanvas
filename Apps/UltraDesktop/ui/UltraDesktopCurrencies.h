// Apps/UltraDesktop/ui/UltraDesktopCurrencies.h
// The exchange rates card's currencies and sums: which currencies the board
// offers, their names, which one a region pays in, the rate between any two
// and an amount of one in another. No window and no network in here: the rates
// are read as share prices are (UltraDesktopWidgetFeeds.h), by CurrencySymbol.
//
// Every currency is read against the US dollar, which each is traded against
// ("JPY=X": yen for a dollar), and the rate between two others is reckoned from
// their two. Yahoo Finance has many pairs, but not every one (no Czech koruna
// in won), some without their past days or with wrong ones, and a small one
// rounded to nothing (a yen is "0.0058" euros, a dong "0.0000"); and cards for
// different currencies share what was read.
//
// The past days are the European Central Bank's for the currencies it sets a
// rate for and other central banks' for the rest (OfficialRates); Yahoo's where
// neither has any.
//
// A cryptocurrency is a currency here like any other, read by its price in
// dollars ("BTC-USD"). It is traded at weekends too, when the others stand still.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraDesktopWidgetFeeds.h"

#include <set>
#include <string>
#include <vector>

namespace UltraDesktop {

struct Currency {
    enum class Region { Americas, Europe, AsiaPacific, MiddleEastAfrica, Crypto };
    std::string code;          // "USD", ISO 4217; "BTC"
    Region region = Region::Americas;
};
// The currencies the board offers by name, by region; the cryptocurrencies last.
const std::vector<Currency>& Currencies();
// Its name, translated: "US dollar"; "" for one that is not on the list.
std::string CurrencyName(const std::string& code);
// Whether a code is one of the cryptocurrencies on it.
bool IsCryptocurrency(const std::string& code);
// "usd, chf doge" -> {"USD", "CHF", "DOGE"}: three letters, or a cryptocurrency on
// the list; what is neither is left out. At most `max`, once each.
std::vector<std::string> ParseCurrencyCodes(const std::string& text, size_t max = 30);

// What is paid in where a locale is of: "de-CH" -> "CHF", "en_US" -> "USD".
// Of a language alone, where most of its speakers live ("ja" -> "JPY");
// "USD" for one not known.
std::string CurrencyOfLocale(const std::string& tag);

// The symbol a currency's rate against the dollar is read by: "JPY=X", or
// "EURUSD=X" for the four the market quotes the other way round, dollars for
// one of them, as it does a cryptocurrency ("BTC-USD"). "" for the dollar itself, which needs none.
std::string CurrencySymbol(const std::string& code);

// How much of `to` one `from` is, with the day's change and the past days,
// from the quotes of both against the dollar (nullptr: not read yet; the
// dollar's own is not looked at). `have` is false while one is missing; a quote with an
// error makes the rate's. A currency has the days of the month before its quote's
// from the first of `official` (nullptr: not read) that covers it, and the quote's
// price as the last. On a weekend a currency's last rate stands for a cryptocurrency's days.
struct CurrencyRate {
    bool have = false;
    std::set<std::string> official;   // the sources of official past days in it (OfficialRates::source)
    StockQuote quote;          // price: the rate; symbol, currency: `to`
};
CurrencyRate RateBetween(const std::string& from, const std::string& to, const StockQuote* fromQuote,
                         const StockQuote* toQuote, const std::vector<const OfficialRates*>& official = {});

// An amount as a person types it: "250", "1.234,50", "0,5"; false for a text
// that is none, one below zero or one past WidgetSettings::kMaxAmount.
bool ParseAmount(const std::string& text, double& amount);
// The decimals a rate is shown with: four, two from 100 on, and below 0.1 as
// many as show four of its figures ("0.005787").
int RatePlaces(double rate);
// The decimals an amount of money is shown with: two, none for a currency
// that has no smaller coin (yen, won), more for an amount below one of two. A
// cryptocurrency's with five figures, down to the eighth decimal.
int AmountPlaces(const std::string& code, double amount);

} // namespace UltraDesktop
