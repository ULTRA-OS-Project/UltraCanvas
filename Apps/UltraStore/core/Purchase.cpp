// Apps/UltraStore/core/Purchase.cpp
// Buying through the payment service (Purchase.h).
// Version: 0.5.0 - promote on the checkout
// Version: 0.4.0 - the affiliate links: ParseAffiliateLink, RecordAffiliateLink, ref and via on the checkout
// Version: 0.3.0 - subscriptions, revoked licences, SyncLicences
// Version: 0.2.1 - the messages and the update terms through Tr
// Version: 0.2.0 - what the purchase includes, the licence file
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "Purchase.h"

#include "Verifier.h"

#include "UltraCanvasPathUtf8.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include "DataFormats/UltraCanvasJSON.h"
#include "UltraNet/UltraNetCore.h"
#include "UltraNet/UltraNetHttp.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <cctype>
#include <cstdint>
#include <cstring>

namespace UltraStore {

using UltraCanvas::Tr;
using UltraCanvas::TrC;
using UltraCanvas::TrF;

namespace {

std::string TrimSlash(std::string s) {
    while (!s.empty() && s.back() == '/') s.pop_back();
    return s;
}

std::string Encode(const std::string& text) {
    static const char* hex = "0123456789ABCDEF";
    std::string out;
    for (unsigned char c : text) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') out += static_cast<char>(c);
        else { out += '%'; out += hex[c >> 4]; out += hex[c & 15]; }
    }
    return out;
}

Result<UltraCanvas::JSONValue> Answer(const HttpReply& reply, const std::string& what) {
    using R = Result<UltraCanvas::JSONValue>;
    if (!reply.error.empty() || reply.status == 0) return R::Failure(ErrorCode::NetworkError, Tr("The payment service could not be reached"), reply.error);
    UltraCanvas::JSONParseResult parse;
    const UltraCanvas::JSONValue v = UltraCanvas::JSON::Parse(reply.body, &parse);
    if (reply.status < 200 || reply.status >= 300) {
        const std::string description = parse.success && v.IsObject() ? v.Get("error_description").GetString() : std::string();
        return R::Failure(reply.status == 404 ? ErrorCode::NotFound : ErrorCode::NetworkError,
                          description.empty() ? TrF("{0}: the payment service answered HTTP {1}", what, reply.status) : description,
                          "HTTP " + std::to_string(reply.status));
    }
    if (!parse.success || !v.IsObject()) return R::Failure(ErrorCode::ParseError, TrF("{0}: the payment service's answer is not JSON", what), parse.errorMessage);
    return R::Succeed(v);
}

Order OrderOf(const UltraCanvas::JSONValue& v) {
    Order o;
    o.orderId = v.Get("order_id").GetString();
    o.secret = v.Get("secret").GetString();
    o.checkoutUrl = v.Get("checkout_url").GetString();
    o.app = v.Get("app").GetString();
    o.appName = v.Get("app_name").GetString();
    o.amount = v.Get("amount").GetString();
    o.currency = v.Get("currency").GetString();
    o.listPrice = v.Get("list_price").GetString();
    o.code = v.Get("code").GetString();
    o.codeApplied = v.Get("code_applied").GetBoolean(false);
    o.status = v.Get("status").GetString();
    o.paidAt = v.Get("paid_at").GetString();
    o.licenceId = v.Get("licence_id").GetString();
    o.licence = v.Get("licence").GetString();
    o.receiptNo = static_cast<int>(v.Get("receipt_no").GetInteger(0));
    o.cycle = v.Get("cycle").GetString();
    o.paidUntil = v.Get("paid_until").GetString();
    o.validUntil = v.Get("valid_until").GetString();
    o.subscriptionStatus = v.Get("subscription_status").GetString();
    o.revoked = v.Get("revoked").GetBoolean(false);
    o.revokedReason = v.Get("revoked_reason").GetString();
    return o;
}

// RFC 4648 base64url without padding.
bool Base64UrlDecode(const std::string& text, std::vector<uint8_t>& out) {
    out.clear();
    uint32_t buffer = 0;
    int bits = 0;
    for (char c : text) {
        int value;
        if (c >= 'A' && c <= 'Z') value = c - 'A';
        else if (c >= 'a' && c <= 'z') value = c - 'a' + 26;
        else if (c >= '0' && c <= '9') value = c - '0' + 52;
        else if (c == '-') value = 62;
        else if (c == '_') value = 63;
        else if (c == '=') break;
        else return false;
        buffer = (buffer << 6) | static_cast<uint32_t>(value);
        bits += 6;
        if (bits >= 8) { bits -= 8; out.push_back(static_cast<uint8_t>((buffer >> bits) & 0xFF)); }
    }
    return true;
}

} // namespace

