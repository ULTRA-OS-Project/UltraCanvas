// core/UltraNet/UltraNetSiteIcon.cpp
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraNet/UltraNetSiteIcon.h"

#include "UltraNet/UltraNetHttp.h"
#include "UltraNet/UltraNetUrl.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <initializer_list>
#include <map>
#include <utility>

namespace {

// The icons a page names that are tried, best first.
constexpr int kIconTries = 4;

bool StartsWith(const std::vector<uint8_t>& b, std::initializer_list<uint8_t> magic,
                std::size_t offset = 0) {
    if (b.size() < offset + magic.size()) return false;
    std::size_t i = offset;
    for (uint8_t m : magic) if (b[i++] != m) return false;
    return true;
}

std::string Lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// `href` resolved against `base`; "" unless it is an http(s) URL - a data:
// or javascript: one is not fetched.
std::string ResolveWebUrl(const std::string& base, const std::string& href) {
    std::string url;
    if (href.empty() || !UltraNet_ResolveUrl(base, href, url)) return "";
    const std::string start = Lower(url.substr(0, 8));
    return start.rfind("http://", 0) == 0 || start == "https://" ? url : std::string();
}

bool IsSvgAddress(const std::string& url) {
    const std::string path = Lower(url.substr(0, url.find_first_of("?#")));
    return path.size() > 4 && path.compare(path.size() - 4, 4, ".svg") == 0;
}

// The attributes of one tag, from just after its name to its '>'; names
// lowercased. `end` is left after the '>'.
std::map<std::string, std::string> TagAttributes(const std::string& html, std::size_t pos,
                                                 std::size_t& end) {
    std::map<std::string, std::string> attrs;
    const std::size_t n = html.size();
    while (pos < n) {
        while (pos < n && (std::isspace(static_cast<unsigned char>(html[pos])) || html[pos] == '/'))
            ++pos;
        if (pos >= n || html[pos] == '>') { ++pos; break; }
        const std::size_t nameStart = pos;
        while (pos < n && !std::isspace(static_cast<unsigned char>(html[pos])) &&
               html[pos] != '=' && html[pos] != '>' && html[pos] != '/')
            ++pos;
        std::string name = Lower(html.substr(nameStart, pos - nameStart));
        while (pos < n && std::isspace(static_cast<unsigned char>(html[pos]))) ++pos;
        std::string value;
        if (pos < n && html[pos] == '=') {
            ++pos;
            while (pos < n && std::isspace(static_cast<unsigned char>(html[pos]))) ++pos;
            if (pos < n && (html[pos] == '"' || html[pos] == '\'')) {
                const char quote = html[pos++];
                const std::size_t close = html.find(quote, pos);
                const std::size_t stop = close == std::string::npos ? n : close;
                value = html.substr(pos, stop - pos);
                pos = stop == n ? n : stop + 1;
            } else {
                const std::size_t valueStart = pos;
                while (pos < n && !std::isspace(static_cast<unsigned char>(html[pos])) &&
                       html[pos] != '>')
                    ++pos;
                value = html.substr(valueStart, pos - valueStart);
            }
        }
        if (!name.empty() && !attrs.count(name)) attrs[name] = value;
    }
    end = pos;
    return attrs;
}

std::string DecodeAmpersands(std::string s) {
    for (std::size_t at = s.find("&amp;"); at != std::string::npos; at = s.find("&amp;", at + 1))
        s.replace(at, 5, "&");
    return s;
}

std::vector<std::string> Words(const std::string& s) {
    std::vector<std::string> words;
    std::string word;
    for (char c : s + " ") {
        if (std::isspace(static_cast<unsigned char>(c))) {
            if (!word.empty()) words.push_back(word);
            word.clear();
        } else {
            word += c;
        }
    }
    return words;
}

// The largest edge a sizes="16x16 32x32" names; 0 when none (or "any").
int LargestSize(const std::string& sizes) {
    int best = 0;
    for (const std::string& token : Words(Lower(sizes))) {
        const std::size_t x = token.find('x');
        if (x == std::string::npos || x == 0) continue;
        const int edge = std::atoi(token.substr(0, x).c_str());
        best = std::max(best, edge);
    }
    return best;
}

UltraNetHttpOptions IconHttpOptions(const std::string& userAgent, int64_t maxBytes) {
    UltraNetHttpOptions options = UltraNetHttpOptions::Default();
    options.timeoutMs = 10000;
    options.connectTimeoutMs = 5000;
    options.followRedirects = true;
    options.maxReceiveSize = maxBytes;
    // Some sites answer anything that does not look like a browser with an error page.
    options.headers.Set("User-Agent", userAgent);
    return options;
}

} // namespace

UltraNetSiteIconFetchers UltraNet_SiteIconFetchers(const std::string& userAgent) {
    UltraNetSiteIconFetchers fetchers;
    fetchers.image = [userAgent](const std::string& url, std::vector<uint8_t>& out) {
        UltraNetResponse response;
        if (!UltraNet_HttpGet(url, response, IconHttpOptions(userAgent, 512 * 1024))) return false;
        if (!response.IsSuccess() || response.body.empty()) return false;
        out = std::move(response.body);
        return true;
    };
    // The head is at the start, so a page cut off at the limit still names its
    // icon: what arrived is used.
    fetchers.page = [userAgent](const std::string& url, std::string& html, std::string& finalUrl) {
        UltraNetResponse response;
        UltraNet_HttpGet(url, response, IconHttpOptions(userAgent, 256 * 1024));
        if (!response.IsSuccess() || response.body.empty()) return false;
        html.assign(response.body.begin(), response.body.end());
        finalUrl = response.finalUrl;
        return true;
    };
    return fetchers;
}

