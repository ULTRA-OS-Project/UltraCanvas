// Tests/UltraStore/test_promote.cpp
// The advertisements of the store's pages, against an HTTP call that answers
// from a map: what the question carries and what it does not, the app and the
// direct kind read, the ones this client may not draw left out, the events,
// the token on the checkout, and what is kept on the machine.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "test_framework.h"
#include "fixtures.h"
#include "helpers.h"

#include "Catalog.h"
#include "Promote.h"
#include "StoreSettings.h"

#include "UltraCanvasAppSettings.h"
#include "UltraCanvasPathUtf8.h"

#include <map>

using namespace UltraStore;
using namespace ultrastore_test;

namespace {

constexpr const char* kService = "https://store.example/v1/promote";

struct FakeService {
    std::map<std::string, std::string> answers;   // "METHOD url" -> body
    std::vector<std::string> calls;
    int status = 200;
    std::string error;
    HttpCall Call() {
        return [this](const std::string& method, const std::string& url, const std::string& body) {
            calls.push_back(method + " " + url + " " + body);
            HttpReply r;
            const auto it = answers.find(method + " " + url);
            r.error = error;
            r.status = error.empty() ? (it == answers.end() ? 404 : status) : 0;
            if (it != answers.end()) r.body = it->second;
            return r;
        };
    }
};

bool Holds(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

std::string AppAd(const std::string& why = "https://store.example/promote/why/tok-1/") {
    return R"({"token":"tok-1","kind":"app","id":"org.ultraos.ultravideo","name":"UltraVideo","campaign":7,"label":"Sponsored",)"
           R"("payer":{"id":"acme","name":"Acme"},"why":["Category: Video"],"why_url":")" + why + "\"}";
}

std::string DirectAd(const std::string& open = "https://store.example/promote/go/tok-2/") {
    return R"({"token":"tok-2","kind":"direct","id":"acme.example","name":"Tripods","card":{"headline":"Tripods that stand",)"
           R"("text":"Free delivery","domain":"acme.example","picture":{"url":"https://store.example/media/p.webp","width":1200,"height":440},)"
           R"("open_url":")" + open + R"("},"campaign":8,"label":"Sponsored","payer":{"id":"acme","name":"Acme"},"why":[],)"
           R"("why_url":"https://store.example/promote/why/tok-2/"})";
}

} // namespace

