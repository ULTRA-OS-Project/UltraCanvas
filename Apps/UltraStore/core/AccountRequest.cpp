// Apps/UltraStore/core/AccountRequest.cpp
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "AccountRequest.h"

#include "UltraLocalisation/UltraLocalisation.h"

#include <cctype>
#include <cstdlib>
#include <ctime>

using UltraCanvas::JSONValue;
using UltraCanvas::Tr;
using UltraCanvas::TrF;

namespace UltraStore {

AccountCall UltraNetAccountCall() {
    return [](const std::string& method, const std::string& url, const std::string& authorization, const std::string& jsonBody) {
        const std::string bearer = "Bearer ";
        return UltraNetHttpCall(authorization.rfind(bearer, 0) == 0 ? authorization.substr(bearer.size()) : std::string())(method, url, jsonBody);
    };
}

Result<JSONValue> AskAsAccount(const std::string& method, const std::string& storeUrl, const std::string& path, const std::string& token,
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

std::string StoreLink(const std::string& url) {
    return url.rfind("https://", 0) == 0 || url.rfind("http://", 0) == 0 ? url : std::string();
}

std::string DayText(const std::string& iso) {
    if (iso.size() != 10 || iso[4] != '-' || iso[7] != '-') return iso;
    std::tm day{};
    day.tm_year = std::atoi(iso.substr(0, 4).c_str()) - 1900;   // locale-ok: digits only
    day.tm_mon = std::atoi(iso.substr(5, 2).c_str()) - 1;       // locale-ok: digits only
    day.tm_mday = std::atoi(iso.substr(8, 2).c_str());          // locale-ok: digits only
    if (day.tm_year < 70 || day.tm_mon < 0 || day.tm_mon > 11 || day.tm_mday < 1 || day.tm_mday > 31) return iso;
    return UltraCanvas::UltraLocalisation::FormatDate(day, UltraCanvas::UltraLocalisation::DateStyle::Medium);
}

std::string AccountPerson::Name() const {
    return displayName.empty() ? email.substr(0, email.find('@')) : displayName;
}

std::string AccountPerson::Initials() const {
    const std::string name = Name();
    std::string out;
    bool start = true;
    for (unsigned char c : name) {
        if (std::isspace(c) || c == '.' || c == '_' || c == '-') { start = true; continue; }
        if (start && std::isalnum(c) && out.size() < 2) out += static_cast<char>(std::toupper(c));
        start = false;
    }
    if (out.empty() && !name.empty()) out = std::string(1, static_cast<char>(std::toupper(static_cast<unsigned char>(name[0]))));
    return out;
}

} // namespace UltraStore
