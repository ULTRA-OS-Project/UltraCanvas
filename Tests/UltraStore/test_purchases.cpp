// Tests/UltraStore/test_purchases.cpp
// What the account bought, against an HTTP call that answers from a list:
// the pages read to the end, an order put on the account, which licences
// come to this machine - checked, good today, the newest - and which stay,
// and the sentence of each purchase.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "test_framework.h"
#include "fixtures.h"
#include "helpers.h"

#include "Purchases.h"
#include "Verifier.h"

using namespace UltraStore;
using namespace ultrastore_test;

namespace {

struct FakeStore {
    int status = 200;
    std::vector<std::string> bodies;   // one answer after the other, the last again and again
    std::vector<std::string> calls;
    AccountCall Call() {
        return [this](const std::string& method, const std::string& url, const std::string& authorization, const std::string& sent) {
            HttpReply r;
            r.status = status;
            r.body = bodies.at(std::min(calls.size(), bodies.size() - 1));
            calls.push_back(method + " " + url + " [" + authorization + "] " + sent);
            return r;
        };
    }
};

std::string B64Url(const std::string& bytes) {
    static const char* alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    std::string out;
    uint32_t buffer = 0;
    int bits = 0;
    for (unsigned char c : bytes) {
        buffer = (buffer << 8) | c;
        bits += 8;
        while (bits >= 6) { bits -= 6; out += alphabet[(buffer >> bits) & 63]; }
    }
    if (bits > 0) out += alphabet[(buffer << (6 - bits)) & 63];
    return out;
}

struct Signer {
    std::vector<uint8_t> seed, pk;
    Signer() { GenerateSigningKey(seed, pk); }
    std::string Key() const { return ToHex(pk); }
    std::string Licence(const std::string& app, const std::string& order, const std::string& validUntil = "") const {
        const std::string payload = R"({"app":")" + app + R"(","issued":"2026-10-27","licence":"lic-)" + order + R"(","order":")" + order +
                                    R"(","updates":"always","v":1)" + (validUntil.empty() ? "" : R"(,"valid_until":")" + validUntil + "\"") + "}";
        const auto sig = SignCatalog(payload, seed);
        return "ULIC1." + B64Url(payload) + "." + B64Url(std::string(sig.Value().begin(), sig.Value().end()));
    }
    AccountPurchase Bought(const std::string& app, const std::string& order, const std::string& validUntil = "") const {
        AccountPurchase p;
        p.kind = "app";
        p.order.orderId = order;
        p.order.secret = "s-" + order;
        p.order.app = app;
        p.order.status = "paid";
        p.order.licenceId = "lic-" + order;
        p.order.licence = Licence(app, order, validUntil);
        return p;
    }
};

const char* const kToday = "2026-12-29";

} // namespace

TEST(the_purchases_are_read_page_by_page) {
    FakeStore store;
    store.bodies = {R"({"purchases":[{"order_id":"o-3","secret":"s","app":"org.a","name":"A","kind":"app","seller":"Acme","quantity":1,"amount":"9.90",
        "currency":"EUR","status":"paid","paid_on":"2026-12-27","receipt_no":7,"licence_id":"l","licence":"ULIC1.x","url":"https://store.example.org/pay/o-3/"},
        {"order_id":"","app":"org.none"},{"order_id":"o-2","app":"lamp","name":"Lamp","kind":"goods","quantity":2,"url":"javascript:void"}],"next":"o-2"})",
        R"({"purchases":[{"order_id":"o-2","app":"lamp"},{"order_id":"o-1","app":"org.b"}],"next":""})"};
    const auto got = FetchPurchases("https://store.example.org/", "tok", store.Call());
    REQUIRE(got);
    REQUIRE_EQ(store.calls.size(), size_t(2));
    REQUIRE_EQ(store.calls[0], std::string("GET https://store.example.org/v1/purchases [Bearer tok] "));
    REQUIRE_EQ(store.calls[1], std::string("GET https://store.example.org/v1/purchases?before=o-2 [Bearer tok] "));
    REQUIRE_EQ(got.Value().size(), size_t(3));   // none without a number, none twice
    const AccountPurchase& a = got.Value()[0];
    REQUIRE_EQ(a.order.secret + a.order.appName + a.seller + a.order.licence, std::string("sAAcmeULIC1.x"));
    REQUIRE_EQ(a.order.receiptNo, 7);
    REQUIRE_EQ(got.Value()[1].quantity, 2);
    REQUIRE(got.Value()[1].url.empty());   // a button opens it: a web address only
}

TEST(a_store_that_points_nowhere_or_round_ends_the_reading) {
    FakeStore store;
    store.bodies = {R"({"purchases":[{"order_id":"o-1","app":"a"}],"next":"o-1"})"};
    REQUIRE_EQ(FetchPurchases("https://s.example", "t", store.Call()).Value().size(), size_t(1));
    REQUIRE_EQ(store.calls.size(), size_t(2));
    store.calls.clear();
    store.bodies = {R"({"purchases":[],"next":"x&y=/../"})"};
    REQUIRE(FetchPurchases("https://s.example", "t", store.Call()).Value().empty());
    REQUIRE_EQ(store.calls.size(), size_t(1));
}

