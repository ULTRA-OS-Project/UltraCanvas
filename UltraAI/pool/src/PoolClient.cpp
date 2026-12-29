// UltraAI/pool/src/PoolClient.cpp
// The short calls to an Ultra AI Pool (UltraAIPool.h).
// Version: 0.1.1 - the pool's own exchanges are no use of AI by the owner (UltraAIOwnUse.h)
// Version: 0.1.0
// Last Modified: 2026-12-26
// Author: UltraAI Module

#include "PoolInternal.h"

#include "UltraAIHttpError.h"
#ifdef ULTRAAI_HAS_ULTRANET
#include "UltraAIUltraNetTransport.h"
#endif

#include <algorithm>
#include <cctype>
#include <cstdio>

namespace UltraAI {

namespace {

std::string Lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

// "2026-12-25T21:45:00Z" as seconds since 1970; 0 when it is not that.
int64_t UnixTime(const std::string& iso) {
    int year = 0, month = 0, day = 0, hour = 0, minute = 0, second = 0;
    if (std::sscanf(iso.c_str(), "%4d-%2d-%2dT%2d:%2d:%2dZ", &year, &month, &day, &hour, &minute, &second) != 6) return 0;
    if (year < 1970 || month < 1 || month > 12 || day < 1 || day > 31) return 0;
    // Days since 1970-01-01 of a Gregorian date (Howard Hinnant's algorithm).
    const int64_t y = year - (month <= 2 ? 1 : 0);
    const int64_t era = y / 400;
    const int64_t yoe = y - era * 400;
    const int64_t doy = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
    const int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return (era * 146097 + doe - 719468) * 86400 + hour * 3600 + minute * 60 + second;
}

using namespace pool_detail;

PoolDonor DonorOf(const json& j) {
    PoolDonor d;
    d.id      = Str(j, "id");
    d.name    = Str(j, "name");
    d.contact = Str(j, "contact");
    d.country = Str(j, "country");
    d.place   = Str(j, "place");
    d.status  = Str(j, "status");
    d.onMap   = Flag(j, "on_map");
    d.hasPosition = Part(j, "latitude").is_number() && Part(j, "longitude").is_number();
    d.latitude  = Num(j, "latitude");
    d.longitude = Num(j, "longitude");
    d.answers = Whole<int64_t>(Part(j, "given"), "answers");
    d.tokens  = Whole<int64_t>(Part(j, "given"), "tokens");
    d.answersToday = Whole<int64_t>(Part(j, "given_today"), "answers");
    d.tokensToday  = Whole<int64_t>(Part(j, "given_today"), "tokens");
    return d;
}

json BodyOf(const PoolDonor& d) {
    json body = {{"name", d.name}, {"contact", d.contact}, {"country", d.country}, {"place", d.place}, {"on_map", d.onMap}};
    body["latitude"]  = d.hasPosition ? json(d.latitude) : json(nullptr);
    body["longitude"] = d.hasPosition ? json(d.longitude) : json(nullptr);
    return body;
}

constexpr int kShortCallMs = 20000;

} // namespace

std::string PoolAddress(const std::string& typed, std::string* why) {
    auto refuse = [why](const char* reason) {
        if (why) *why = reason;
        return std::string();
    };
    std::string s = typed;
    s.erase(s.begin(), std::find_if(s.begin(), s.end(), [](unsigned char c) { return !std::isspace(c); }));
    s.erase(std::find_if(s.rbegin(), s.rend(), [](unsigned char c) { return !std::isspace(c); }).base(), s.end());
    if (s.empty()) return refuse("empty");
    std::string scheme = "https";
    if (const size_t at = s.find("://"); at != std::string::npos) {
        scheme = Lower(s.substr(0, at));
        s = s.substr(at + 3);
    }
    // The host (and port) is what counts: a page of the pool, pasted, is
    // the pool's address too.
    s = Lower(s.substr(0, s.find_first_of("/?#")));
    if (s.empty() || s.find('@') != std::string::npos ||
        s.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789.-_:[]") != std::string::npos) {
        return refuse("not an address");
    }
    if (scheme == "https") return "https://" + s;
    if (scheme != "http") return refuse("not an address");
    const std::string host = s[0] == '[' ? s.substr(0, s.find(']') + 1) : s.substr(0, s.find(':'));
    if (host != "localhost" && host != "127.0.0.1" && host != "[::1]") return refuse("not https");
    return "http://" + s;
}

namespace pool_detail {

std::shared_ptr<ITransport> DefaultTransport() {
#ifdef ULTRAAI_HAS_ULTRANET
    return std::make_shared<UltraNetTransport>(false);     // the pool's protocol, not a use of AI
#else
    return nullptr;
#endif
}

TransportRequest MakeRequest(const std::string& method, const std::string& url, const std::string& token,
                             const json* body, int timeoutMs) {
    TransportRequest r;
    r.method    = method;
    r.url       = url;
    r.timeoutMs = timeoutMs;
    if (!token.empty()) r.headers.push_back({"Authorization", "Bearer " + token});
    if (body) {
        r.headers.push_back({"Content-Type", "application/json"});
        // A model may stop in the middle of a character: replaced, not thrown over.
        r.body = body->dump(-1, ' ', false, json::error_handler_t::replace);
    }
    return r;
}

Error RefusalOf(int statusCode, const std::string& body) {
    Error error = MapHttpStatus(statusCode);
    const json said = json::parse(body, nullptr, false);
    const std::string words = Str(said, "error_description");
    if (!words.empty()) error.message = words;
    error.providerCode = Str(said, "error");
    return error;
}

Error Exchange(ITransport& transport, const TransportRequest& request, json& out, int* outStatus) {
    if (outStatus) *outStatus = 0;
    Error error;
    const TransportResponse response = transport.Request(request, &error);
    if (!error.IsOk()) return error;
    if (outStatus) *outStatus = response.statusCode;
    if (response.statusCode >= 400 || response.statusCode < 200) return RefusalOf(response.statusCode, response.body);
    out = json::parse(response.body, nullptr, false);
    if (response.statusCode != 204 && !out.is_object()) {
        error.code    = ErrorCode::ProviderError;
        error.message = "this is not an Ultra AI Pool";
    }
    return error;
}

} // namespace pool_detail

PoolClient::PoolClient(std::string address, std::string token, std::shared_ptr<ITransport> transport)
    : address_(PoolAddress(address)), token_(std::move(token)),
      transport_(transport ? std::move(transport) : DefaultTransport()) {}

namespace {
Error Ready(const std::string& address, const std::shared_ptr<ITransport>& transport) {
    Error error;
    if (address.empty()) {
        error.code    = ErrorCode::InvalidRequest;
        error.message = "the pool's address is not a https address";
    } else if (!transport) {
        error.code    = ErrorCode::NetworkError;
        error.message = "this build has no network";
    }
    return error;
}
} // namespace

Error PoolClient::GetCapacity(PoolCapacity& out) {
    Error error = Ready(address_, transport_);
    if (!error.IsOk()) return error;
    json j;
    error = Exchange(*transport_, MakeRequest("GET", address_ + "/v1/pool/status", "", nullptr, kShortCallMs), j);
    if (!error.IsOk()) return error;
    const json& c = Part(j, "capacity");
    if (!c.is_object()) {
        error.code    = ErrorCode::ProviderError;
        error.message = "this is not an Ultra AI Pool";
        return error;
    }
    PoolCapacity p;
    p.computers       = Whole(c, "computers");
    p.apis            = Whole(c, "apis");
    p.busy            = Whole(c, "busy");
    p.waiting         = Whole(c, "waiting");
    p.tokensPerSecond = Num(c, "tokens_per_second");
    p.memoryBytes     = Whole<uint64_t>(c, "memory_bytes");
    p.gpus            = Whole(c, "gpus");
    p.npus            = Whole(c, "npus");
    p.institutions    = Whole(j, "institutions");
    p.answersToday    = Whole<int64_t>(Part(Part(j, "given"), "today"), "answers");
    p.answersEver     = Whole<int64_t>(Part(Part(j, "given"), "ever"), "answers");
    for (const json& m : List(c, "models")) {
        p.models.push_back({Str(m, "model"), Whole(m, "offers"), Num(m, "tokens_per_second")});
    }
    auto place = [](const json& at) {
        PoolPlace out;
        out.latitude  = std::clamp(Num(at, "latitude"), -90.0, 90.0);
        out.longitude = std::clamp(Num(at, "longitude"), -180.0, 180.0);
        out.country   = Str(at, "country");
        return out;
    };
    for (const json& o : List(j, "offers")) {
        PoolPlace at = place(o);
        at.offer           = true;
        at.computers       = Whole(o, "computers");
        at.apis            = Whole(o, "apis");
        at.tokensPerSecond = Num(o, "tokens_per_second");
        p.places.push_back(std::move(at));
    }
    for (const json& u : List(j, "users")) {
        PoolPlace at = place(u);
        at.name        = Str(u, "name");
        at.kind        = Str(u, "kind");
        at.activeToday = Flag(u, "active_today");
        p.places.push_back(std::move(at));
    }
    for (const json& s : List(j, "last_day")) {
        p.lastDay.push_back({UnixTime(Str(s, "at")), Whole(s, "computers"), Whole(s, "apis"), Num(s, "tokens_per_second")});
    }
    out = std::move(p);
    return error;
}

Error PoolClient::Join(const PoolDonor& donor, const std::string& invite, PoolDonor& out, std::string& outToken) {
    Error error = Ready(address_, transport_);
    if (!error.IsOk()) return error;
    json body = BodyOf(donor);
    if (!invite.empty()) body["invite"] = invite;
    json j;
    error = Exchange(*transport_, MakeRequest("POST", address_ + "/v1/pool/donors", "", &body, kShortCallMs), j);
    if (!error.IsOk()) return error;
    const std::string token = Str(j, "token");
    if (token.empty()) {
        error.code    = ErrorCode::ProviderError;
        error.message = "this is not an Ultra AI Pool";
        return error;
    }
    outToken = token_ = token;
    out = DonorOf(Part(j, "donor"));
    return error;
}

Error PoolClient::GetDonor(PoolDonor& out) {
    Error error = Ready(address_, transport_);
    if (!error.IsOk()) return error;
    json j;
    error = Exchange(*transport_, MakeRequest("GET", address_ + "/v1/pool/donor", token_, nullptr, kShortCallMs), j);
    if (error.IsOk()) out = DonorOf(j);
    return error;
}

Error PoolClient::ChangeDonor(const PoolDonor& donor, PoolDonor& out) {
    Error error = Ready(address_, transport_);
    if (!error.IsOk()) return error;
    const json body = BodyOf(donor);
    json j;
    error = Exchange(*transport_, MakeRequest("PUT", address_ + "/v1/pool/donor", token_, &body, kShortCallMs), j);
    if (error.IsOk()) out = DonorOf(j);
    return error;
}

Error PoolClient::Leave() {
    Error error = Ready(address_, transport_);
    if (!error.IsOk()) return error;
    json j;
    return Exchange(*transport_, MakeRequest("DELETE", address_ + "/v1/pool/donor", token_, nullptr, kShortCallMs), j);
}

} // namespace UltraAI
