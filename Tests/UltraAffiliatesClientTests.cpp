// Tests/UltraAffiliatesClientTests.cpp
// The client of the store's affiliate programme (Apps/UltraAffiliates/core/
// AffiliateClient.h), against a store answered from a table: what it asks
// and with which token, what it makes of the programme, a profile, the
// numbers, a payout and of a refusal with its fields, a link with its
// campaign and the address and the name of its QR code. Nothing here touches
// the network; the service's own side is tested in
// Server/UltraStorePortal/tests/test_affiliate_api.py.
//
// Self-contained: no test framework, no window.
//
// Author: UltraCanvas Framework / ULTRA OS
#include "../Apps/UltraAffiliates/core/AffiliateClient.h"

#include <cstdio>
#include <functional>
#include <string>
#include <vector>

using namespace UltraAffiliates;

static int g_failures = 0;
static int g_checks = 0;

static void Check(bool condition, const std::string& what) {
    ++g_checks;
    if (!condition) {
        ++g_failures;
        std::printf("  FAIL: %s\n", what.c_str());
    }
}

static const std::string kStore = "https://store.ultraos.example";

// A store that gives one answer, with everything asked written down.
struct FakeStore {
    std::vector<UltraAccount::HttpRequest> asked;
    HttpReply reply{200, "{}", ""};

    Client Make(const std::string& root = kStore) {
        return Client(root, [this](const UltraAccount::HttpRequest& request) {
            asked.push_back(request);
            return reply;
        });
    }
    const UltraAccount::HttpRequest& Last() const { return asked.back(); }
};

static bool Has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

static const char* kProfile = R"({"name":"Anna","email":"anna@example.org","profile":{"handle":"anna","state":"active","website":"https://anna.example",
 "channels":"A blog","legal_name":"Anna A.","vat_id":"","payout_details":"IBAN","skrill_email":"","phone":"+491701234567","phone_verified":true,
 "identity_checked":true,"identity_url":"https://store.ultraos.example/verify/","identity_by":"2027-07-01","leaving":false,"payouts_from":"2026-07-08","created":"2026-01-02","active_since":"2026-01-05","superaffiliate":"","shop_link":"https://store.ultraos.example/r/anna/",
 "join_link":"https://store.ultraos.example/affiliate/join/anna/","clicks":12,"clicks_by_product":[{"app":"org.acme.paid","product":"Paid","clicks":9},{"app":"","product":"","clicks":3}],
 "customers":2,"sums":[{"currency":"EUR","pending":"1.50","held":"0.50","next_release":"2026-07-01","next_release_amount":"0.25","balance":"30.00","payable":true,"to_pay":"0.00","paid":"12.00","vat_paid":"0.00"}],
 "recruits":[{"handle":"bert","state":"active","earned":[{"currency":"EUR","amount":"2.00"}]}],
 "sanctions":[]}})";

static void TestTheProgramme() {
    FakeStore store;
    store.reply.body = R"({"base_percent":"5","own_software_percent":"30","own_hardware_percent":"10","super_percent":"10","link_days":90,"approval_days":30,
        "holdback_percent":"5","holdback_months":6,"payout_minimum":"25.00","can_text":true,"skrill":false,"terms":"Be honest.","periods":[7,30,90,365],
        "qr_colours":["#000000","#1d4ed8"],"caption_most":48})";
    const auto got = store.Make().GetProgramme();
    Check(static_cast<bool>(got), "the programme is read");
    const Programme& p = got.Value();
    Check(p.basePercent == "5" && p.ownSoftwarePercent == "30" && p.ownHardwarePercent == "10", "what each kind of product earns");
    Check(p.linkDays == 90 && p.approvalDays == 30 && p.holdbackMonths == 6 && p.payoutMinimum == "25.00", "the days, the months and the minimum");
    Check(p.periods == std::vector<int>({7, 30, 90, 365}) && p.qrColours.size() == 2 && p.captionMost == 48 && p.canText && !p.skrill, "the lists and the switches");
    Check(store.Last().url == kStore + "/v1/affiliates/programme" && store.Last().authorization.empty(), "it is asked without a token");

    store.reply.body = R"({"base_percent":"5"})";
    const auto older = store.Make(kStore + "/").GetProgramme();
    Check(older && older.Value().ownSoftwarePercent.empty() && older.Value().ownHardwarePercent.empty(), "a store without rates of its own names none");
    Check(store.Last().url == kStore + "/v1/affiliates/programme", "a slash after the store's address does no harm");

    store.reply = HttpReply{404, R"({"error":"not_found","error_description":"There is no affiliate programme here"})", ""};
    const auto none = store.Make().GetProgramme();
    Check(!none && none.error.code == "not_found" && none.error.status == 404, "no programme is told apart");
    store.reply = HttpReply{0, "", "no route"};
    Check(store.Make().GetProgramme().error.code == "network", "a store that does not answer is the network's error");
}

