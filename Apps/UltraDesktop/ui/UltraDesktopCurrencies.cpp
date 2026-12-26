// Apps/UltraDesktop/ui/UltraDesktopCurrencies.cpp
// The exchange rates card's currencies and sums. See the header.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopCurrencies.h"
#include "UltraDesktopSettings.h"

#include "UltraCanvasMoney.h"    // MoneyDecimals
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <map>
#include <utility>

using namespace UltraCanvas;

namespace UltraDesktop {

namespace {

struct Cryptocurrency {
    const char* code;
    const char* name;          // its own, the same in every language
    const char* symbol;        // Yahoo Finance's, with a number where another has the code too
};
// The largest whose price Yahoo gives with four figures or more, and each of the last month's days.
constexpr Cryptocurrency kCryptocurrencies[] = {
        {"BTC", "Bitcoin", "BTC-USD"},      {"ETH", "Ethereum", "ETH-USD"},
        {"USDT", "Tether", "USDT-USD"},     {"BNB", "BNB", "BNB-USD"},
        {"XRP", "XRP", "XRP-USD"},          {"SOL", "Solana", "SOL-USD"},
        {"USDC", "USD Coin", "USDC-USD"},   {"TRX", "TRON", "TRX-USD"},
        {"DOGE", "Dogecoin", "DOGE-USD"},   {"ADA", "Cardano", "ADA-USD"},
        {"BCH", "Bitcoin Cash", "BCH-USD"}, {"LINK", "Chainlink", "LINK-USD"},
        {"XLM", "Stellar", "XLM-USD"},      {"XMR", "Monero", "XMR-USD"},
        {"LTC", "Litecoin", "LTC-USD"},     {"AVAX", "Avalanche", "AVAX-USD"},
        {"HBAR", "Hedera", "HBAR-USD"},     {"SUI", "Sui", "SUI20947-USD"},
        {"DOT", "Polkadot", "DOT-USD"},     {"ETC", "Ethereum Classic", "ETC-USD"},
};

const Cryptocurrency* FindCryptocurrency(const std::string& code) {
    const auto found = std::find_if(std::begin(kCryptocurrencies), std::end(kCryptocurrencies),
                                    [&code](const Cryptocurrency& one) { return code == one.code; });
    return found != std::end(kCryptocurrencies) ? found : nullptr;
}

std::vector<Currency> WithCryptocurrencies(std::vector<Currency> currencies) {
    for (const Cryptocurrency& one : kCryptocurrencies) currencies.push_back({one.code, Currency::Region::Crypto});
    return currencies;
}

} // namespace

bool IsCryptocurrency(const std::string& code) { return FindCryptocurrency(code) != nullptr; }

const std::vector<Currency>& Currencies() {
    using Region = Currency::Region;
    static const std::vector<Currency> currencies = WithCryptocurrencies({
            {"USD", Region::Americas},         {"CAD", Region::Americas},
            {"MXN", Region::Americas},         {"BRL", Region::Americas},
            {"ARS", Region::Americas},         {"CLP", Region::Americas},
            {"COP", Region::Americas},
            {"EUR", Region::Europe},           {"GBP", Region::Europe},
            {"CHF", Region::Europe},           {"SEK", Region::Europe},
            {"NOK", Region::Europe},           {"DKK", Region::Europe},
            {"ISK", Region::Europe},           {"PLN", Region::Europe},
            {"CZK", Region::Europe},           {"HUF", Region::Europe},
            {"RON", Region::Europe},           {"UAH", Region::Europe},
            {"TRY", Region::Europe},           {"RUB", Region::Europe},
            {"JPY", Region::AsiaPacific},      {"CNY", Region::AsiaPacific},
            {"HKD", Region::AsiaPacific},      {"TWD", Region::AsiaPacific},
            {"KRW", Region::AsiaPacific},      {"INR", Region::AsiaPacific},
            {"PKR", Region::AsiaPacific},      {"SGD", Region::AsiaPacific},
            {"THB", Region::AsiaPacific},      {"VND", Region::AsiaPacific},
            {"IDR", Region::AsiaPacific},      {"MYR", Region::AsiaPacific},
            {"PHP", Region::AsiaPacific},      {"AUD", Region::AsiaPacific},
            {"NZD", Region::AsiaPacific},
            {"AED", Region::MiddleEastAfrica}, {"SAR", Region::MiddleEastAfrica},
            {"ILS", Region::MiddleEastAfrica}, {"EGP", Region::MiddleEastAfrica},
            {"MAD", Region::MiddleEastAfrica}, {"NGN", Region::MiddleEastAfrica},
            {"KES", Region::MiddleEastAfrica}, {"ZAR", Region::MiddleEastAfrica},
    });
    return currencies;
}

std::string CurrencyName(const std::string& code) {
    if (code == "USD") return Tr("US dollar");
    if (code == "CAD") return Tr("Canadian dollar");
    if (code == "MXN") return Tr("Mexican peso");
    if (code == "BRL") return Tr("Brazilian real");
    if (code == "ARS") return Tr("Argentine peso");
    if (code == "CLP") return Tr("Chilean peso");
    if (code == "COP") return Tr("Colombian peso");
    if (code == "EUR") return Tr("Euro");
    if (code == "GBP") return Tr("British pound");
    if (code == "CHF") return Tr("Swiss franc");
    if (code == "SEK") return Tr("Swedish krona");
    if (code == "NOK") return Tr("Norwegian krone");
    if (code == "DKK") return Tr("Danish krone");
    if (code == "ISK") return Tr("Icelandic króna");
    if (code == "PLN") return Tr("Polish zloty");
    if (code == "CZK") return Tr("Czech koruna");
    if (code == "HUF") return Tr("Hungarian forint");
    if (code == "RON") return Tr("Romanian leu");
    if (code == "UAH") return Tr("Ukrainian hryvnia");
    if (code == "TRY") return Tr("Turkish lira");
    if (code == "RUB") return Tr("Russian ruble");
    if (code == "JPY") return Tr("Japanese yen");
    if (code == "CNY") return Tr("Chinese yuan");
    if (code == "HKD") return Tr("Hong Kong dollar");
    if (code == "TWD") return Tr("New Taiwan dollar");
    if (code == "KRW") return Tr("South Korean won");
    if (code == "INR") return Tr("Indian rupee");
    if (code == "PKR") return Tr("Pakistani rupee");
    if (code == "SGD") return Tr("Singapore dollar");
    if (code == "THB") return Tr("Thai baht");
    if (code == "VND") return Tr("Vietnamese dong");
    if (code == "IDR") return Tr("Indonesian rupiah");
    if (code == "MYR") return Tr("Malaysian ringgit");
    if (code == "PHP") return Tr("Philippine peso");
    if (code == "AUD") return Tr("Australian dollar");
    if (code == "NZD") return Tr("New Zealand dollar");
    if (code == "AED") return Tr("UAE dirham");
    if (code == "SAR") return Tr("Saudi riyal");
    if (code == "ILS") return Tr("Israeli shekel");
    if (code == "EGP") return Tr("Egyptian pound");
    if (code == "MAD") return Tr("Moroccan dirham");
    if (code == "NGN") return Tr("Nigerian naira");
    if (code == "KES") return Tr("Kenyan shilling");
    if (code == "ZAR") return Tr("South African rand");
    const Cryptocurrency* crypto = FindCryptocurrency(code);
    return crypto ? crypto->name : std::string();
}

std::vector<std::string> ParseCurrencyCodes(const std::string& text, size_t max) {
    std::vector<std::string> codes;
    // Read as symbols are (capitals, once each), all of them: what is no code takes no place.
    for (const std::string& word : ParseStockSymbols(text, text.size())) {
        const bool code = (word.size() == 3 && WidgetSettings::IsCurrencyCode(word)) || IsCryptocurrency(word);
        if (code && codes.size() < max) codes.push_back(word);
    }
    return codes;
}

std::string CurrencyOfLocale(const std::string& tag) {
    // The language, then the region: two letters after a "-" or "_", behind a
    // script of four where there is one ("zh-Hant-TW").
    std::vector<std::string> parts(1);
    for (char c : tag) {
        if (c == '.' || c == '@') break;   // "de_DE.UTF-8", "de_DE@euro"
        if (c == '-' || c == '_') parts.emplace_back();
        else parts.back() += c;
    }
    std::string region;
    for (size_t i = 1; i < parts.size() && region.empty(); ++i) {
        if (parts[i].size() != 2) continue;
        for (char c : parts[i]) region += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }
    std::string language;
    for (char c : parts[0]) language += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

    static const std::map<std::string, std::string> regions = {
            {"US", "USD"}, {"PR", "USD"}, {"EC", "USD"}, {"SV", "USD"}, {"PA", "USD"}, {"CA", "CAD"}, {"MX", "MXN"},
            {"BR", "BRL"}, {"AR", "ARS"}, {"CL", "CLP"}, {"CO", "COP"},
            {"AT", "EUR"}, {"BE", "EUR"}, {"BG", "EUR"}, {"HR", "EUR"}, {"CY", "EUR"}, {"EE", "EUR"}, {"FI", "EUR"},
            {"FR", "EUR"}, {"DE", "EUR"}, {"GR", "EUR"}, {"IE", "EUR"}, {"IT", "EUR"}, {"LV", "EUR"}, {"LT", "EUR"},
            {"LU", "EUR"}, {"MT", "EUR"}, {"NL", "EUR"}, {"PT", "EUR"}, {"SK", "EUR"}, {"SI", "EUR"}, {"ES", "EUR"},
            {"AD", "EUR"}, {"MC", "EUR"}, {"SM", "EUR"}, {"VA", "EUR"}, {"ME", "EUR"}, {"XK", "EUR"},
            {"GB", "GBP"}, {"CH", "CHF"}, {"LI", "CHF"}, {"SE", "SEK"}, {"NO", "NOK"}, {"DK", "DKK"}, {"GL", "DKK"},
            {"FO", "DKK"}, {"IS", "ISK"}, {"PL", "PLN"}, {"CZ", "CZK"}, {"HU", "HUF"}, {"RO", "RON"}, {"UA", "UAH"},
            {"TR", "TRY"}, {"RU", "RUB"},
            {"JP", "JPY"}, {"CN", "CNY"}, {"HK", "HKD"}, {"TW", "TWD"}, {"KR", "KRW"}, {"IN", "INR"}, {"PK", "PKR"},
            {"SG", "SGD"}, {"TH", "THB"}, {"VN", "VND"}, {"ID", "IDR"}, {"MY", "MYR"}, {"PH", "PHP"}, {"AU", "AUD"},
            {"NZ", "NZD"},
            {"AE", "AED"}, {"SA", "SAR"}, {"IL", "ILS"}, {"EG", "EGP"}, {"MA", "MAD"}, {"NG", "NGN"}, {"KE", "KES"},
            {"ZA", "ZAR"},
    };
    if (const auto found = regions.find(region); found != regions.end()) return found->second;
    if (!region.empty()) return "USD";
    static const std::map<std::string, std::string> languages = {
            {"de", "EUR"}, {"fr", "EUR"}, {"es", "EUR"}, {"it", "EUR"}, {"nl", "EUR"}, {"pt", "EUR"}, {"el", "EUR"},
            {"fi", "EUR"}, {"ca", "EUR"}, {"et", "EUR"}, {"lv", "EUR"}, {"lt", "EUR"}, {"sk", "EUR"}, {"sl", "EUR"},
            {"hr", "EUR"}, {"bg", "EUR"}, {"ga", "EUR"},
            {"sv", "SEK"}, {"nb", "NOK"}, {"nn", "NOK"}, {"no", "NOK"}, {"da", "DKK"}, {"is", "ISK"}, {"pl", "PLN"},
            {"cs", "CZK"}, {"hu", "HUF"}, {"ro", "RON"}, {"uk", "UAH"}, {"tr", "TRY"}, {"ru", "RUB"}, {"ja", "JPY"},
            {"zh", "CNY"}, {"ko", "KRW"}, {"hi", "INR"}, {"th", "THB"}, {"vi", "VND"}, {"id", "IDR"}, {"ms", "MYR"},
            {"he", "ILS"},
    };
    const auto found = languages.find(language);
    return found != languages.end() ? found->second : "USD";
}

namespace {

// Quoted in dollars for one of it; every other currency as so many for a dollar.
bool QuotedInDollars(const std::string& code) {
    return code == "EUR" || code == "GBP" || code == "AUD" || code == "NZD" || IsCryptocurrency(code);
}

// "2026-12-25" -> "2026-11-25". Only to compare days with: there may be no such day.
std::string MonthBefore(const std::string& isoDay) {
    int year = std::atoi(isoDay.substr(0, 4).c_str()), month = std::atoi(isoDay.substr(5, 2).c_str()) - 1;
    if (month < 1) {
        month = 12;
        --year;
    }
    char text[32];
    std::snprintf(text, sizeof(text), "%04d-%02d", year, month);
    return text + isoDay.substr(7);
}

// How many of a currency a dollar was on each day.
struct PastDays {
    std::map<std::string, double> days;
    std::string official;      // whose they are; "" for the quote's own
    bool doubtful = false;
};

PastDays DaysForADollar(const std::string& code, const StockQuote& quote,
                        const std::vector<const OfficialRates*>& official) {
    PastDays past;
    auto forADollar = [&code](double rate) { return QuotedInDollars(code) ? 1 / rate : rate; };
    for (const OfficialRates* source : official) {
        if (!source || !source->Covers(code) || quote.day.size() != 10) continue;
        for (auto day = source->days.lower_bound(MonthBefore(quote.day));
             day != source->days.end() && day->first < quote.day; ++day) {
            const auto one = day->second.find(code), dollar = day->second.find("USD");
            if (one != day->second.end() && dollar != day->second.end()) past.days[day->first] = one->second / dollar->second;
        }
        if (past.days.empty()) continue;
        past.official = source->source;
        past.days[quote.day] = forADollar(quote.price);
        return past;
    }
    past.doubtful = quote.closesDoubtful;
    for (size_t i = 0; i < std::min(quote.closes.size(), quote.closeDays.size()); ++i) {
        if (quote.closes[i] > 0) past.days[quote.closeDays[i]] = forADollar(quote.closes[i]);
    }
    return past;
}

// The rate on a day; with `standing` the last one before it where the day has
// none (over a weekend, over a holiday). 0 for none.
double RateOn(const std::map<std::string, double>& days, const std::string& day, bool standing) {
    const auto after = days.upper_bound(day);
    if (after == days.begin()) return 0;
    const auto last = std::prev(after);
    return standing || last->first == day ? last->second : 0;
}

} // namespace

std::string CurrencySymbol(const std::string& code) {
    if (code == "USD") return {};
    if (const Cryptocurrency* crypto = FindCryptocurrency(code)) return crypto->symbol;
    return QuotedInDollars(code) ? code + "USD=X" : code + "=X";
}

CurrencyRate RateBetween(const std::string& from, const std::string& to, const StockQuote* fromQuote,
                         const StockQuote* toQuote, const std::vector<const OfficialRates*>& official) {
    // The dollar against itself: one, on any day.
    StockQuote dollar;
    dollar.ok = true;
    dollar.price = 1;
    if (from == "USD") fromQuote = &dollar;
    if (to == "USD") toQuote = &dollar;

    CurrencyRate rate;
    if (!fromQuote || !toQuote) return rate;
    rate.have = true;
    StockQuote& quote = rate.quote;
    quote.symbol = quote.currency = to;
    quote.name = CurrencyName(to);
    for (const StockQuote* one : {toQuote, fromQuote}) {
        if (one->ok && one->price > 0) continue;
        quote.error = one->error.empty() ? Tr("No price for this symbol") : one->error;
        return rate;
    }
    quote.ok = true;
    quote.source = "yahoo";
    if (from == to) {
        quote.price = 1;
        return rate;
    }
    // Multiplied where a quote is the other way round, so that the euro in
    // dollars is what was read, to the last figure.
    quote.price = 1;
    double day = 1;   // the rate against the one of the last close
    // Of a currency and a cryptocurrency, on a weekend, Friday's change is not today's.
    const bool fromCrypto = IsCryptocurrency(from), toCrypto = IsCryptocurrency(to);
    const bool mixed = fromCrypto != toCrypto;
    const std::string newest = !mixed ? std::string() : (fromCrypto ? fromQuote : toQuote)->day;
    auto times = [&](const StockQuote& one, bool over) {
        const bool stands = mixed && !one.day.empty() && one.day < newest;
        const double change = stands ? 1 : 1 + one.changePercent / 100;
        quote.price = over ? quote.price / one.price : quote.price * one.price;
        day = over ? day / change : day * change;
    };
    times(*fromQuote, !QuotedInDollars(from));
    times(*toQuote, QuotedInDollars(to));
    quote.changePercent = (day - 1) * 100;
    quote.previousClose = quote.price / day;
    quote.change = quote.price - quote.previousClose;

    // The days both have: a currency's holiday leaves its row out. A
    // cryptocurrency has every day, and the other's last rate stands until its next.
    const PastDays fromPast = DaysForADollar(from, *fromQuote, official), toPast = DaysForADollar(to, *toQuote, official);
    const std::map<std::string, double>&fromDays = fromPast.days, &toDays = toPast.days;
    quote.closesDoubtful = fromPast.doubtful || toPast.doubtful;
    for (const std::string& source : {fromPast.official, toPast.official}) {
        if (!source.empty()) rate.official.insert(source);
    }
    for (const auto& [date, one] : from == "USD" || (mixed && toCrypto) ? toDays : fromDays) {
        const double a = from == "USD" ? 1 : RateOn(fromDays, date, mixed && toCrypto);
        const double b = to == "USD" ? 1 : RateOn(toDays, date, mixed && fromCrypto);
        if (a <= 0 || b <= 0) continue;
        quote.closeDays.push_back(date);
        quote.closes.push_back(b / a);
    }
    // The two may begin their newest day an hour apart; the last is the rate as it is.
    if (mixed && !quote.closes.empty()) quote.closes.back() = quote.price;
    return rate;
}

bool ParseAmount(const std::string& text, double& amount) {
    std::string typed = text;
    // "12," on the way to "12,5".
    while (!typed.empty() && std::isspace(static_cast<unsigned char>(typed.back()))) typed.pop_back();
    if (typed.size() > 1 && (typed.back() == ',' || typed.back() == '.')) typed.pop_back();
    double value = 0;
    if (!UltraLocalisation::ParseNumber(typed, value) || !(value >= 0 && value <= WidgetSettings::kMaxAmount)) {
        return false;
    }
    amount = value;
    return true;
}

int RatePlaces(double rate) {
    const double size = std::fabs(rate);
    if (size >= 100) return 2;
    if (size >= 0.1 || size <= 0) return 4;
    return std::min(3 - static_cast<int>(std::floor(std::log10(size))), 10);
}

int AmountPlaces(const std::string& code, double amount) {
    const double size = std::fabs(amount);
    if (size > 0 && IsCryptocurrency(code)) return std::clamp(4 - static_cast<int>(std::floor(std::log10(size))), 2, 8);
    const int usual = MoneyDecimals(code);
    if (size <= 0 || size >= std::pow(10.0, -usual)) return usual;
    // Less than the smallest coin: two of its figures, not "0.00".
    return std::min(1 - static_cast<int>(std::floor(std::log10(size))), 10);
}

} // namespace UltraDesktop