TEST(the_question_carries_the_page_and_not_who_asks) {
    FakeService s;
    s.answers[std::string("POST ") + kService + "/decide"] = R"({"ads":[]})";
    AdQuestion q;
    q.place = kAdsSearch;
    q.search = "photo \"raw\"";
    q.os = "linux";
    q.results = 12;
    q.seen = {3, 9};
    q.listed = {"org.ultraos.ultrapaint"};
    const auto ads = AskForAds(std::string(kService) + "/", q, s.Call());
    REQUIRE(ads);
    REQUIRE(ads.Value().empty());
    const std::string sent = s.calls.back();
    REQUIRE(Holds(sent, R"("placement":"store-search")"));
    REQUIRE(Holds(sent, R"("q":"photo \"raw\"")"));
    REQUIRE(Holds(sent, R"("os":"linux")"));
    REQUIRE(Holds(sent, R"("results":12)"));
    REQUIRE(Holds(sent, R"("seen":[3,9])"));
    REQUIRE(Holds(sent, R"("skip":["org.ultraos.ultrapaint"])"));
    REQUIRE(Holds(sent, R"("direct":true)"));
    for (const char* no : {"token", "licence", "account", "email", "country", "listing", "category"}) REQUIRE(!Holds(sent, no));
    // A page that is no list says no count of results.
    AdQuestion home;
    home.place = kAdsHome;
    REQUIRE(AskForAds(kService, home, s.Call()));
    REQUIRE(!Holds(s.calls.back(), "results"));
    REQUIRE(!Holds(s.calls.back(), "seen"));
    REQUIRE(home.Key() != q.Key());
}

TEST(an_app_and_a_direct_advertisement_are_read) {
    FakeService s;
    s.answers[std::string("POST ") + kService + "/decide"] = "{\"ads\":[" + AppAd() + "," + DirectAd() + "]}";
    AdQuestion q;
    q.place = kAdsHome;
    const auto ads = AskForAds(kService, q, s.Call());
    REQUIRE(ads);
    REQUIRE_EQ(ads.Value().size(), size_t(2));
    const Advertisement& app = ads.Value()[0];
    REQUIRE(!app.Direct());
    REQUIRE_EQ(app.app, std::string("org.ultraos.ultravideo"));
    REQUIRE_EQ(app.token, std::string("tok-1"));
    REQUIRE_EQ(app.campaign, int64_t(7));
    REQUIRE_EQ(app.payer, std::string("Acme"));
    const Advertisement& direct = ads.Value()[1];
    REQUIRE(direct.Direct());
    REQUIRE_EQ(direct.headline, std::string("Tripods that stand"));
    REQUIRE_EQ(direct.domain, std::string("acme.example"));
    REQUIRE_EQ(direct.pictureUrl, std::string("https://store.example/media/p.webp"));
    REQUIRE_EQ(direct.openUrl, std::string("https://store.example/promote/go/tok-2/"));
}

TEST(an_advertisement_that_cannot_be_drawn_honestly_is_left_out) {
    FakeService s;
    const std::string nobody = R"({"token":"tok-3","kind":"app","id":"org.ultraos.x","campaign":9,"payer":{},"why_url":"https://store.example/promote/why/tok-3/"})";
    const std::string later = R"({"token":"tok-4","kind":"video","id":"x","campaign":10,"payer":{"name":"Acme"},"why_url":"https://store.example/promote/why/tok-4/"})";
    s.answers[std::string("POST ") + kService + "/decide"] =
        "{\"ads\":[" + nobody + "," + later + "," +                                   // nobody pays for it; a kind of a later service
        AppAd("https://elsewhere.example/why/") + "," + AppAd("") + "," +              // who pays is not one click away
        AppAd("https://store.example.evil.example/why/") + "," + AppAd("https://store.example@evil.example/why/") + "," +
        DirectAd("https://evil.example/") + "," + DirectAd("file:///etc/passwd") + "," + DirectAd() + "]}";
    AdQuestion q;
    q.place = kAdsHome;
    const auto ads = AskForAds(kService, q, s.Call());
    REQUIRE(ads);
    REQUIRE_EQ(ads.Value().size(), size_t(1));
    REQUIRE_EQ(ads.Value()[0].token, std::string("tok-2"));
}

TEST(no_answer_is_no_advertisement) {
    AdQuestion q;
    q.place = kAdsHome;
    FakeService s;
    REQUIRE(AskForAds("", q, s.Call()).Value().empty());   // a store that shows none: nobody is asked
    REQUIRE(s.calls.empty());
    REQUIRE(!AskForAds(kService, q, s.Call()));            // 404
    s.answers[std::string("POST ") + kService + "/decide"] = "<html>";
    REQUIRE(!AskForAds(kService, q, s.Call()));
    s.answers[std::string("POST ") + kService + "/decide"] = R"({"ads":"none"})";
    REQUIRE(AskForAds(kService, q, s.Call()).Value().empty());
    s.error = "could not connect";
    REQUIRE(AskForAds(kService, q, s.Call()).error.code == ErrorCode::NetworkError);
}

TEST(what_became_of_an_advertisement_is_reported) {
    FakeService s;
    s.answers[std::string("POST ") + kService + "/events"] = R"({"accepted":2})";
    const auto told = ReportAdEvents(kService, {{"tok-1", AdEvent::Shown}, {"tok-1", AdEvent::Clicked}, {"tok-1", AdEvent::Installed}}, s.Call());
    REQUIRE(told);
    REQUIRE_EQ(told.Value(), 2);
    for (const char* type : {R"("type":"shown")", R"("type":"clicked")", R"("type":"installed")"}) REQUIRE(Holds(s.calls.back(), type));
    const size_t before = s.calls.size();
    REQUIRE(ReportAdEvents(kService, {}, s.Call()));
    REQUIRE(ReportAdEvents("", {{"tok-1", AdEvent::Shown}}, s.Call()));
    REQUIRE_EQ(s.calls.size(), before);
}

TEST(a_checkout_names_the_advertisement_clicked_last) {
    FakeService s;
    s.answers["POST https://pay.example/v1/checkout"] =
        R"({"order_id":"ord1","secret":"sec1","checkout_url":"https://pay.example/pay/ord1","app":"org.ultraos.ultravideo","amount":"29.90","currency":"EUR","status":"open"})";
    REQUIRE(StartCheckout("https://pay.example", "org.ultraos.ultravideo", "", s.Call(), "", "", "", "tok-1"));
    REQUIRE(Holds(s.calls.back(), R"("promote":"tok-1")"));
    REQUIRE(StartCheckout("https://pay.example", "org.ultraos.ultravideo", "", s.Call()));
    REQUIRE(!Holds(s.calls.back(), "promote"));
}

TEST(hidden_advertisements_and_clicks_are_kept_on_the_machine) {
    StoreSettings s;
    s.HideAd(7);
    s.HideAd(8);
    s.HideAd(7);    // once
    s.HideAd(0);    // no campaign
    REQUIRE_EQ(s.hiddenAds.size(), size_t(2));
    REQUIRE(s.IsHiddenAd(7));
    REQUIRE(!s.IsHiddenAd(9));
    s.RememberAdClick({"tok-1", "org.ultraos.a", "2026-10-01"}, "2026-10-01");
    s.RememberAdClick({"tok-2", "org.ultraos.a", "2026-10-02"}, "2026-10-02");   // the last one counts
    s.RememberAdClick({"tok-3", "org.ultraos.b", "2026-10-02"}, "2026-10-02");
    REQUIRE_EQ(s.adClicks.size(), size_t(2));
    REQUIRE_EQ(s.AdClickFor("org.ultraos.a", "2026-10-09"), std::string("tok-2"));   // day 7
    REQUIRE(s.AdClickFor("org.ultraos.a", "2026-10-10").empty());                    // day 8
    REQUIRE(s.AdClickFor("org.ultraos.c", "2026-10-02").empty());

    const std::string dir = TempRoot("settings-ads");
    auto file = UltraCanvas::UltraCanvasAppSettings::AtFile(UltraCanvas::PathToUtf8(UltraCanvas::PathFromUtf8(dir) / "settings.json"));
    s.WriteTo(file);
    const StoreSettings back = StoreSettings::From(file);
    REQUIRE(back.IsHiddenAd(7) && back.IsHiddenAd(8));
    REQUIRE_EQ(back.AdClickFor("org.ultraos.b", "2026-10-03"), std::string("tok-3"));
    file.Set("ads.hidden", std::vector<std::string>{"5", "x", "-3", "99999999999999999999"});   // a file somebody edited
    REQUIRE_EQ(StoreSettings::From(file).hiddenAds.size(), size_t(1));

    s.RememberAdClick({"tok-4", "org.ultraos.c", "2026-10-20"}, "2026-10-20");   // the ones out of time go with it
    REQUIRE_EQ(s.adClicks.size(), size_t(1));
    for (int64_t campaign = 100; campaign < 400; ++campaign) s.HideAd(campaign);
    REQUIRE_EQ(s.hiddenAds.size(), StoreSettings::kMaxHiddenAds);
    REQUIRE(!s.IsHiddenAd(7));
    REQUIRE(s.IsHiddenAd(399));
}

TEST(a_catalog_names_the_advertising_service) {
    const std::string body = R"(,"publishers":[],"apps":[],"components":[]})";
    const std::string head = R"({"schema":2,"sequence":1,"generated":"2026-10-01T00:00:00Z","expires":"2030-01-01T00:00:00Z","promote_url":")";
    const auto named = ParseCatalog(head + kService + "\"" + body);
    REQUIRE(named);
    REQUIRE_EQ(named.Value().promoteUrl, std::string(kService));
    REQUIRE_EQ(ParseCatalog(SerializeCatalog(named.Value())).Value().promoteUrl, std::string(kService));
    // No address is no reason to refuse the catalog: the store shows none.
    const auto other = ParseCatalog(head + "file:///etc/passwd\"" + body);
    REQUIRE(other);
    REQUIRE(other.Value().promoteUrl.empty());
}