static void TestTheProfile() {
    FakeStore store;
    store.reply.body = kProfile;
    const auto got = store.Make().GetMe("tok");
    Check(got && got.Value().profile.has_value(), "the profile is read");
    if (!got || !got.Value().profile) return;
    Check(Has(store.Last().authorization, "tok") && store.Last().method == "GET", "with the person's token");
    const Profile& p = *got.Value().profile;
    Check(p.handle == "anna" && p.Active() && !p.Waiting() && p.InForce() == nullptr, "who and in which state");
    Check(p.sums.size() == 1 && p.sums[0].balance.Minor() == 3000 && p.sums[0].balance.Currency() == "EUR" && p.sums[0].payable, "the money is exact, in its currency");
    Check(p.identityChecked && p.identityUrl == "https://store.ultraos.example/verify/" && p.identityBy == "2027-07-01", "where UltraVerify checks them, and until when they are asked");
    Check(p.payoutsFrom == "2026-07-08", "the day payouts are made again after the details changed");
    Check(p.clicksByProduct.size() == 2 && p.clicksByProduct[1].app.empty() && p.recruits.size() == 1 && p.recruits[0].earned[0].Minor() == 200, "clicks and recruits");

    store.reply.body = R"({"name":"Carl","email":"carl@example.org","profile":null})";
    const auto nobody = store.Make().GetMe("tok");
    Check(nobody && !nobody.Value().profile, "somebody who has not applied has no profile");

    store.reply = HttpReply{403, R"({"error":"insufficient_scope","error_description":"Sign in once more"})", ""};
    Check(store.Make().GetMe("tok").error.code == "insufficient_scope", "a sign-in without the scope is told apart");
    store.reply = HttpReply{502, "<html>Bad gateway</html>", ""};
    const auto broken = store.Make().GetMe("tok");
    Check(!broken && broken.error.status == 502 && !Has(broken.error.message, "<html>"), "a page in place of an answer is no message for a person");
}

static void TestApplyingAndChanging() {
    FakeStore store;
    store.reply = HttpReply{400, R"({"error":"invalid","error_description":"handle: taken","fields":{"handle":{"code":"taken","message":"That name is taken"}}})", ""};
    Application a;
    a.handle = "anna";
    a.phone = "+491701234567";
    a.acceptTerms = true;
    FieldErrors wrong;
    const auto refused = store.Make().Apply("tok", a, &wrong);
    Check(!refused && refused.error.code == "invalid" && wrong.count("handle") == 1 && wrong["handle"].code == "taken", "a refusal names the field and why");
    Check(store.Last().method == "POST" && Has(store.Last().body, "\"handle\"") && !Has(store.Last().body, "\"website\""), "what is empty is not sent when applying");

    store.reply = HttpReply{200, kProfile, ""};
    Details d;
    d.website = "";
    Check(static_cast<bool>(store.Make().Change("tok", d)), "the details are changed");
    Check(store.Last().method == "PUT" && Has(store.Last().body, "\"website\"") && !Has(store.Last().body, "skrill"), "an emptied field is sent, Skrill only where there is one");

    store.reply = HttpReply{400, R"({"error":"wrong_code","error_description":"No"})", ""};
    Check(store.Make().ConfirmPhone("tok", "123456").error.code == "wrong_code", "a wrong code is told apart");
}