HttpCall UltraNetHttpCall(const std::string& bearerToken) {
    return [bearerToken](const std::string& method, const std::string& url, const std::string& jsonBody) {
        HttpReply out;
        if (!UltraNet_IsInitialized()) UltraNet_Initialize();
        UltraNetHttpRequest request;
        request.url = url;
        if (!bearerToken.empty()) request.headers.Set("Authorization", "Bearer " + bearerToken);
        request.method = method == "POST" ? UltraNetHttpMethod::Post : UltraNetHttpMethod::Get;
        request.options.httpsOnlyRedirects = true;
        request.options.maxReceiveSize = int64_t(1) << 20;
        if (method == "POST") {
            request.headers.Set("Content-Type", "application/json");
            request.body.assign(jsonBody.begin(), jsonBody.end());
        }
        UltraNetResponse response;
        const UltraNetResult r = UltraNet_HttpRequest(request, response);
        out.status = response.statusCode;
        out.body = response.GetBodyAsString();
        if (!r && r.code != UltraNetResultCode::HttpError) out.error = r.message.empty() ? "no answer" : r.message;
        if (!response.IsComplete()) out.error = response.transferError;
        return out;
    };
}

namespace {
// "https", "store.ultraos.eu:8443" of "https://Store.UltraOS.eu:8443/v1"; false for anything else.
bool SchemeAndHost(const std::string& url, std::string& scheme, std::string& host) {
    const size_t colon = url.find("://");
    if (colon == std::string::npos) return false;
    scheme.clear();
    for (size_t i = 0; i < colon; ++i) scheme += static_cast<char>(std::tolower(static_cast<unsigned char>(url[i])));
    size_t end = url.find_first_of("/?#", colon + 3);
    if (end == std::string::npos) end = url.size();
    host.clear();
    for (size_t i = colon + 3; i < end; ++i) host += static_cast<char>(std::tolower(static_cast<unsigned char>(url[i])));
    // No user:password@ in front of a host a token is sent to.
    return !host.empty() && host.find('@') == std::string::npos && (scheme == "https" || scheme == "http");
}

bool ThisMachine(const std::string& hostAndPort) {
    if (hostAndPort.rfind("[::1]", 0) == 0) return true;
    const std::string host = hostAndPort.substr(0, hostAndPort.find(':'));
    return host == "localhost" || host == "127.0.0.1";
}
} // namespace

bool PaymentServiceIsTheAccounts(const std::string& paymentUrl, const std::string& accountUrl) {
    std::string payScheme, payHost, accountScheme, accountHost;
    if (!SchemeAndHost(paymentUrl, payScheme, payHost) || !SchemeAndHost(accountUrl, accountScheme, accountHost)) return false;
    const bool local = ThisMachine(payHost) && ThisMachine(accountHost);
    if (!local && (payScheme != "https" || accountScheme != "https")) return false;
    if (payHost == accountHost) return true;
    // account.<domain> and store.<domain>, the domain itself two labels or more.
    const std::string accountPrefix = "account.", storePrefix = "store.";
    if (accountHost.rfind(accountPrefix, 0) != 0 || payHost.rfind(storePrefix, 0) != 0) return false;
    const std::string domain = accountHost.substr(accountPrefix.size());
    return domain == payHost.substr(storePrefix.size()) && domain.find('.') != std::string::npos && domain.find(':') == std::string::npos;
}

