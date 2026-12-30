// Apps/UltraCloudAdmin/core/CloudAdminClient.cpp
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "CloudAdminClient.h"

#include "DataFormats/UltraCanvasJSON.h"
#include "UltraCanvasDataFolder.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasTextUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cmath>
#include <ctime>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
using UltraCanvas::JSONValue;
using UltraCanvas::Tr;

namespace UltraCloudAdmin {

namespace {

std::string TrimSlash(std::string s) {
    while (!s.empty() && s.back() == '/') s.pop_back();
    return s;
}

std::string Serialize(const JSONValue& v) { return UltraCanvas::JSON::Serialize(v, UltraCanvas::JSONSerializeOptions()); }

std::optional<JSONValue> ParseObject(const std::string& body) {
    UltraCanvas::JSONParseResult parse;
    JSONValue v = UltraCanvas::JSON::Parse(body, &parse);
    if (!parse.success || !v.IsObject()) return std::nullopt;
    return v;
}

Error ParseError() { return Error{"parse", Tr("The service's answer could not be read"), 0}; }

Money Amount(const JSONValue& v, const std::string& currency) {
    Money out = Money::Invalid(currency);
    if (!Money::TryParse(v.GetString(), out, currency, UltraCanvas::MoneyStyle::Plain)) return Money::Invalid(currency);
    return out;
}

// null is "not known", which is not nothing.
std::optional<Money> AmountIfKnown(const JSONValue& v, const std::string& currency) {
    if (!v.IsString()) return std::nullopt;
    return Amount(v, currency);
}

std::optional<int64_t> CountIfKnown(const JSONValue& v) {
    if (!v.IsNumber()) return std::nullopt;
    return v.GetInteger(0);
}

Summary SummaryOf(const JSONValue& v, const std::string& currency) {
    Summary s;
    s.from = v.Get("from").GetString();
    s.to = v.Get("to").GetString();
    const JSONValue& income = v.Get("income");
    s.income.gross = Amount(income.Get("gross"), currency);
    s.income.vat = Amount(income.Get("vat"), currency);
    s.income.net = Amount(income.Get("net"), currency);
    s.income.refunds = Amount(income.Get("refunds"), currency);
    s.income.fees = Amount(income.Get("fees"), currency);
    s.income.payments = income.Get("payments").GetInteger(0);
    s.income.reversals = income.Get("reversals").GetInteger(0);
    s.cost = Amount(v.Get("cost").Get("total"), currency);
    s.costComplete = v.Get("cost").Get("complete").GetBoolean(false);
    s.result = Amount(v.Get("result"), currency);
    const JSONValue& accounts = v.Get("accounts");
    s.paying = accounts.Get("paying").GetInteger(0);
    s.joined = accounts.Get("new").GetInteger(0);
    s.left = accounts.Get("left").GetInteger(0);
    s.usedBytes = CountIfKnown(v.Get("used_bytes"));
    return s;
}

Now NowOf(const JSONValue& v, const std::string& currency) {
    Now now;
    now.accounts = v.Get("accounts").GetInteger(0);
    now.paying = v.Get("paying").GetInteger(0);
    now.ending = v.Get("ending").GetInteger(0);
    now.nearlyFull = v.Get("nearly_full").GetInteger(0);
    now.over = v.Get("over").GetInteger(0);
    now.stopped = v.Get("stopped").GetInteger(0);
    now.files = v.Get("files").GetInteger(0);
    now.usedBytes = v.Get("used_bytes").GetInteger(0);
    now.soldBytes = v.Get("sold_bytes").GetInteger(0);
    now.monthlyGross = Amount(v.Get("monthly_gross"), currency);
    now.monthlyNet = Amount(v.Get("monthly_net"), currency);
    now.monthlyCost = AmountIfKnown(v.Get("monthly_cost"), currency);
    return now;
}

Economics EconomicsOf(const JSONValue& v) {
    Economics e;
    e.currency = v.Get("currency").GetString("EUR");
    e.range = SummaryOf(v, e.currency);
    e.before = SummaryOf(v.Get("before"), e.currency);
    e.step = v.Get("step").GetString("day");
    e.connected = v.Get("connected").GetBoolean(false);
    e.recordedSince = v.Get("recorded_since").GetString();
    e.feesKnown = v.Get("fees_known").GetBoolean(false);
    for (const auto& other : v.Get("other_currencies").GetMembers()) e.otherCurrencies.push_back(Amount(other.second, other.first));
    e.now = NowOf(v.Get("now"), e.currency);
    for (const JSONValue& row : v.Get("packages").GetElements()) {
        Package p;
        p.name = row.Get("name").GetString();
        p.size = row.Get("size").GetString();
        p.paid = row.Get("paid").GetBoolean(false);
        p.accounts = row.Get("accounts").GetInteger(0);
        p.usedBytes = row.Get("used_bytes").GetInteger(0);
        p.monthlyGross = Amount(row.Get("monthly_gross"), e.currency);
        p.monthlyNet = Amount(row.Get("monthly_net"), e.currency);
        p.monthlyCost = AmountIfKnown(row.Get("monthly_cost"), e.currency);
        e.packages.push_back(p);
    }
    for (const JSONValue& row : v.Get("course").GetElements()) {
        Step s;
        s.from = row.Get("from").GetString();
        s.to = row.Get("to").GetString();
        s.net = Amount(row.Get("net"), e.currency);
        s.fees = Amount(row.Get("fees"), e.currency);
        UltraCanvas::TryParseFloat(row.Get("cost").GetString(), s.cost);
        s.usedBytes = CountIfKnown(row.Get("used_bytes"));
        s.paying = row.Get("paying").GetInteger(0);
        s.joined = row.Get("new").GetInteger(0);
        e.course.push_back(s);
    }
    for (const JSONValue& row : v.Get("hosters").GetElements()) {
        HosterCost h;
        h.id = row.Get("id").GetInteger(0);
        h.name = row.Get("name").GetString();
        h.inUse = row.Get("in_use").GetBoolean(false);
        h.priced = row.Get("priced").GetBoolean(true);
        h.averageBytes = row.Get("average_bytes").GetInteger(0);
        h.writes = row.Get("writes").GetInteger(0);
        h.reads = row.Get("reads").GetInteger(0);
        h.bytesOut = row.Get("bytes_out").GetInteger(0);
        h.storage = Amount(row.Get("storage"), e.currency);
        h.requests = Amount(row.Get("requests"), e.currency);
        h.traffic = Amount(row.Get("traffic"), e.currency);
        h.fixed = Amount(row.Get("fixed"), e.currency);
        h.total = Amount(row.Get("total"), e.currency);
        e.hosters.push_back(h);
    }
    return e;
}

// The numbers of a price, by the names the service gives them.
struct Named {
    const char* name;
    std::string Price::*value;
};
constexpr Named kAmounts[] = {{"rate", &Price::rate},
                              {"per_gigabyte", &Price::perGigabyte},
                              {"free_gigabytes", &Price::freeGigabytes},
                              {"per_million_writes", &Price::perMillionWrites},
                              {"free_writes", &Price::freeWrites},
                              {"per_million_reads", &Price::perMillionReads},
                              {"free_reads", &Price::freeReads},
                              {"per_gigabyte_out", &Price::perGigabyteOut},
                              {"free_gigabytes_out", &Price::freeGigabytesOut},
                              {"monthly", &Price::monthly}};

Hoster HosterOf(const JSONValue& v) {
    Hoster h;
    h.id = v.Get("id").GetInteger(0);
    h.name = v.Get("name").GetString();
    h.address = v.Get("address").GetString();
    h.inUse = v.Get("in_use").GetBoolean(false);
    h.keptFiles = v.Get("kept_files").GetBoolean(false);
    for (const JSONValue& row : v.Get("prices").GetElements()) {
        Price p;
        p.id = row.Get("id").GetInteger(0);
        p.validFrom = row.Get("valid_from").GetString();
        p.currency = row.Get("currency").GetString();
        p.gigabyte = row.Get("gigabyte").GetInteger(p.gigabyte);
        for (const Named& amount : kAmounts) p.*amount.value = row.Get(amount.name).GetString("0");
        h.prices.push_back(p);
    }
    std::sort(h.prices.begin(), h.prices.end(), [](const Price& a, const Price& b) { return a.validFrom > b.validFrom; });
    return h;
}

Plan PlanOf(const JSONValue& v) {
    Plan p;
    p.id = v.Get("id").GetInteger(0);
    p.title = v.Get("title").GetString();
    p.size = v.Get("size").GetString();
    p.gigabytes = std::to_string(v.Get("gigabytes").GetInteger(0));
    p.monthly = v.Get("monthly").GetString();
    p.yearly = v.Get("yearly").GetString();
    p.starts = v.Get("starts").GetString();
    p.ends = v.Get("ends").GetString();
    p.active = v.Get("active").GetBoolean(false);
    p.subscribers = v.Get("subscribers").GetInteger(0);
    p.bought = v.Get("bought").GetBoolean(false);
    const std::string state = v.Get("state").GetString();
    p.state = state == "coming" ? Plan::State::Coming : state == "over" ? Plan::State::Over : state == "off" ? Plan::State::Off
              : state == "too_small" ? Plan::State::TooSmall : Plan::State::OnSale;
    return p;
}

// "" is none, for the service: null.
JSONValue TextOrNull(const std::string& text) { return text.empty() ? JSONValue() : JSONValue(text); }

std::string HosterPath(int64_t id) { return "/v1/storage/admin/hosters/" + std::to_string(id); }
std::string PlanPath(int64_t id) { return "/v1/storage/admin/plans/" + std::to_string(id); }

} // namespace

// ===========================================================================
// The range
// ===========================================================================
UCDate TodayUtc() { return UCDate::FromOrdinal(static_cast<long>(std::time(nullptr) / 86400)); }

Range RangeOf(Preset preset, const UCDate& today) {
    const UCDate month(today.year, today.month, 1);
    switch (preset) {
        case Preset::Today: return {today, today};
        case Preset::Days7: return {today.AddDays(-6), today};
        case Preset::Days30: return {today.AddDays(-29), today};
        case Preset::ThisMonth: return {month, today};
        case Preset::LastMonth: return {month.AddMonths(-1), month.AddDays(-1)};
        case Preset::ThisYear: return {UCDate(today.year, 1, 1), today};
        case Preset::LastYear: return {UCDate(today.year - 1, 1, 1), UCDate(today.year - 1, 12, 31)};
    }
    return {month, today};
}

std::string IsoDay(const UCDate& day) { return day.Format("yyyy-MM-dd"); }

std::optional<UCDate> DayOfIso(const std::string& iso) {
    UCDate day;
    if (!UCDate::Parse(iso, "yyyy-MM-dd", day) || !day.IsValid()) return std::nullopt;
    return day;
}

// ===========================================================================
// The client
// ===========================================================================
std::optional<Economics> ParseEconomics(const std::string& json) {
    const std::optional<JSONValue> v = ParseObject(json);
    if (!v || !v->Get("income").IsObject()) return std::nullopt;
    return EconomicsOf(*v);
}

CloudAdminClient::CloudAdminClient(std::string serviceUrl, std::string token, HttpCall call)
    : url_(TrimSlash(std::move(serviceUrl))), token_(std::move(token)), call_(std::move(call)) {}

Result<std::string> CloudAdminClient::Ask(const std::string& method, const std::string& path, const std::string& jsonBody) const {
    if (token_.empty()) return Result<std::string>::Fail(Error{"unauthorized", Tr("Sign in with your operator account first"), 401});
    const HttpReply reply = call_({method, url_ + path, "Bearer " + token_, jsonBody, jsonBody.empty() ? "" : "application/json"});
    if (!reply.error.empty() && reply.status == 0) return Result<std::string>::Fail(Error{"network", Tr("The service could not be reached"), 0});
    if (reply.status >= 200 && reply.status < 300) return Result<std::string>::Succeed(reply.body);
    Error error{"error", {}, reply.status};
    if (const std::optional<JSONValue> v = ParseObject(reply.body)) {
        const std::string code = v->Get("error").GetString();
        if (!code.empty()) error.code = code;
        error.message = v->Get("error_description").GetString();
    }
    // A store from before these figures has no such address.
    if (reply.status == 404 && error.message.empty()) error.message = Tr("This store has no figures of the cloud storage: its portal is older than 0.33.0");
    if (error.message.empty()) error.message = Tr("The service refused the request");
    return Result<std::string>::Fail(error);
}

Result<Done> CloudAdminClient::Change(const std::string& method, const std::string& path, const std::string& jsonBody) const {
    const Result<std::string> body = Ask(method, path, jsonBody);
    return body ? Result<Done>::Succeed(Done{}) : Result<Done>::Fail(body.error);
}

Result<Operator> CloudAdminClient::Me() const {
    const Result<std::string> body = Ask("GET", "/v1/operators/me");
    if (!body) return Result<Operator>::Fail(body.error);
    const std::optional<JSONValue> v = ParseObject(body.Value());
    if (!v || v->Get("role").GetString().empty()) return Result<Operator>::Fail(ParseError());
    Operator me;
    me.id = v->Get("id").GetString();
    me.name = v->Get("name").GetString();
    me.role = v->Get("role").GetString();
    for (const JSONValue& permission : v->Get("permissions").GetElements())
        if (permission.GetString() == "money.manage") me.mayChange = true;
    return Result<Operator>::Succeed(me);
}

Result<Economics> CloudAdminClient::GetEconomics(const Range& range) const {
    const Result<std::string> body = Ask("GET", "/v1/storage/admin/economics?from=" + IsoDay(range.from) + "&to=" + IsoDay(range.to));
    if (!body) return Result<Economics>::Fail(body.error);
    const std::optional<Economics> figures = ParseEconomics(body.Value());
    return figures ? Result<Economics>::Succeed(*figures) : Result<Economics>::Fail(ParseError());
}

Result<Prices> CloudAdminClient::GetPrices() const {
    const Result<std::string> body = Ask("GET", "/v1/storage/admin/hosters");
    if (!body) return Result<Prices>::Fail(body.error);
    const std::optional<JSONValue> v = ParseObject(body.Value());
    if (!v || !v->Get("hosters").IsArray()) return Result<Prices>::Fail(ParseError());
    Prices prices;
    prices.currency = v->Get("currency").GetString("EUR");
    prices.payments.percent = v->Get("payments").Get("percent").GetString("0");
    prices.payments.fixed = v->Get("payments").Get("fixed").GetString("0");
    for (const JSONValue& row : v->Get("hosters").GetElements()) prices.hosters.push_back(HosterOf(row));
    return Result<Prices>::Succeed(prices);
}

Result<Done> CloudAdminClient::SaveHoster(int64_t id, const std::string& name, const std::string& address) const {
    JSONValue body = JSONValue::MakeObject();
    body.Set("name", JSONValue(name));
    body.Set("address", JSONValue(address));
    return id == 0 ? Change("POST", "/v1/storage/admin/hosters", Serialize(body)) : Change("PUT", HosterPath(id), Serialize(body));
}

Result<Done> CloudAdminClient::DeleteHoster(int64_t id) const { return Change("DELETE", HosterPath(id)); }

Result<Done> CloudAdminClient::SavePrice(int64_t hoster, const Price& price) const {
    JSONValue body = JSONValue::MakeObject();
    body.Set("valid_from", JSONValue(price.validFrom));
    body.Set("currency", JSONValue(price.currency));
    body.Set("gigabyte", JSONValue(price.gigabyte));
    for (const Named& amount : kAmounts) body.Set(amount.name, JSONValue(price.*amount.value));
    return Change("POST", HosterPath(hoster) + "/prices", Serialize(body));
}

Result<Done> CloudAdminClient::DeletePrice(int64_t hoster, int64_t price) const {
    return Change("DELETE", HosterPath(hoster) + "/prices/" + std::to_string(price));
}

Result<Done> CloudAdminClient::SavePayments(const Payments& payments) const {
    JSONValue body = JSONValue::MakeObject();
    body.Set("percent", JSONValue(payments.percent));
    body.Set("fixed", JSONValue(payments.fixed));
    return Change("PUT", "/v1/storage/admin/payments", Serialize(body));
}

Result<Plans> CloudAdminClient::GetPlans() const {
    const Result<std::string> body = Ask("GET", "/v1/storage/admin/plans");
    if (!body) return Result<Plans>::Fail(body.error);
    const std::optional<JSONValue> v = ParseObject(body.Value());
    if (!v || !v->Get("plans").IsArray()) return Result<Plans>::Fail(ParseError());
    Plans plans;
    plans.settings.freeGigabytes = v->Get("free_gb").GetString("0");
    plans.settings.currency = v->Get("currency").GetString("EUR");
    plans.settings.chatcubePaid = v->Get("chatcube_paid_mb").GetString("0");
    plans.settings.chatcubeFree = v->Get("chatcube_free_mb").GetString("0");
    plans.selling = v->Get("selling").GetBoolean(false);
    for (const JSONValue& row : v->Get("plans").GetElements()) plans.plans.push_back(PlanOf(row));
    return Result<Plans>::Succeed(plans);
}

Result<Done> CloudAdminClient::SavePlan(const Plan& plan) const {
    JSONValue body = JSONValue::MakeObject();
    body.Set("title", JSONValue(plan.title));
    body.Set("gigabytes", JSONValue(plan.gigabytes));
    body.Set("monthly", TextOrNull(plan.monthly));
    body.Set("yearly", TextOrNull(plan.yearly));
    body.Set("starts", TextOrNull(plan.starts));
    body.Set("ends", TextOrNull(plan.ends));
    body.Set("active", JSONValue(plan.active));
    return plan.id == 0 ? Change("POST", "/v1/storage/admin/plans", Serialize(body)) : Change("PUT", PlanPath(plan.id), Serialize(body));
}

Result<Done> CloudAdminClient::DeletePlan(int64_t id) const { return Change("DELETE", PlanPath(id)); }

Result<Done> CloudAdminClient::SaveSettings(const CloudSettings& settings) const {
    JSONValue body = JSONValue::MakeObject();
    body.Set("free_gb", JSONValue(settings.freeGigabytes));
    body.Set("currency", JSONValue(settings.currency));
    body.Set("chatcube_paid_mb", JSONValue(settings.chatcubePaid));
    body.Set("chatcube_free_mb", JSONValue(settings.chatcubeFree));
    return Change("PUT", "/v1/storage/admin/settings", Serialize(body));
}

// ===========================================================================
// Numbers as a person types them
// ===========================================================================
std::optional<std::string> NumberTyped(const std::string& text, const std::string& language) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return "0";
    std::string typed = text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
    double value = 0;
    // "0.015" copied from a hoster's page and "0,015" typed by hand are that
    // price in every language: three digits after a nought are no thousands.
    const bool fraction = typed.size() > 2 && typed[0] == '0' && (typed[1] == '.' || typed[1] == ',') &&
                          typed.find_first_not_of("0123456789", 2) == std::string::npos;
    if (fraction) typed[1] = '.';
    if (fraction ? !UltraCanvas::TryParseFloat(typed, value) : !UltraCanvas::UltraLocalisation::ParseNumber(typed, value, language)) return std::nullopt;
    if (!std::isfinite(value) || value < 0) return std::nullopt;
    return UltraCanvas::FormatFixedClassic(value, 6);
}