TEST(a_refusal_says_which) {
    FakeStore store;
    store.status = 403;
    store.bodies = {R"({"error":"insufficient_scope","error_description":"..."})"};
    REQUIRE_EQ(FetchPurchases("https://s.example", "t", store.Call()).error.detail, std::string("insufficient_scope"));
    REQUIRE_EQ(FetchPurchases("https://s.example", "", store.Call()).error.detail, std::string("signed_out"));
    REQUIRE_EQ(store.calls.size(), size_t(1));   // without a token nothing is asked
}

TEST(a_purchase_is_put_on_the_account) {
    FakeStore store;
    store.bodies = {R"({"purchase":{"order_id":"o-1","app":"org.a","status":"paid"}})"};
    const auto claimed = ClaimPurchase("https://s.example", "t", "o-1", "s-1", store.Call());
    REQUIRE(claimed);
    REQUIRE_EQ(claimed.Value().order.orderId, std::string("o-1"));
    REQUIRE(store.calls[0].rfind("POST https://s.example/v1/purchases [Bearer t] {", 0) == 0);
    REQUIRE(store.calls[0].find(R"("order_id":"o-1")") != std::string::npos && store.calls[0].find(R"("secret":"s-1")") != std::string::npos);
    store.status = 409;
    store.bodies = {R"({"error":"taken"})"};
    REQUIRE_EQ(ClaimPurchase("https://s.example", "t", "o-1", "s-1", store.Call()).error.message, std::string("This purchase is on another account."));
}

TEST(the_licences_this_machine_lacks_are_brought) {
    const Signer store, stranger;
    AccountPurchase goods = store.Bought("lamp", "o-9");
    goods.kind = "goods";
    AccountPurchase revoked = store.Bought("org.revoked", "o-8");
    revoked.order.revoked = true;
    AccountPurchase swapped = store.Bought("org.other", "o-7");
    swapped.order.app = "org.swapped";   // another app's licence
    const std::vector<AccountPurchase> bought = {
        goods, revoked, swapped, stranger.Bought("org.forged", "o-6"), store.Bought("org.sub", "o-5", "2026-12-01"),   // ran out
        store.Bought("org.sub", "o-4", "2027-01-30"), store.Bought("org.sub", "o-3", "2027-01-01"), store.Bought("org.app", "o-2")};
    const auto bring = LicencesToBring({}, bought, store.Key(), kToday);
    REQUIRE_EQ(bring.size(), size_t(2));
    REQUIRE_EQ(bring[0].app + " " + bring[0].orderId + " " + bring[0].orderSecret, std::string("org.sub o-4 s-o-4"));   // the newest that is good
    REQUIRE_EQ(bring[1].app + " " + bring[1].licenceId, std::string("org.app lic-o-2"));
    REQUIRE(LicencesToBring({}, bought, "", kToday).empty());   // no key: nothing is taken unchecked

    // What is here and good stays; what ran out, or cannot be kept current, is replaced.
    REQUIRE(LicencesToBring(bring, bought, store.Key(), kToday).empty());
    std::vector<LicenceRecord> here = bring;
    here[0].token = store.Licence("org.sub", "o-1", "2026-11-30");
    here[1].orderSecret.clear();
    REQUIRE_EQ(LicencesToBring(here, bought, store.Key(), kToday).size(), size_t(2));
}

TEST(what_was_bought_here_signed_out_is_named) {
    const Signer store;
    LicenceRecord mine, other, bare;
    mine.app = "org.a"; mine.orderId = "o-1"; mine.orderSecret = "s";
    other.app = "org.b"; other.orderId = "o-2"; other.orderSecret = "s";
    bare.app = "org.c"; bare.orderId = "o-3";   // nothing to prove it with
    const auto left = LicencesNotOnAccount({mine, other, bare}, {store.Bought("org.a", "o-1")});
    REQUIRE_EQ(left.size(), size_t(1));
    REQUIRE_EQ(left[0].app, std::string("org.b"));
}

TEST(the_sentence_of_a_purchase) {
    AccountPurchase p;
    p.order.amount = "9.90";
    p.order.currency = "EUR";
    p.order.paidAt = "2026-12-01";
    p.order.status = "paid";
    const std::string bought = PurchaseSentence(p, kToday);
    REQUIRE(bought.find("9.90 EUR.") != std::string::npos);
    p.order.cycle = "monthly";
    p.order.paidUntil = "2027-01-01";
    p.order.validUntil = "2027-01-08";
    REQUIRE(PurchaseSentence(p, kToday).find("then it renews") != std::string::npos);
    p.order.subscriptionStatus = "cancelled";
    REQUIRE(PurchaseSentence(p, kToday).find("Cancelled: it ends on") != std::string::npos);
    REQUIRE(PurchaseSentence(p, "2027-01-09").find("The subscription ended on") != std::string::npos);
    p.order.revoked = true;
    REQUIRE(PurchaseSentence(p, kToday).find("The licence was taken back.") != std::string::npos);
    p.order.status = "refunded";
    REQUIRE(PurchaseSentence(p, kToday).find("Your money was refunded.") != std::string::npos);
}

TEST(who_is_signed_in_is_named_in_the_header) {
    REQUIRE_EQ((AccountPerson{"Anna Kern", "anna@example.org"}.Initials()), std::string("AK"));
    REQUIRE_EQ((AccountPerson{"", "anna.kern@example.org"}.Name()), std::string("anna.kern"));
    REQUIRE_EQ((AccountPerson{"", "anna.kern@example.org"}.Initials()), std::string("AK"));
}
