// Tests/UltraCloudAdminClientTest.cpp
// UltraCloud Admin's client (Apps/UltraCloudAdmin/core) against the store's
// answers, with no network: an HTTP call that answers from what the test
// expects - who the bearer is, the figures of a range with what is not known
// in them, the plans, the hosters and their prices, each change, a refusal and a session
// that is over -, the ranges a dashboard offers, the numbers a person types
// and the settings file.
// Version: 1.0.0
// Author: UltraCanvas Framework

#include "CloudAdminClient.h"

#include "UltraCanvasPathUtf8.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

using namespace UltraCloudAdmin;

namespace {
int g_failures = 0;
void Check(bool ok, const std::string& what) {
    std::cout << (ok ? "  [ OK ] " : "  [FAIL] ") << what << "\n";
    if (!ok) ++g_failures;
}

struct Fake {
    std::vector<UltraAccount::HttpRequest> asked;
    int status = 200;
    std::string body, error;
    HttpCall Call() {
        return [this](const UltraAccount::HttpRequest& request) {
            asked.push_back(request);
            return HttpReply{status, body, error};
        };
    }
};

const char* kFigures = R"({
  "from": "2026-12-01", "to": "2026-12-20",
  "income": {"gross": "119.00", "vat": "19.00", "net": "100.00", "refunds": "2.49", "fees": "4.25", "payments": 12, "reversals": 1},
  "cost": {"total": "20.10", "complete": false}, "result": "75.65",
  "accounts": {"paying": 11, "new": 4, "left": 1}, "used_bytes": 2199023255552,
  "step": "day", "currency": "EUR", "connected": true, "recorded_since": "2026-12-05", "fees_known": true, "other_currencies": {"CHF": "9.90"},
  "now": {"accounts": 40, "paying": 11, "ending": 2, "nearly_full": 3, "over": 1, "stopped": 0, "files": 5000, "used_bytes": 2199023255552,
          "sold_bytes": 5497558138880, "monthly_gross": "119.00", "monthly_net": "100.00", "monthly_cost": null},
  "before": {"from": "2026-11-01", "to": "2026-11-20", "income": {"gross": "59.50", "vat": "9.50", "net": "50.00", "refunds": "0.00", "fees": "2.00", "payments": 6, "reversals": 0},
             "cost": {"total": "0.00", "complete": true}, "result": "48.00", "accounts": {"paying": 7, "new": 7, "left": 0}, "used_bytes": null},
  "packages": [
    {"name": "", "size": "5 GB", "gigabytes": 5.0, "paid": false, "accounts": 29, "used_bytes": 1073741824, "monthly_gross": "0.00", "monthly_net": "0.00", "monthly_cost": "0.02"},
    {"name": "Premium", "size": "1 TB", "gigabytes": 1000, "paid": true, "accounts": 11, "used_bytes": 2197949513728, "monthly_gross": "119.00", "monthly_net": "100.00", "monthly_cost": null}],
  "course": [
    {"from": "2026-12-01", "to": "2026-12-01", "net": "8.00", "fees": "0.40", "cost": "0.0061", "used_bytes": null, "paying": 7, "new": 0},
    {"from": "2026-12-02", "to": "2026-12-02", "net": "-2.09", "fees": "0.00", "cost": "1.2500", "used_bytes": 1000, "paying": 8, "new": 1}],
  "hosters": [
    {"id": 1, "name": "Cloudflare R2", "in_use": true, "priced": true, "average_bytes": 2000000000000, "writes": 1200000, "reads": 3000, "bytes_out": 5000,
     "storage": "18.00", "requests": "2.10", "traffic": "0.00", "fixed": "0.00", "total": "20.10"},
    {"id": 2, "name": "Another", "in_use": false, "priced": false, "average_bytes": 7, "writes": 0, "reads": 0, "bytes_out": 0,
     "storage": "0.00", "requests": "0.00", "traffic": "0.00", "fixed": "0.00", "total": "0.00"}]})";