bool UltraNet_FetchSiteIcon(const std::vector<std::string>& pages, const UltraNetSiteIconFetchers& fetchers,
                            std::vector<uint8_t>& bytes) {
    bytes.clear();
    if (!fetchers.image) return false;
    std::vector<std::string> urls;
    if (fetchers.page) {
        for (const std::string& page : pages) {
            std::string html, finalUrl;
            if (!fetchers.page(page, html, finalUrl) || html.empty()) continue;
            urls = UltraNet_FindSiteIconUrls(html, finalUrl.empty() ? page : finalUrl);
            break;
        }
    }
    if (urls.empty()) {
        for (const std::string& page : pages) {
            if (const std::string icon = ResolveWebUrl(page, "/favicon.ico"); !icon.empty()) urls.push_back(icon);
        }
    }
    int tries = 0;
    for (const std::string& url : urls) {
        if (tries++ == kIconTries) break;
        bytes.clear();
        if (fetchers.image(url, bytes) && !UltraNet_ImageExtension(bytes).empty()) return true;
    }
    bytes.clear();
    return false;
}

std::vector<std::string> UltraNet_FindSiteIconUrls(const std::string& html, const std::string& pageUrl) {
    // Only the head names icons; a page that never closes it is read for
    // its first 512 KB.
    std::string lower = Lower(html.substr(0, 512 * 1024));
    std::size_t headEnd = std::min(lower.find("</head"), lower.find("<body"));
    if (headEnd == std::string::npos) headEnd = lower.size();

    struct Candidate { int tier; int order; std::string url; };
    std::vector<Candidate> found;
    for (std::size_t at = lower.find("<link"); at != std::string::npos && at < headEnd;
         at = lower.find("<link", at + 5)) {
        std::size_t end = 0;
        const auto attrs = TagAttributes(html, at + 5, end);
        const auto rel = attrs.find("rel");
        const auto href = attrs.find("href");
        if (rel == attrs.end() || href == attrs.end()) continue;
        bool icon = false, touch = false;
        for (const std::string& word : Words(Lower(rel->second))) {
            if (word == "icon") icon = true;
            if (word == "apple-touch-icon" || word == "apple-touch-icon-precomposed") touch = true;
        }
        if (!icon && !touch) continue;   // mask-icon is a one-colour outline
        std::string trimmed = DecodeAmpersands(href->second);
        trimmed.erase(0, trimmed.find_first_not_of(" \t\r\n"));
        trimmed.erase(trimmed.find_last_not_of(" \t\r\n") + 1);
        const std::string url = ResolveWebUrl(pageUrl, trimmed);
        if (url.empty()) continue;

        const auto type = attrs.find("type");
        const bool svg = (type != attrs.end() && Lower(type->second).find("svg") != std::string::npos) ||
                         IsSvgAddress(url);
        const auto sizes = attrs.find("sizes");
        const int size = sizes == attrs.end() ? 0 : LargestSize(sizes->second);

        // Best first: a raster icon big enough for a badge on a high-density
        // screen, nearest 64 px; then bigger ones; the home-screen icon; an
        // icon of no stated size; SVG (not every platform draws it); tiny ones.
        Candidate c{ 0, 0, url };
        if (touch && !icon)          { c.tier = 2; c.order = 0; }
        else if (svg)                { c.tier = 4; c.order = 0; }
        else if (size >= 32 && size <= 256) { c.tier = 0; c.order = std::abs(size - 64); }
        else if (size > 256)         { c.tier = 1; c.order = size; }
        else if (size == 0)          { c.tier = 3; c.order = 0; }
        else                         { c.tier = 5; c.order = 32 - size; }
        found.push_back(c);
        at = std::max(at, end > 5 ? end - 5 : at);
    }
    std::stable_sort(found.begin(), found.end(), [](const Candidate& a, const Candidate& b) {
        return a.tier != b.tier ? a.tier < b.tier : a.order < b.order;
    });

    std::vector<std::string> urls;
    auto add = [&urls](const std::string& url) {
        if (!url.empty() && std::find(urls.begin(), urls.end(), url) == urls.end())
            urls.push_back(url);
    };
    for (const auto& c : found) add(c.url);
    add(ResolveWebUrl(pageUrl, "/favicon.ico"));
    return urls;
}

std::string UltraNet_ImageExtension(const std::vector<uint8_t>& b) {
    if (b.size() < 8) return "";
    if (StartsWith(b, { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A })) return "png";
    if (StartsWith(b, { 0xFF, 0xD8, 0xFF }))                            return "jpg";
    if (StartsWith(b, { 'G', 'I', 'F', '8' }))                          return "gif";
    if (StartsWith(b, { 0x00, 0x00, 0x01, 0x00 }))                      return "ico";
    if (StartsWith(b, { 'R', 'I', 'F', 'F' }) && StartsWith(b, { 'W', 'E', 'B', 'P' }, 8))
        return "webp";
    // SVG: an XML or <svg opening within the first bytes.
    const std::string head(b.begin(), b.begin() + std::min<std::size_t>(b.size(), 200));
    if (head.find("<svg") != std::string::npos ||
        (head.find("<?xml") != std::string::npos && head.find("svg") != std::string::npos))
        return "svg";
    return "";
}

bool UltraNet_IsSiteHost(const std::string& host) {
    if (host.empty() || host.size() > 253 || host.find('.') == std::string::npos) return false;
    if (host.front() == '.' || host.back() == '.' || host.front() == '-' || host.find("..") != std::string::npos)
        return false;
    for (char c : host) {
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '-')) return false;
    }
    // An IP address has no website icon worth asking for.
    const std::string last = host.substr(host.rfind('.') + 1);
    return !std::all_of(last.begin(), last.end(), [](char c) { return c >= '0' && c <= '9'; });
}
