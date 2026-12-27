// Apps/UltraStore/core/Promote.cpp
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "Promote.h"

#include "DataFormats/UltraCanvasJSON.h"

#include <cctype>

namespace UltraStore {

namespace {

using UltraCanvas::JSONValue;

std::string TrimSlash(std::string s) {
    while (!s.empty() && s.back() == '/') s.pop_back();
    return s;
}

// "https://store.ultraos.eu" of "https://Store.UltraOS.eu/v1/promote"; "" for no such URL.
std::string OriginOf(const std::string& url) {
    if (url.rfind("https://", 0) != 0 && url.rfind("http://", 0) != 0) return {};
    const size_t host = url.find("://") + 3;
    size_t end = url.find_first_of("/?#\\", host);
    if (end == std::string::npos) end = url.size();
    if (end == host || url.substr(host, end - host).find('@') != std::string::npos) return {};
    std::string out;
    for (size_t i = 0; i < end; ++i) out += static_cast<char>(std::tolower(static_cast<unsigned char>(url[i])));
    return out;
}

Result<JSONValue> Post(const std::string& url, const JSONValue& body, const HttpCall& http) {
    using R = Result<JSONValue>;
    const HttpReply reply = http("POST", url, UltraCanvas::JSON::Serialize(body));
    if (!reply.error.empty() || reply.status == 0) return R::Failure(ErrorCode::NetworkError, "The advertising service could not be reached", reply.error);
    if (reply.status < 200 || reply.status >= 300)
        return R::Failure(ErrorCode::NetworkError, "The advertising service refused the question", "HTTP " + std::to_string(reply.status));
    UltraCanvas::JSONParseResult parse;
    JSONValue v = UltraCanvas::JSON::Parse(reply.body, &parse);
    if (!parse.success || !v.IsObject()) return R::Failure(ErrorCode::ParseError, "The advertising service's answer is not JSON", parse.errorMessage);
    return R::Succeed(std::move(v));
}

const char* EventName(AdEvent event) {
    switch (event) {
        case AdEvent::Shown: return "shown";
        case AdEvent::Clicked: return "clicked";
        case AdEvent::Installed: return "installed";
    }
    return "";
}

} // namespace

Result<std::vector<Advertisement>> AskForAds(const std::string& promoteUrl, const AdQuestion& question, const HttpCall& http) {
    using R = Result<std::vector<Advertisement>>;
    if (promoteUrl.empty()) return R::Succeed({});   // a store that shows none
    JSONValue context = JSONValue::MakeObject();
    if (!question.search.empty()) context.Set("q", question.search);
    if (!question.category.empty()) context.Set("category", question.category);
    if (!question.listing.empty()) context.Set("listing", question.listing);
    if (!question.os.empty()) context.Set("os", question.os);
    JSONValue body = JSONValue::MakeObject();
    body.Set("placement", question.place);
    body.Set("context", context);
    if (question.results >= 0) body.Set("results", question.results);
    if (!question.listed.empty()) {
        JSONValue skip = JSONValue::MakeArray();
        for (const std::string& app : question.listed) skip.Append(JSONValue(app));
        body.Set("skip", skip);
    }
    if (!question.seen.empty()) {
        JSONValue seen = JSONValue::MakeArray();
        for (int64_t campaign : question.seen) seen.Append(JSONValue(campaign));
        body.Set("seen", seen);
    }
    body.Set("direct", true);
    const auto answer = Post(TrimSlash(promoteUrl) + "/decide", body, http);
    if (!answer) return R::Failure(answer.error.code, answer.error.message, answer.error.detail);

    const std::string origin = OriginOf(promoteUrl);
    std::vector<Advertisement> out;
    for (const JSONValue& v : answer.Value().Get("ads").GetElements()) {
        Advertisement ad;
        ad.token = v.Get("token").GetString();
        ad.campaign = v.Get("campaign").GetInteger(0);
        ad.payer = v.Get("payer").Get("name").GetString();
        ad.whyUrl = v.Get("why_url").GetString();
        // Marked, and with who paid one click away, or not at all.
        if (ad.token.empty() || ad.campaign <= 0 || ad.payer.empty() || OriginOf(ad.whyUrl) != origin) continue;
        const std::string kind = v.Get("kind").GetString();
        if (kind == "app") {
            ad.app = v.Get("id").GetString();
            if (ad.app.empty()) continue;
        } else if (kind == "direct") {
            const JSONValue card = v.Get("card");
            ad.headline = card.Get("headline").GetString();
            ad.text = card.Get("text").GetString();
            ad.domain = card.Get("domain").GetString();
            ad.pictureUrl = card.Get("picture").Get("url").GetString();
            ad.openUrl = card.Get("open_url").GetString();
            if (ad.headline.empty() || ad.domain.empty() || OriginOf(ad.openUrl) != origin) continue;
        } else {
            continue;   // a kind of a later service
        }
        out.push_back(std::move(ad));
    }
    return R::Succeed(std::move(out));
}

Result<int> ReportAdEvents(const std::string& promoteUrl, const std::vector<std::pair<std::string, AdEvent>>& events, const HttpCall& http) {
    using R = Result<int>;
    if (promoteUrl.empty() || events.empty()) return R::Succeed(0);
    JSONValue list = JSONValue::MakeArray();
    for (const auto& [token, event] : events) {
        JSONValue v = JSONValue::MakeObject();
        v.Set("token", token);
        v.Set("type", EventName(event));
        list.Append(v);
    }
    JSONValue body = JSONValue::MakeObject();
    body.Set("events", list);
    const auto answer = Post(TrimSlash(promoteUrl) + "/events", body, http);
    if (!answer) return R::Failure(answer.error.code, answer.error.message, answer.error.detail);
    return R::Succeed(static_cast<int>(answer.Value().Get("accepted").GetInteger(0)));
}

} // namespace UltraStore