std::string BuyerCountry(const std::string& setting, const std::string& accountCountry, const std::string& systemCountry) {
    for (const std::string* candidate : {&setting, &accountCountry, &systemCountry}) {
        std::string country;
        for (char c : *candidate) {
            if (std::isspace(static_cast<unsigned char>(c))) continue;
            country += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        }
        if (country.size() == 2 && std::isalpha(static_cast<unsigned char>(country[0])) && std::isalpha(static_cast<unsigned char>(country[1]))) {
            return country;
        }
    }
    return {};
}

Result<Order> StartCheckout(const std::string& paymentUrl, const std::string& appId, const std::string& code, const HttpCall& http,
                            const std::string& country, const std::string& ref, const std::string& via, const std::string& promote) {
    using R = Result<Order>;
    if (paymentUrl.empty()) return R::Failure(ErrorCode::NotAvailable, Tr("The catalog names no payment service"));
    UltraCanvas::JSONValue body = UltraCanvas::JSONValue::MakeObject();
    body.Set("app", appId);
    if (!code.empty()) body.Set("code", code);
    if (!country.empty()) body.Set("country", country);
    if (!ref.empty()) body.Set("ref", ref);
    if (!via.empty()) body.Set("via", via);
    if (!promote.empty()) body.Set("promote", promote);
    const auto answer = Answer(http("POST", TrimSlash(paymentUrl) + "/v1/checkout", UltraCanvas::JSON::Serialize(body)), TrC("payment step", "checkout"));
    if (!answer) return R::Failure(answer.error.code, answer.error.message, answer.error.detail);
    Order order = OrderOf(answer.Value());
    if (order.orderId.empty() || order.secret.empty() || order.checkoutUrl.empty()) {
        return R::Failure(ErrorCode::ParseError, Tr("The payment service's order lacks its id, secret or checkout URL"));
    }
    return R::Succeed(std::move(order));
}

AffiliateLink ParseAffiliateLink(const std::string& url) {
    // ultrastore://r/<handle>[/<app>][?s=<campaign>]; the handle is letters,
    // digits, dots and underscores, the app an id, the campaign what the
    // portal keeps of it (it makes anything else a dash).
    AffiliateLink link;
    const std::string prefix = "ultrastore://r/";
    if (url.rfind(prefix, 0) != 0) return link;
    std::string rest = url.substr(prefix.size());
    if (const size_t q = rest.find('?'); q != std::string::npos) {
        const std::string query = rest.substr(q + 1);
        rest = rest.substr(0, q);
        for (size_t at = 0; at < query.size();) {
            size_t amp = query.find('&', at);
            if (amp == std::string::npos) amp = query.size();
            const std::string pair = query.substr(at, amp - at);
            if (pair.rfind("s=", 0) == 0) link.label = pair.substr(2, 32);
            at = amp + 1;
        }
    }
    while (!rest.empty() && rest.back() == '/') rest.pop_back();
    const size_t slash = rest.find('/');
    link.handle = rest.substr(0, slash);
    if (slash != std::string::npos) link.app = rest.substr(slash + 1);
    auto nameOk = [](const std::string& s, const char* extra) {
        if (s.empty() || s.size() > 64) return false;
        for (char c : s) if (!std::isalnum(static_cast<unsigned char>(c)) && !std::strchr(extra, c)) return false;
        return true;
    };
    link.ok = nameOk(link.handle, "._") && (link.app.empty() || nameOk(link.app, "._-")) && (link.label.empty() || nameOk(link.label, "._-"));
    if (!link.ok) link.handle.clear(), link.app.clear(), link.label.clear();
    return link;
}

