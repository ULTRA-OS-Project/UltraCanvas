// Apps/UltraStoreAdmin/core/PortalQueue.cpp
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "PortalQueue.h"

#include "DataFormats/UltraCanvasJSON.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <cctype>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>

namespace fs = std::filesystem;
using UltraCanvas::JSONValue;
using UltraCanvas::Tr;
using UltraStore::ErrorCode;
using UltraStore::HttpReply;
using UltraStore::Result;

namespace UltraStoreAdmin {

namespace {

std::optional<JSONValue> ParseObject(const std::string& body) {
    UltraCanvas::JSONParseResult parse;
    JSONValue v = UltraCanvas::JSON::Parse(body, &parse);
    if (!parse.success || !v.IsObject()) return std::nullopt;
    return v;
}

std::string Serialize(const JSONValue& v) {
    return UltraCanvas::JSON::Serialize(v, UltraCanvas::JSONSerializeOptions());
}

// "https://store.ultraos.eu:8443" of "https://Store.UltraOS.eu:8443/operator/"; "" for anything else.
std::string OriginOf(const std::string& url) {
    const size_t colon = url.find("://");
    if (colon == std::string::npos) return {};
    size_t end = url.find_first_of("/?#\\", colon + 3);
    if (end == std::string::npos) end = url.size();
    std::string out;
    for (size_t i = 0; i < end; ++i) out += static_cast<char>(std::tolower(static_cast<unsigned char>(url[i])));
    // No user:password@ in front of the host, and a host at all.
    if (out.size() <= colon + 3 || out.find('@') != std::string::npos) return {};
    return out;
}

bool IsThisMachine(const std::string& origin) {
    for (const char* host : {"http://127.0.0.1", "http://localhost", "http://[::1]"}) {
        const std::string h = host;
        if (origin == h || origin.rfind(h + ":", 0) == 0) return true;
    }
    return false;
}

// Days since 1970-01-01 of a civil date (Howard Hinnant's algorithm).
int64_t DaysFromCivil(int64_t y, unsigned m, unsigned d) {
    y -= m <= 2;
    const int64_t era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = static_cast<unsigned>(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + static_cast<int64_t>(doe) - 719468;
}

std::optional<int64_t> DayOf(const std::string& iso) {
    int y = 0;
    unsigned m = 0, d = 0;
    if (iso.size() < 10 || std::sscanf(iso.c_str(), "%4d-%2u-%2u", &y, &m, &d) != 3 || m < 1 || m > 12 || d < 1 || d > 31) return std::nullopt;
    return DaysFromCivil(y, m, d);
}

// The portal's own words for a refusal, or ours.
template <class T>
Result<T> Refused(const HttpReply& reply, const std::string& fallback) {
    if (reply.status == 0) return Result<T>::Failure(ErrorCode::NetworkError, Tr("The portal could not be reached"), reply.error);
    std::string code, message;
    if (const auto v = ParseObject(reply.body)) {
        code = v->Get("error").GetString();
        message = v->Get("error_description").GetString();
    }
    if (code.empty()) code = "HTTP " + std::to_string(reply.status);
    return Result<T>::Failure(reply.status == 404 ? ErrorCode::NotFound : ErrorCode::NotAvailable, message.empty() ? fallback : message, code);
}

} // namespace

int WaitingList::Yours() const {
    int n = 0;
    for (const WaitingGroup& g : groups)
        if (g.yours) n += g.count;
    return n;
}

Result<WaitingList> ParseWaiting(const std::string& json) {
    const auto v = ParseObject(json);
    if (!v || !v->Get("groups").IsArray())
        return Result<WaitingList>::Failure(ErrorCode::ParseError, Tr("The portal's answer could not be read"));
    WaitingList out;
    out.url = v->Get("url").GetString();
    for (const JSONValue& g : v->Get("groups").GetElements()) {
        WaitingGroup group;
        group.kind = g.Get("kind").GetString();
        group.name = g.Get("name").GetString();
        group.count = static_cast<int>(g.Get("count").GetInteger(0));
        group.oldest = g.Get("oldest").GetString();
        group.yours = g.Get("yours").GetBoolean(false);
        group.url = g.Get("url").GetString();
        for (const JSONValue& i : g.Get("items").GetElements()) {
            WaitingItem item;
            item.id = i.Get("id").GetString();
            item.title = i.Get("title").GetString();
            item.by = i.Get("by").GetString();
            item.since = i.Get("since").GetString();
            item.url = i.Get("url").GetString();
            if (!item.id.empty()) group.items.push_back(std::move(item));
        }
        if (group.count < 0) group.count = 0;
        out.count += group.count;
        out.groups.push_back(std::move(group));
    }
    for (const JSONValue& n : v->Get("notices").GetElements())
        out.notices.push_back({n.Get("kind").GetString(), n.Get("text").GetString(), n.Get("url").GetString()});
    return Result<WaitingList>::Succeed(std::move(out));
}

std::vector<WaitingItem> NewSince(const WaitingList& list, std::set<std::string>& told) {
    std::vector<WaitingItem> fresh;
    std::set<std::string> now;
    for (const WaitingGroup& g : list.groups) {
        if (!g.yours) continue;
        for (const WaitingItem& item : g.items) {
            if (!told.count(item.id)) fresh.push_back(item);
            now.insert(item.id);
        }
    }
    told.swap(now);
    return fresh;
}

int DaysWaiting(const std::string& since, const std::string& today) {
    const auto from = DayOf(since), to = DayOf(today);
    return from && to && *to > *from ? static_cast<int>(*to - *from) : 0;
}

std::string PortalAddress(const std::string& typed) {
    std::string url = typed;
    while (!url.empty() && std::isspace(static_cast<unsigned char>(url.front()))) url.erase(url.begin());
    while (!url.empty() && (url.back() == '/' || std::isspace(static_cast<unsigned char>(url.back())))) url.pop_back();
    const std::string origin = OriginOf(url);
    return origin.rfind("https://", 0) == 0 || IsThisMachine(origin) ? url : std::string();
}

bool IsPortalPage(const std::string& portalUrl, const std::string& pageUrl) {
    const std::string origin = OriginOf(PortalAddress(portalUrl));
    return !origin.empty() && OriginOf(pageUrl) == origin;
}

// ===========================================================================
// The client
// ===========================================================================
PortalClient::PortalClient(std::string url, std::string token, Connect connect)
    : url_(PortalAddress(url)), token_(std::move(token)), connect_(std::move(connect)) {}

Result<PortalSession> PortalClient::SignIn(const std::string& email, const std::string& password, const std::string& code) const {
    using R = Result<PortalSession>;
    if (url_.empty()) return R::Failure(ErrorCode::InvalidArgument, Tr("The portal's address starts with https://"));
    JSONValue body = JSONValue::MakeObject();
    body.Set("email", JSONValue(email));
    body.Set("password", JSONValue(password));
    std::string plain;
    for (char c : code)
        if (c != ' ') plain += c;
    if (!plain.empty()) {
        bool digits = plain.size() == 6;
        for (unsigned char c : plain) digits = digits && std::isdigit(c) != 0;
        body.Set(digits ? "totp" : "recovery_code", JSONValue(plain));
    }
    const HttpReply reply = connect_({})("POST", url_ + "/v1/operators/signin", Serialize(body));
    if (reply.status < 200 || reply.status >= 300) return Refused<PortalSession>(reply, Tr("The sign-in was refused"));
    const auto v = ParseObject(reply.body);
    PortalSession session;
    if (v) {
        session.token = v->Get("token").GetString();
        session.hours = static_cast<int>(v->Get("hours").GetInteger(0));
        session.name = v->Get("operator").Get("name").GetString();
        session.role = v->Get("operator").Get("role").GetString();
    }
    if (session.token.empty()) return R::Failure(ErrorCode::ParseError, Tr("The portal's answer could not be read"));
    return R::Succeed(std::move(session));
}

Result<void> PortalClient::SignOut() const {
    if (url_.empty() || token_.empty()) return Result<void>::Succeed();
    const HttpReply reply = connect_(token_)("POST", url_ + "/v1/operators/signout", "{}");
    if (reply.status == 0) return Result<void>::Failure(ErrorCode::NetworkError, Tr("The portal could not be reached"), reply.error);
    return Result<void>::Succeed();   // a session the portal does not know is over too
}

Result<WaitingList> PortalClient::Waiting() const {
    using R = Result<WaitingList>;
    if (url_.empty() || token_.empty()) return R::Failure(ErrorCode::NotAvailable, Tr("Nobody is signed in"), "signed_out");
    const HttpReply reply = connect_(token_)("GET", url_ + "/v1/operators/waiting", {});
    if (reply.status == 401) return R::Failure(ErrorCode::NotAvailable, Tr("The session at the portal is over"), "signed_out");
    if (reply.status == 404) return R::Failure(ErrorCode::NotFound, Tr("This portal is older than 0.26 and cannot say what waits"), "HTTP 404");
    if (reply.status != 200) return Refused<WaitingList>(reply, Tr("The portal could not say what waits"));
    return ParseWaiting(reply.body);
}

// ===========================================================================
// The settings
// ===========================================================================
PortalSettings PortalSettings::Load(const std::string& pathUtf8) {
    PortalSettings s;
    std::ifstream in(UltraCanvas::PathFromUtf8(pathUtf8), std::ios::binary);
    if (!in) return s;
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    const auto v = ParseObject(text);
    if (!v) return s;
    if (const std::string url = PortalAddress(v->Get("url").GetString()); !url.empty()) s.url = url;
    s.email = v->Get("email").GetString();
    s.token = v->Get("token").GetString();
    s.name = v->Get("name").GetString();
    s.role = v->Get("role").GetString();
    s.offer = v->Get("offer").GetBoolean(true);
    return s;
}

bool PortalSettings::Save(const std::string& pathUtf8) const {
    JSONValue v = JSONValue::MakeObject();
    v.Set("url", JSONValue(url));
    v.Set("email", JSONValue(email));
    v.Set("token", JSONValue(token));
    v.Set("name", JSONValue(name));
    v.Set("role", JSONValue(role));
    v.Set("offer", JSONValue(offer));
    const fs::path file = UltraCanvas::PathFromUtf8(pathUtf8), temporary = UltraCanvas::PathFromUtf8(pathUtf8 + ".tmp");
    std::error_code ec;
    {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        if (!out) return false;
        // The user's alone before the token is in it.
        fs::permissions(temporary, fs::perms::owner_read | fs::perms::owner_write, fs::perm_options::replace, ec);
        out << Serialize(v) << "\n";
        if (!out) return false;
    }
    fs::rename(temporary, file, ec);
    return !ec;
}

} // namespace UltraStoreAdmin