const char* kPrices = R"({"currency": "EUR", "payments": {"percent": "1.5", "fixed": "0.25"}, "hosters": [
  {"id": 1, "name": "Cloudflare R2", "address": "r2.cloudflarestorage.com", "in_use": true, "kept_files": true, "prices": [
    {"id": 3, "valid_from": "2026-01-01", "currency": "USD", "gigabyte": 1000000000, "rate": "1.0704", "per_gigabyte": "0.015", "free_gigabytes": "10",
     "per_million_writes": "4.5", "free_writes": "1000000", "per_million_reads": "0.36", "free_reads": "10000000", "per_gigabyte_out": "0", "free_gigabytes_out": "0", "monthly": "0"},
    {"id": 4, "valid_from": "2027-01-01", "currency": "USD", "gigabyte": 1000000000, "rate": "1.0704", "per_gigabyte": "0.0185", "free_gigabytes": "10",
     "per_million_writes": "4.5", "free_writes": "1000000", "per_million_reads": "0.36", "free_reads": "10000000", "per_gigabyte_out": "0", "free_gigabytes_out": "0", "monthly": "0"}]}]})";

void TestRanges() {
    std::cout << "The ranges\n";
    const UCDate day(2027, 3, 31);
    Check(RangeOf(Preset::Today, day) == Range{day, day}, "today is one day");
    Check(RangeOf(Preset::Days7, day) == Range{UCDate(2027, 3, 25), day} && RangeOf(Preset::Days7, day).Days() == 7, "seven days end today");
    Check(RangeOf(Preset::Days30, day).Days() == 30, "thirty days");
    Check(RangeOf(Preset::ThisMonth, day) == Range{UCDate(2027, 3, 1), day}, "this month up to today");
    Check(RangeOf(Preset::LastMonth, day) == Range{UCDate(2027, 2, 1), UCDate(2027, 2, 28)}, "the whole month before");
    Check(RangeOf(Preset::LastMonth, UCDate(2027, 1, 5)) == Range{UCDate(2026, 12, 1), UCDate(2026, 12, 31)}, "in January that is December");
    Check(RangeOf(Preset::ThisYear, day) == Range{UCDate(2027, 1, 1), day}, "this year up to today");
    Check(RangeOf(Preset::LastYear, day) == Range{UCDate(2026, 1, 1), UCDate(2026, 12, 31)}, "the whole year before");
    Check(IsoDay(UCDate(2027, 3, 1)) == "2027-03-01" && DayOfIso("2027-03-01") == UCDate(2027, 3, 1), "a day as the service writes it, and back");
    Check(!DayOfIso("") && !DayOfIso("2027-13-01"), "what is no day is none");
    Check(!(Range{day, UCDate(2027, 3, 1)}).Valid(), "a range does not end before it begins");
}

void TestFigures() {
    std::cout << "The figures\n";
    Fake fake;
    fake.body = kFigures;
    const CloudAdminClient service("https://store.example/", "secret", fake.Call());
    const auto answer = service.GetEconomics({UCDate(2026, 12, 1), UCDate(2026, 12, 20)});
    Check(fake.asked.back().method == "GET" && fake.asked.back().authorization == "Bearer secret" &&
              fake.asked.back().url == "https://store.example/v1/storage/admin/economics?from=2026-12-01&to=2026-12-20",
          "the address, the days and the bearer");
    if (!answer) {
        Check(false, "the figures are read");
        return;
    }
    const Economics& e = answer.Value();
    Check(e.range.from == "2026-12-01" && e.range.to == "2026-12-20" && e.step == "day" && e.currency == "EUR" && e.connected && e.feesKnown, "the range");
    Check(e.range.income.net == Money::FromMinor(10000) && e.range.income.gross == Money::FromMinor(11900) && e.range.income.vat == Money::FromMinor(1900) &&
              e.range.income.refunds == Money::FromMinor(249) && e.range.income.fees == Money::FromMinor(425) && e.range.income.payments == 12 && e.range.income.reversals == 1,
          "the income to the cent");
    Check(e.range.cost == Money::FromMinor(2010) && !e.range.costComplete && e.range.result == Money::FromMinor(7565), "the cost, marked as not complete, and the result");
    Check(e.range.paying == 11 && e.range.joined == 4 && e.range.left == 1 && e.range.usedBytes == 2199023255552, "who pays, and what is stored at the end");
    Check(e.before.from == "2026-11-01" && e.before.income.net == Money::FromMinor(5000) && !e.before.usedBytes, "the range before; what nobody wrote down is not nought");
    Check(e.recordedSince == "2026-12-05", "since when it is written down");
    Check(e.otherCurrencies.size() == 1 && e.otherCurrencies[0] == Money::FromMinor(990, "CHF"), "another currency stands by itself");
    Check(e.now.accounts == 40 && e.now.paying == 11 && e.now.ending == 2 && e.now.nearlyFull == 3 && e.now.over == 1 && e.now.files == 5000 &&
              e.now.soldBytes == 5497558138880 && e.now.monthlyNet == Money::FromMinor(10000),
          "what there is now");
    Check(!e.now.monthlyCost, "a cost without a price is not known, not nought");
    Check(e.packages.size() == 2 && !e.packages[0].paid && e.packages[0].monthlyCost == Money::FromMinor(2) && e.packages[1].name == "Premium" && !e.packages[1].monthlyCost,
          "the packages");
    Check(e.course.size() == 2 && e.course[0].cost > 0.0060 && e.course[0].cost < 0.0062 && !e.course[0].usedBytes && e.course[1].net == Money::FromMinor(-209) &&
              e.course[1].usedBytes == 1000 && e.course[1].joined == 1,
          "the course: less than a cent, and a day of refunds");
    Check(e.hosters.size() == 2 && e.hosters[0].inUse && e.hosters[0].writes == 1200000 && e.hosters[0].storage == Money::FromMinor(1800) &&
              e.hosters[0].total == Money::FromMinor(2010) && !e.hosters[1].priced,
          "the cost by hoster");
    Check(!ParseEconomics("{}") && !ParseEconomics("<html>"), "what is no answer is none");
}