Result<AffiliateClick> RecordAffiliateLink(const std::string& paymentUrl, const AffiliateLink& link, const HttpCall& http) {
    using R = Result<AffiliateClick>;
    if (paymentUrl.empty()) return R::Failure(ErrorCode::NotAvailable, Tr("The catalog names no payment service"));
    if (!link.ok) return R::Failure(ErrorCode::ParseError, Tr("Not an affiliate's link"));
    UltraCanvas::JSONValue body = UltraCanvas::JSONValue::MakeObject();
    body.Set("handle", link.handle);
    if (!link.app.empty()) body.Set("app", link.app);
    if (!link.label.empty()) body.Set("s", link.label);
    const auto answer = Answer(http("POST", TrimSlash(paymentUrl) + "/v1/affiliates/click", UltraCanvas::JSON::Serialize(body)), TrC("payment step", "affiliate link"));
    if (!answer) return R::Failure(answer.error.code, answer.error.message, answer.error.detail);
    const UltraCanvas::JSONValue& v = answer.Value();
    AffiliateClick click;
    click.token = v.Get("token").GetString();
    click.handle = v.Get("handle").GetString();
    click.app = v.Get("app").GetString();
    click.days = static_cast<int>(v.Get("days").GetInteger(0));
    if (click.token.empty()) return R::Failure(ErrorCode::ParseError, Tr("The payment service gave no token for the link"));
    return R::Succeed(std::move(click));
}

Result<Order> OrderStatus(const std::string& paymentUrl, const std::string& orderId, const std::string& secret, const HttpCall& http) {
    using R = Result<Order>;
    const auto answer = Answer(http("GET", TrimSlash(paymentUrl) + "/v1/orders/" + Encode(orderId) + "?secret=" + Encode(secret), ""), TrC("payment step", "order"));
    if (!answer) return R::Failure(answer.error.code, answer.error.message, answer.error.detail);
    Order order = OrderOf(answer.Value());
    order.secret = secret;
    return R::Succeed(std::move(order));
}

Result<Order> CancelSubscription(const std::string& paymentUrl, const std::string& orderId, const std::string& secret, const HttpCall& http) {
    using R = Result<Order>;
    const auto answer = Answer(http("POST", TrimSlash(paymentUrl) + "/v1/orders/" + Encode(orderId) + "/subscription/cancel?secret=" + Encode(secret), "{}"),
                               "cancel");
    if (!answer) return R::Failure(answer.error.code, answer.error.message, answer.error.detail);
    Order order = OrderOf(answer.Value());
    order.secret = secret;
    return R::Succeed(std::move(order));
}

Result<std::string> SignedDownloadUrl(const std::string& paymentUrl, const std::string& orderId, const std::string& secret,
                                      const std::string& file, const HttpCall& http) {
    using R = Result<std::string>;
    const auto answer = Answer(http("POST", TrimSlash(paymentUrl) + "/v1/orders/" + Encode(orderId) + "/download?secret=" + Encode(secret) +
                                    "&file=" + Encode(file), "{}"), TrC("payment step", "download"));
    if (!answer) return R::Failure(answer.error.code, answer.error.message, answer.error.detail);
    const std::string url = answer.Value().Get("url").GetString();
    if (url.empty()) return R::Failure(ErrorCode::ParseError, Tr("The payment service gave no download URL"));
    return R::Succeed(url);
}

std::string RestrictedFileOf(const std::string& packageUrl) {
    const size_t at = packageUrl.find("/restricted/");
    if (at == std::string::npos) return {};
    std::string file = packageUrl.substr(at + 1);
    if (const size_t q = file.find('?'); q != std::string::npos) file = file.substr(0, q);
    return file;
}

std::function<std::string(const Package&, const Component&)>
LicensedUrlSigner(SqliteRegistry& registry, std::string paymentUrl, HttpCall http) {
    SqliteRegistry* reg = &registry;
    return [reg, paymentUrl, http](const Package& package, const Component& app) -> std::string {
        if (paymentUrl.empty()) return {};
        const auto licence = reg->GetLicence(app.id);
        if (!licence) return {};
        const auto url = SignedDownloadUrl(paymentUrl, licence.Value().orderId, licence.Value().orderSecret, RestrictedFileOf(package.url), http);
        return url ? url.Value() : std::string();
    };
}

bool Licence::Covers(const std::string& releaseDate) const {
    if (releaseDate.empty() || updates.empty() || updates == "always") return true;
    if (updates == "never") return issued.empty() || releaseDate <= issued;
    if (updates == "until") return updatesUntil.empty() || releaseDate <= updatesUntil;
    return true;   // a term this store does not know: not its place to refuse
}