std::string NumberShown(const std::string& number, const std::string& language) {
    double value = 0;
    if (!UltraCanvas::TryParseFloat(number, value)) return number;
    return UltraCanvas::UltraLocalisation::FormatNumber(value, -1, false, language);
}

// ===========================================================================
// The settings
// ===========================================================================
std::string CloudAdminSettings::DefaultPath() {
    return UltraCanvas::PathToUtf8(UltraCanvas::UltraCanvasDataFolder("UltraCloudAdmin") / "settings.json");
}

CloudAdminSettings CloudAdminSettings::Load(const std::string& pathUtf8) {
    CloudAdminSettings s;
    std::error_code ec;
    if (!fs::exists(UltraCanvas::PathFromUtf8(pathUtf8), ec)) return s;
    UltraCanvas::JSONParseResult parse;
    const JSONValue v = UltraCanvas::JSON::ParseFile(pathUtf8, &parse);
    if (!parse.success || !v.IsObject()) return s;
    if (!v.Get("url").GetString().empty()) s.url = TrimSlash(v.Get("url").GetString());
    s.token = v.Get("token").GetString();
    s.email = v.Get("email").GetString();
    return s;
}

bool CloudAdminSettings::Save(const std::string& pathUtf8) const {
    const fs::path file = UltraCanvas::PathFromUtf8(pathUtf8);
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    JSONValue v = JSONValue::MakeObject();
    v.Set("url", JSONValue(TrimSlash(url)));
    v.Set("token", JSONValue(token));
    v.Set("email", JSONValue(email));
    const fs::path temporary = UltraCanvas::PathFromUtf8(pathUtf8 + ".tmp");
    {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        if (!out) return false;
        // The user's alone before the token is in it.
        fs::permissions(temporary, fs::perms::owner_read | fs::perms::owner_write, fs::perm_options::replace, ec);
        const std::string text = Serialize(v) + "\n";
        out.write(text.data(), static_cast<std::streamsize>(text.size()));
        if (!out) return false;
    }
    fs::rename(temporary, file, ec);
    return !ec;
}

CloudAdminSettings CloudAdminSettings::WithEnvironment() const {
    CloudAdminSettings s = *this;
    const std::string url = UltraCanvas::GetEnvUtf8("ULTRACLOUD_ADMIN_URL");
    const std::string token = UltraCanvas::GetEnvUtf8("ULTRACLOUD_ADMIN_TOKEN");
    if (!url.empty()) s.url = TrimSlash(url);
    if (!token.empty()) s.token = token;
    return s;
}

} // namespace UltraCloudAdmin