void TestPrices() {
    std::cout << "The hosters and their prices\n";
    Fake fake;
    fake.body = kPrices;
    const CloudAdminClient service("https://store.example", "secret", fake.Call());
    const auto prices = service.GetPrices();
    Check(prices && prices.Value().currency == "EUR" && prices.Value().payments.percent == "1.5" && prices.Value().payments.fixed == "0.25", "what the payment provider keeps");
    if (!prices || prices.Value().hosters.size() != 1 || prices.Value().hosters[0].prices.size() != 2) {
        Check(false, "a hoster with two prices");
        return;
    }
    const Hoster& hoster = prices.Value().hosters[0];
    Check(hoster.inUse && hoster.keptFiles && hoster.address == "r2.cloudflarestorage.com", "the hoster");
    Check(hoster.prices[0].id == 4 && hoster.prices[0].perGigabyte == "0.0185" && hoster.prices[1].perGigabyte == "0.015", "the latest price first");

    fake.status = 201;
    Price next = hoster.prices[0];
    next.id = 0;
    next.validFrom = "2027-03-15";
    Check(static_cast<bool>(service.SavePrice(1, next)), "a price is saved");
    const std::string sent = fake.asked.back().body;
    Check(fake.asked.back().method == "POST" && fake.asked.back().url == "https://store.example/v1/storage/admin/hosters/1/prices" &&
              sent.find("\"valid_from\":\"2027-03-15\"") != std::string::npos && sent.find("\"per_gigabyte\":\"0.0185\"") != std::string::npos &&
              sent.find("\"gigabyte\":1000000000") != std::string::npos && sent.find("\"rate\":\"1.0704\"") != std::string::npos,
          "with its day, and every number as it came");
    fake.status = 200;
    Check(service.DeletePrice(1, 3) && fake.asked.back().method == "DELETE" && fake.asked.back().url == "https://store.example/v1/storage/admin/hosters/1/prices/3",
          "a price is deleted");
    Check(service.SaveHoster(0, "Hetzner", "your-objectstorage.com") && fake.asked.back().method == "POST" &&
              fake.asked.back().url == "https://store.example/v1/storage/admin/hosters",
          "a new hoster");
    Check(service.SaveHoster(5, "Hetzner", "") && fake.asked.back().method == "PUT" && fake.asked.back().url == "https://store.example/v1/storage/admin/hosters/5",
          "another name for one");
    Check(service.DeleteHoster(5) && fake.asked.back().method == "DELETE", "a hoster is removed");
    Check(service.SavePayments({"1.4", "0.25"}) && fake.asked.back().method == "PUT" && fake.asked.back().url == "https://store.example/v1/storage/admin/payments" &&
              fake.asked.back().body.find("\"percent\":\"1.4\"") != std::string::npos,
          "what the payment provider keeps is saved");
}

