// Apps/UltraStore/core/Purchases.cpp
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "Purchases.h"

#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <set>

using UltraCanvas::JSONValue;
using UltraCanvas::Tr;
using UltraCanvas::TrF;

namespace UltraStore {

namespace {

constexpr int kMostPages = 100;   // of a hundred each: a service that repeats itself is not followed for ever

AccountPurchase PurchaseOf(const JSONValue& v) {
    AccountPurchase p;
    Order& o = p.order;
    o.orderId = v.Get("order_id").GetString();
    o.secret = v.Get("secret").GetString();
    o.app = v.Get("app").GetString();
    o.appName = v.Get("name").GetString();
    o.amount = v.Get("amount").GetString();
    o.currency = v.Get("currency").GetString();
    o.status = v.Get("status").GetString();
    o.paidAt = v.Get("paid_on").GetString();
    o.receiptNo = static_cast<int>(v.Get("receipt_no").GetInteger(0));
    o.licenceId = v.Get("licence_id").GetString();
    o.licence = v.Get("licence").GetString();
    o.cycle = v.Get("cycle").GetString();
    o.paidUntil = v.Get("paid_until").GetString();
    o.validUntil = v.Get("valid_until").GetString();
    o.subscriptionStatus = v.Get("subscription_status").GetString();
    o.revoked = v.Get("revoked").GetBoolean(false);
    o.revokedReason = v.Get("revoked_reason").GetString();
    p.kind = v.Get("kind").GetString();
    p.seller = v.Get("seller").GetString();
    p.quantity = static_cast<int>(std::clamp<int64_t>(v.Get("quantity").GetInteger(1), 1, 1000000));
    p.url = StoreLink(v.Get("url").GetString());
    return p;
}

} // namespace

Result<std::vector<AccountPurchase>> FetchPurchases(const std::string& storeUrl, const std::string& token, const AccountCall& call) {
    using R = Result<std::vector<AccountPurchase>>;
    std::vector<AccountPurchase> all;
    std::set<std::string> seen;
    std::string before;
    for (int page = 0; page < kMostPages; ++page) {
        const auto answer = AskAsAccount("GET", storeUrl, "/v1/purchases" + (before.empty() ? std::string() : "?before=" + before), token, {}, call);
        if (!answer) return R::Failure(answer.error.code, answer.error.message, answer.error.detail);
        for (const JSONValue& v : answer.Value().Get("purchases").GetElements()) {
            AccountPurchase p = PurchaseOf(v);
            if (!p.order.orderId.empty() && !p.order.app.empty() && seen.insert(p.order.orderId).second) all.push_back(std::move(p));
        }
        const std::string next = answer.Value().Get("next").GetString();
        // An order's id, and one of this page's: nothing else goes into the address.
        if (next.empty() || next == before || !seen.count(next)) break;
        before = next;
    }
    return R::Succeed(std::move(all));
}

Result<AccountPurchase> ClaimPurchase(const std::string& storeUrl, const std::string& token, const std::string& orderId, const std::string& secret,
                                      const AccountCall& call) {
    using R = Result<AccountPurchase>;
    JSONValue body = JSONValue::MakeObject();
    body.Set("order_id", orderId);
    body.Set("secret", secret);
    const auto answer = AskAsAccount("POST", storeUrl, "/v1/purchases", token, UltraCanvas::JSON::Serialize(body), call);
    if (!answer) return R::Failure(answer.error.code, answer.error.detail == "taken" ? Tr("This purchase is on another account.") : answer.error.message, answer.error.detail);
    return R::Succeed(PurchaseOf(answer.Value().Get("purchase")));
}

std::vector<LicenceRecord> LicencesToBring(const std::vector<LicenceRecord>& here, const std::vector<AccountPurchase>& purchases,
                                           const std::string& licenceKeyHex, const std::string& today) {
    std::vector<LicenceRecord> bring;
    if (licenceKeyHex.empty()) return bring;
    std::set<std::string> settled;   // the apps a good licence was found for
    for (const AccountPurchase& p : purchases) {
        if (p.kind != "app" || p.order.licence.empty() || p.order.revoked || settled.count(p.order.app)) continue;
        const auto verified = VerifyLicence(p.order.licence, licenceKeyHex);
        if (!verified || verified.Value().app != p.order.app || !verified.Value().ValidOn(today)) continue;
        settled.insert(p.order.app);
        const auto mine = std::find_if(here.begin(), here.end(), [&](const LicenceRecord& r) { return r.app == p.order.app; });
        if (mine != here.end() && !mine->orderSecret.empty()) {
            const auto kept = ParseLicence(mine->token);
            if (kept && kept.Value().ValidOn(today)) continue;
        }
        bring.push_back(LicenceRecordOf(p.order, verified.Value()));
    }
    return bring;
}

std::vector<LicenceRecord> LicencesNotOnAccount(const std::vector<LicenceRecord>& here, const std::vector<AccountPurchase>& purchases) {
    std::vector<LicenceRecord> out;
    for (const LicenceRecord& r : here) {
        const bool known = std::any_of(purchases.begin(), purchases.end(), [&](const AccountPurchase& p) { return p.order.orderId == r.orderId; });
        if (!known && !r.orderId.empty() && !r.orderSecret.empty()) out.push_back(r);
    }
    return out;
}

std::string PurchaseSentence(const AccountPurchase& p, const std::string& today) {
    const Order& o = p.order;
    const std::string bought = TrF("Bought on {0} for {1} {2}.", DayText(o.paidAt), o.amount, o.currency);
    if (o.status == "refunded") return bought + " " + Tr("Your money was refunded.");
    if (o.revoked || o.status == "chargeback") return bought + " " + Tr("The licence was taken back.");
    if (!o.Subscription()) return bought;
    if (!o.validUntil.empty() && o.validUntil < today) return bought + " " + TrF("The subscription ended on {0}.", DayText(o.paidUntil));
    if (o.subscriptionStatus == "cancelled") return bought + " " + TrF("Cancelled: it ends on {0}.", DayText(o.paidUntil));
    return bought + " " + TrF("Paid until {0}, then it renews.", DayText(o.paidUntil));
}

} // namespace UltraStore