bool Licence::ValidOn(const std::string& day) const {
    return validUntil.empty() || day.empty() || day <= validUntil;
}

std::string Licence::UpdateTerms() const {
    if (updates == "never") return issued.empty() ? Tr("the bought version only") : TrF("the bought version only ({0})", issued);
    if (updates == "until" && !updatesUntil.empty()) return TrF("updates until {0}", updatesUntil);
    return Tr("updates included");
}

namespace {

// The token's two parts decoded; ParseError when it is not a licence.
Result<std::pair<std::vector<uint8_t>, std::vector<uint8_t>>> SplitLicence(const std::string& token) {
    using R = Result<std::pair<std::vector<uint8_t>, std::vector<uint8_t>>>;
    const std::string prefix = "ULIC1.";
    if (token.rfind(prefix, 0) != 0) return R::Failure(ErrorCode::ParseError, Tr("Not a licence"));
    const size_t dot = token.find('.', prefix.size());
    if (dot == std::string::npos) return R::Failure(ErrorCode::ParseError, Tr("Not a licence"));
    std::vector<uint8_t> payload, signature;
    if (!Base64UrlDecode(token.substr(prefix.size(), dot - prefix.size()), payload) || !Base64UrlDecode(token.substr(dot + 1), signature)) {
        return R::Failure(ErrorCode::ParseError, Tr("The licence is not base64url"));
    }
    return R::Succeed(std::make_pair(std::move(payload), std::move(signature)));
}

} // namespace

Result<Licence> ParseLicence(const std::string& token) {
    using R = Result<Licence>;
    const auto parts = SplitLicence(token);
    if (!parts) return R::Failure(parts.error.code, parts.error.message);
    const std::string bytes(parts.Value().first.begin(), parts.Value().first.end());
    UltraCanvas::JSONParseResult parse;
    const UltraCanvas::JSONValue v = UltraCanvas::JSON::Parse(bytes, &parse);
    if (!parse.success || !v.IsObject()) return R::Failure(ErrorCode::ParseError, Tr("The licence's payload is not JSON"));
    Licence l;
    l.licenceId = v.Get("licence").GetString();
    l.app = v.Get("app").GetString();
    l.orderId = v.Get("order").GetString();
    l.issued = v.Get("issued").GetString();
    l.validUntil = v.Get("valid_until").GetString();   // a subscription's licence
    l.updates = v.Get("updates").GetString();
    l.updatesUntil = v.Get("updates_until").GetString();
    if (l.licenceId.empty() || l.app.empty()) return R::Failure(ErrorCode::ParseError, Tr("The licence names no app"));
    return R::Succeed(std::move(l));
}

Result<Licence> VerifyLicence(const std::string& token, const std::string& publicKeyHex) {
    using R = Result<Licence>;
    const auto parts = SplitLicence(token);
    if (!parts) return R::Failure(parts.error.code, parts.error.message);
    std::vector<uint8_t> key;
    if (!FromHex(publicKeyHex, key) || key.size() != 32) return R::Failure(ErrorCode::InvalidArgument, Tr("The licence key is not a 32-byte hex public key"));
    const std::string bytes(parts.Value().first.begin(), parts.Value().first.end());
    if (const auto ok = VerifyCatalogSignature(bytes, parts.Value().second, {key}); !ok) {
        return R::Failure(ErrorCode::SignatureInvalid, Tr("The licence is not signed by the store's licence key"), ok.error.detail);
    }
    return ParseLicence(token);
}

std::string LicenceFilePath(const std::string& storeRootUtf8, const std::string& appId) {
    return UltraCanvas::PathToUtf8(UltraCanvas::PathFromUtf8(storeRootUtf8) / "apps" / UltraCanvas::PathFromUtf8(appId) / kLicenceFileName);
}