const char* kPlans = R"({
  "free_gb": "5", "currency": "EUR", "chatcube_paid_mb": "2048", "chatcube_free_mb": "0", "selling": true, "plans": [
    {"id": 2, "gigabytes": 100, "title": "Basic", "name": "Basic, 100 GB", "size": "100 GB", "active": true, "state": "on_sale", "monthly": "2.49", "yearly": null,
     "starts": null, "ends": "2027-01-31", "subscribers": 7, "bought": true},
    {"id": 9, "gigabytes": 100, "title": "Basic", "name": "Basic, 100 GB", "size": "100 GB", "active": true, "state": "coming", "monthly": "2.99", "yearly": "29.90",
     "starts": "2027-02-01", "ends": null, "subscribers": 0, "bought": false}]})";

void TestPlans() {
    std::cout << "The plans\n";
    Fake fake;
    fake.body = kPlans;
    const CloudAdminClient service("https://store.example", "secret", fake.Call());
    const auto plans = service.GetPlans();
    Check(plans && fake.asked.back().url == "https://store.example/v1/storage/admin/plans" && plans.Value().selling && plans.Value().settings.freeGigabytes == "5" &&
              plans.Value().settings.currency == "EUR" && plans.Value().settings.chatcubePaid == "2048" && plans.Value().settings.chatcubeFree == "0",
          "what holds for everybody");
    if (!plans || plans.Value().plans.size() != 2) {
        Check(false, "two plans");
        return;
    }
    const Plan& now = plans.Value().plans[0];
    const Plan& next = plans.Value().plans[1];
    Check(now.id == 2 && now.title == "Basic" && now.size == "100 GB" && now.gigabytes == "100" && now.monthly == "2.49" && now.yearly.empty() && now.starts.empty() &&
              now.ends == "2027-01-31" && now.active && now.state == Plan::State::OnSale && now.subscribers == 7 && now.bought,
          "a plan with its last day");
    Check(next.state == Plan::State::Coming && next.starts == "2027-02-01" && next.ends.empty() && next.yearly == "29.90" && !next.bought, "the one that follows it");

    fake.status = 201;
    Plan made = next;
    made.id = 0;
    made.yearly.clear();
    Check(service.SavePlan(made) && fake.asked.back().method == "POST" && fake.asked.back().url == "https://store.example/v1/storage/admin/plans", "a new plan");
    const std::string sent = fake.asked.back().body;
    Check(sent.find("\"gigabytes\":\"100\"") != std::string::npos && sent.find("\"monthly\":\"2.99\"") != std::string::npos && sent.find("\"yearly\":null") != std::string::npos &&
              sent.find("\"starts\":\"2027-02-01\"") != std::string::npos && sent.find("\"ends\":null") != std::string::npos && sent.find("\"active\":true") != std::string::npos,
          "with everything of it, and null for what it has not");
    fake.status = 200;
    Check(service.SavePlan(now) && fake.asked.back().method == "PUT" && fake.asked.back().url == "https://store.example/v1/storage/admin/plans/2", "a plan is changed");
    Check(service.DeletePlan(9) && fake.asked.back().method == "DELETE" && fake.asked.back().url == "https://store.example/v1/storage/admin/plans/9", "a plan is deleted");
    Check(service.SaveSettings({"5", "EUR", "4096", "0"}) && fake.asked.back().method == "PUT" && fake.asked.back().url == "https://store.example/v1/storage/admin/settings" &&
              fake.asked.back().body.find("\"chatcube_paid_mb\":\"4096\"") != std::string::npos,
          "what holds for everybody is saved");
}

