// Apps/UltraStore/core/Parcels.cpp
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "Parcels.h"

#include "DataFormats/UltraCanvasJSON.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cstdlib>
#include <ctime>

using UltraCanvas::JSONValue;
using UltraCanvas::Tr;
using UltraCanvas::TrF;

namespace UltraStore {

namespace {

Result<JSONValue> Ask(const std::string& method, const std::string& storeUrl, const std::string& path, const std::string& token,
                      const std::string& body, const AccountCall& call) {
    using R = Result<JSONValue>;
    if (storeUrl.empty() || token.empty()) return R::Failure(ErrorCode::NotAvailable, Tr("Not signed in."), "signed_out");
    std::string root = storeUrl;
    while (!root.empty() && root.back() == '/') root.pop_back();
    const HttpReply reply = call(method, root + path, "Bearer " + token, body);
    if (!reply.error.empty() || reply.status == 0) return R::Failure(ErrorCode::NetworkError, Tr("The store could not be reached"), reply.error);
    UltraCanvas::JSONParseResult parse;
    const JSONValue v = UltraCanvas::JSON::Parse(reply.body, &parse);
    if (reply.status < 200 || reply.status >= 300) {
        const std::string code = parse.success && v.IsObject() ? v.Get("error").GetString() : std::string();
        return R::Failure(reply.status == 404 ? ErrorCode::NotFound : ErrorCode::NetworkError, TrF("The store answered HTTP {0}", reply.status),
                          code.empty() ? "HTTP " + std::to_string(reply.status) : code);
    }
    if (!parse.success || !v.IsObject()) return R::Failure(ErrorCode::ParseError, Tr("The store's answer is not JSON"), parse.errorMessage);
    return R::Succeed(v);
}

// A link the app may open: the browser's https and nothing else.
std::string WebLink(const std::string& url) {
    return url.rfind("https://", 0) == 0 ? url : std::string();
}

// The page of a purchase is the store's own, which a developer runs over
// http on this machine.
std::string StoreLink(const std::string& url) {
    return url.rfind("http://", 0) == 0 ? url : WebLink(url);
}

// "2026-12-27" as the person's language writes a day.
std::string DayText(const std::string& iso) {
    if (iso.size() != 10 || iso[4] != '-' || iso[7] != '-') return iso;
    std::tm day{};
    day.tm_year = std::atoi(iso.substr(0, 4).c_str()) - 1900;   // locale-ok: digits only
    day.tm_mon = std::atoi(iso.substr(5, 2).c_str()) - 1;       // locale-ok: digits only
    day.tm_mday = std::atoi(iso.substr(8, 2).c_str());          // locale-ok: digits only
    if (day.tm_year < 70 || day.tm_mon < 0 || day.tm_mon > 11 || day.tm_mday < 1 || day.tm_mday > 31) return iso;
    return UltraCanvas::UltraLocalisation::FormatDate(day, UltraCanvas::UltraLocalisation::DateStyle::Medium);
}

} // namespace

int ParcelList::Unread() const {
    return static_cast<int>(std::count_if(parcels.begin(), parcels.end(), [](const Parcel& p) { return p.unread; }));
}

Result<ParcelList> FetchParcels(const std::string& storeUrl, const std::string& token, const AccountCall& call) {
    using R = Result<ParcelList>;
    const auto answer = Ask("GET", storeUrl, "/v1/parcels", token, {}, call);
    if (!answer) return R::Failure(answer.error.code, answer.error.message, answer.error.detail);
    ParcelList list;
    list.asOf = answer.Value().Get("as_of").GetString();
    for (const JSONValue& v : answer.Value().Get("parcels").GetElements()) {
        Parcel p;
        p.id = v.Get("id").GetInteger(0);
        p.name = v.Get("name").GetString();
        p.seller = v.Get("seller").GetString();
        p.quantity = static_cast<int>(std::clamp<int64_t>(v.Get("quantity").GetInteger(1), 1, 1000000));
        p.state = v.Get("state").GetString();
        p.carrier = v.Get("carrier").GetString();
        p.tracking = v.Get("tracking").GetString();
        p.trackingUrl = WebLink(v.Get("tracking_url").GetString());
        p.paidOn = v.Get("paid_on").GetString();
        p.shippedOn = v.Get("shipped_on").GetString();
        p.deliveredOn = v.Get("delivered_on").GetString();
        p.returnRequestedOn = v.Get("return_requested_on").GetString();
        p.returnedOn = v.Get("returned_on").GetString();
        p.newsAt = v.Get("news_at").GetString();
        p.url = StoreLink(v.Get("url").GetString());
        p.unread = v.Get("unread").GetBoolean(false);
        if (p.id > 0 && !p.name.empty()) list.parcels.push_back(std::move(p));
    }
    return R::Succeed(std::move(list));
}

Result<void> MarkParcelsShown(const std::string& storeUrl, const std::string& token, const std::string& asOf, const AccountCall& call) {
    JSONValue body = JSONValue::MakeObject();
    body.Set("as_of", asOf);
    const auto answer = Ask("POST", storeUrl, "/v1/parcels/seen", token, UltraCanvas::JSON::Serialize(body), call);
    return answer ? Result<void>::Succeed() : Result<void>::Failure(answer.error.code, answer.error.message, answer.error.detail);
}

std::string ParcelSentence(const Parcel& p) {
    if (p.state == "cancelled") return Tr("Your money went back before the parcel was sent.");
    if (p.state == "returned") return TrF("Back at the seller since {0}. Your money was refunded.", DayText(p.returnedOn));
    if (!p.returnRequestedOn.empty()) return TrF("You asked for a return on {0}. The refund follows when the seller has the parcel back.", DayText(p.returnRequestedOn));
    if (p.state == "delivered") return TrF("Delivered on {0}.", DayText(p.deliveredOn));
    if (p.state == "shipped") {
        return p.carrier.empty() ? TrF("On its way since {0}.", DayText(p.shippedOn)) : TrF("On its way since {0}, with {1}.", DayText(p.shippedOn), p.carrier);
    }
    return TrF("Bought on {0}. {1} is preparing the parcel.", DayText(p.paidOn), p.seller);
}

std::string LinkHost(const std::string& url) {
    const size_t start = url.find("://");
    if (start == std::string::npos) return {};
    std::string host = url.substr(start + 3);
    host = host.substr(0, host.find_first_of("/?#"));
    if (const size_t at = host.rfind('@'); at != std::string::npos) host = host.substr(at + 1);   // never the part made to look like one
    host = host.substr(0, host.find(':'));
    return host.rfind("www.", 0) == 0 ? host.substr(4) : host;
}

} // namespace UltraStore