Result<void> WriteLicenceFile(const std::string& path, const std::string& token) {
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path file = UltraCanvas::PathFromUtf8(path);
    fs::create_directories(file.parent_path(), ec);
    const fs::path tmp = file.parent_path() / UltraCanvas::PathFromUtf8(std::string(kLicenceFileName) + ".tmp");
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) return Result<void>::Failure(ErrorCode::IoError, Tr("The licence file could not be written"), path);
        out << token << "\n";
    }
    fs::rename(tmp, file, ec);
    if (ec) return Result<void>::Failure(ErrorCode::IoError, Tr("The licence file could not be written"), path);
    return Result<void>::Succeed();
}

std::string FindLicenceFile(const std::string& pathUtf8) {
    namespace fs = std::filesystem;
    std::error_code ec;
    fs::path at = UltraCanvas::PathFromUtf8(pathUtf8);
    if (!fs::is_directory(at, ec)) at = at.parent_path();
    for (int up = 0; up < 4 && !at.empty(); ++up) {
        const fs::path candidate = at / kLicenceFileName;
        if (fs::is_regular_file(candidate, ec)) return UltraCanvas::PathToUtf8(candidate);
        if (!at.has_parent_path() || at.parent_path() == at) break;
        at = at.parent_path();
    }
    return {};
}

Result<Licence> ReadLicenceFile(const std::string& pathUtf8, const std::string& publicKeyHex) {
    using R = Result<Licence>;
    if (pathUtf8.empty()) return R::Failure(ErrorCode::NotFound, Tr("No licence file"));
    std::ifstream in(UltraCanvas::PathFromUtf8(pathUtf8), std::ios::binary);
    if (!in) return R::Failure(ErrorCode::NotFound, Tr("No licence file"), pathUtf8);
    std::string token((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    while (!token.empty() && (token.back() == '\n' || token.back() == '\r' || token.back() == ' ')) token.pop_back();
    return VerifyLicence(token, publicKeyHex);
}

LicenceRecord LicenceRecordOf(const Order& order, const Licence& licence) {
    LicenceRecord r;
    r.app = licence.app;
    r.licenceId = licence.licenceId;
    r.orderId = order.orderId;
    r.orderSecret = order.secret;
    r.token = order.licence;
    r.issuedAt = licence.issued;
    r.amount = order.amount;
    r.currency = order.currency;
    r.receiptNo = order.receiptNo;
    return r;
}

Result<LicenceSync> SyncLicences(SqliteRegistry& registry, const std::string& paymentUrl, const std::string& licenceKeyHex, const HttpCall& http) {
    using R = Result<LicenceSync>;
    if (paymentUrl.empty()) return R::Failure(ErrorCode::NotAvailable, "The catalog names no payment service");
    const auto all = registry.Licences();
    if (!all) return R::Failure(all.error.code, all.error.message, all.error.detail);
    LicenceSync sync;
    for (const LicenceRecord& record : all.Value()) {
        const auto now = OrderStatus(paymentUrl, record.orderId, record.orderSecret, http);
        if (!now) { sync.failed.emplace_back(record.app, now.error); continue; }
        const Order& order = now.Value();
        if (order.revoked || order.status == "refunded" || order.status == "chargeback") {
            if (const auto gone = registry.RemoveLicence(record.app); !gone) { sync.failed.emplace_back(record.app, gone.error); continue; }
            sync.revoked.push_back(record.app);
            continue;
        }
        if (!order.Paid() || order.licence.empty() || order.licence == record.token) continue;
        // A re-issued token: the same licence, a later day.
        if (!licenceKeyHex.empty()) {
            if (const auto verified = VerifyLicence(order.licence, licenceKeyHex); !verified) { sync.failed.emplace_back(record.app, verified.error); continue; }
        }
        LicenceRecord renewed = record;
        renewed.token = order.licence;
        if (!order.licenceId.empty()) renewed.licenceId = order.licenceId;
        if (const auto kept = registry.PutLicence(renewed); !kept) { sync.failed.emplace_back(record.app, kept.error); continue; }
        sync.renewed.push_back(record.app);
    }
    return R::Succeed(std::move(sync));
}

} // namespace UltraStore