void TestOperatorAndErrors() {
    std::cout << "The operator, and what goes wrong\n";
    Fake fake;
    const CloudAdminClient service("https://store.example", "secret", fake.Call());
    fake.body = R"({"id": "4", "email": "rita@example.org", "name": "Rita", "role": "admin", "permissions": ["feedback.answer", "money.manage"], "two_factor": true})";
    auto me = service.Me();
    Check(me && me.Value().name == "Rita" && me.Value().role == "admin" && me.Value().mayChange && fake.asked.back().url == "https://store.example/v1/operators/me",
          "who manages the money changes prices");
    fake.body = R"({"id": "5", "name": "Aud", "role": "auditor", "permissions": []})";
    me = service.Me();
    Check(me && !me.Value().mayChange, "an auditor reads");
    fake.body = "{}";
    Check(!service.Me() && service.Me().error.code == "parse", "an answer that is no operator");

    fake.status = 403;
    fake.body = R"({"error": "forbidden", "error_description": "The role auditor reads the figures and changes no price"})";
    auto refused = service.SavePayments({"1", "0"});
    Check(!refused && refused.error.status == 403 && refused.error.code == "forbidden" && refused.error.message == "The role auditor reads the figures and changes no price",
          "a refusal in the service's words");
    fake.status = 401;
    fake.body = R"({"error": "unauthorized", "error_description": "The session is over: sign in again"})";
    Check(service.GetPrices().error.status == 401, "a session that is over");
    fake.status = 404;
    fake.body = "<h1>Not Found</h1>";
    Check(service.GetPrices().error.message.find("0.33.0") != std::string::npos, "a store from before these figures says so");
    fake.status = 0;
    fake.body.clear();
    fake.error = "no route";
    Check(service.GetPrices().error.code == "network", "a store that is not there");
    const size_t asked = fake.asked.size();
    const CloudAdminClient nobody("https://store.example", "", fake.Call());
    Check(nobody.GetPrices().error.status == 401 && fake.asked.size() == asked, "without a session nothing is asked");
}

void TestNumbers() {
    std::cout << "The numbers a person types\n";
    for (const std::string language : {"en", "de", "fr"}) {
        Check(NumberTyped("0.015", language) == "0.015" && NumberTyped("0,015", language) == "0.015", language + ": a price of a cent and a half is never fifteen");
        Check(NumberTyped(" 4.50 ", language) == "4.5" && NumberTyped("4,5", language) == "4.5" && NumberTyped("1.0704", language) == "1.0704", language + ": a point or a comma");
        Check(NumberTyped(NumberShown("0.0185", language), language) == "0.0185" && NumberTyped(NumberShown("10000000", language), language) == "10000000",
              language + ": what is shown is read again");
    }
    Check(NumberTyped("1,000,000", "en") == "1000000" && NumberTyped("1.000.000", "de") == "1000000" && NumberTyped("1.000", "de") == "1000", "thousands, the language's way");
    Check(NumberTyped("10000000") == "10000000" && NumberTyped("0") == "0" && NumberTyped("") == "0", "a large one, nought, and nothing");
    Check(!NumberTyped("-1") && !NumberTyped("much") && !NumberTyped(".") && !NumberTyped("1.2.3x"), "what is no price");
}

void TestSettings() {
    std::cout << "The settings\n";
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / UltraCanvas::PathFromUtf8("ultracloud-admin-t\xC3\xA4st");
    std::error_code ec;
    std::filesystem::remove_all(folder, ec);
    const std::string path = UltraCanvas::PathToUtf8(folder / "settings.json");
    CloudAdminSettings s = CloudAdminSettings::Load(path);
    Check(s.url == kDefaultServiceUrl && s.token.empty(), "without a file, the project's store");
    s.url = "https://store.example/";
    s.token = "abc";
    s.email = "rita@example.org";
    Check(s.Save(path), "saved in a folder that was not there");
    const CloudAdminSettings back = CloudAdminSettings::Load(path);
    Check(back.url == "https://store.example" && back.token == "abc" && back.email == "rita@example.org", "and read again");
#ifndef _WIN32
    const auto rights = std::filesystem::status(UltraCanvas::PathFromUtf8(path)).permissions();
    Check((rights & (std::filesystem::perms::group_all | std::filesystem::perms::others_all)) == std::filesystem::perms::none, "the user's alone");
#endif
    std::filesystem::remove_all(folder, ec);
}
} // namespace

int main() {
    TestRanges();
    TestFigures();
    TestPrices();
    TestPlans();
    TestOperatorAndErrors();
    TestNumbers();
    TestSettings();
    std::cout << (g_failures == 0 ? "All UltraCloud Admin client checks passed\n" : std::to_string(g_failures) + " checks failed\n");
    return g_failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