static void TestTheNumbersAndTheMoney() {
    FakeStore store;
    store.reply.body = R"({"days":30,"since":"2026-11-26","clicks":40,"sales":3,"customers":1,"earned":[{"currency":"EUR","amount":"9.00"}],
        "campaigns":[{"label":"spring","clicks":10,"sales":1,"earned":[{"currency":"EUR","amount":"3.00"}]}],
        "products":[{"product":"Notes","sales":3,"earned":[{"currency":"EUR","amount":"9.00"}]}],
        "chart":[{"currency":"EUR","weeks":[{"from":"2026-11-23","links":"3.00","customers":"1.00","share":"0.50","total":"4.50"}]}]})";
    const auto numbers = store.Make().GetNumbers("tok", 30);
    Check(numbers && numbers.Value().sales == 3 && numbers.Value().chart.size() == 1 && numbers.Value().chart[0].weeks[0].total.Minor() == 450, "the numbers of a period");
    Check(Has(store.Last().url, "/v1/affiliates/me/numbers?days=30"), "of the period asked for");

    store.reply.body = R"({"items":[],"total":0})";
    store.Make().Commissions("tok", 25, 25);
    Check(Has(store.Last().url, "offset=25") && Has(store.Last().url, "limit=25"), "a page of commissions");
    store.reply.body = R"({"items":[{"id":7,"state":"pending","amount":"89.90","currency":"EUR","approve_after":"2027-02-25","awaits_delivery":true},
        {"id":6,"state":"pending","amount":"8.98","currency":"EUR","approve_after":"2027-01-26"}],"total":2})";
    const auto waiting = store.Make().Commissions("tok", 25, 0);
    Check(waiting && waiting.Value().items.size() == 2 && waiting.Value().items[0].awaitsDelivery && !waiting.Value().items[1].awaitsDelivery &&
          waiting.Value().items[1].approveAfter == "2027-01-26", "a commission that waits for a parcel, and one that waits for its day");
    store.reply.body = R"({"items":[{"app":"org.acme.paid","name":"Paid","summary":"","publisher":"Acme","price":"10.00","currency":"EUR","pricing":"one-time","base":"5","boost":"25","total":"30","link":"https://store.ultraos.example/r/anna/org.acme.paid/"}]})";
    const auto products = store.Make().Products("tok", "a b&c");
    Check(products && products.Value().size() == 1 && products.Value()[0].total == "30" && products.Value()[0].price.Minor() == 1000, "a product and what it pays");
    Check(!Has(store.Last().url, "a b") && !Has(store.Last().url, "&c"), "what is searched for is escaped");
}

static void TestTheLinks() {
    const std::string link = kStore + "/r/anna/org.acme.paid/";
    Check(CampaignName("  Spring sale 2026! ") == "Spring-sale-2026", "a campaign's name is what a link carries");
    Check(CampaignName(std::string(80, 'x')).size() == kCampaignMost, "and no longer than the service keeps");
    Check(WithCampaign(link, "") == link && WithCampaign(link, "spring") == link + "?s=spring", "a link with its campaign, and without");
    const std::string address = QrAddress(link + "?s=spring", "png", QrLook{"#1d4ed8", "Advertising & more", 480});
    Check(address.rfind(link + "qr.png?", 0) == 0, "the code's picture is beside the link");
    Check(Has(address, "s=spring") && Has(address, "color=1d4ed8") && Has(address, "size=480") && !Has(address, "Advertising & more"), "with the campaign, the colour and an escaped caption");
    Check(!Has(QrAddress(link, "svg", QrLook{"", "", 0}), "size="), "a drawing has no size");
    const std::string name = QrFileName(link + "?s=spring", "svg");
    Check(name.size() > 4 && name.compare(name.size() - 4, 4, ".svg") == 0 && !Has(name, "/") && Has(name, "spring"), "a name to save it under");
    Check(QrFileName("https://store.example/r/anna/org.ultraos.ultravideo/?s=spring-sale-2027", "png") == "ultraaffiliates-org.ultraos.ultravideo-spring-sale-2027.png",
          "a long one in full");

    FakeStore store;
    store.reply.body = std::string("\x89PNG\r\n\0\x01", 8);
    Check(store.Make().Picture(address).Value().size() == 8, "a picture comes back byte for byte");
    store.Make().Picture("https://elsewhere.example/r/anna/qr.png");
    Check(store.Last().url == kStore + "/r/anna/qr.png", "and is asked of the store itself, whatever host its link names");
}

int main() {
    TestTheProgramme();
    TestTheProfile();
    TestApplyingAndChanging();
    TestTheNumbersAndTheMoney();
    TestTheLinks();
    std::printf("UltraAffiliatesClientTests: %d checks, %d failed\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
