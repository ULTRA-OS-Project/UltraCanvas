// include/UltraNet/UltraNetSiteIcon.h
// The icon of a website - the small picture a browser shows on its tab: the
// home page is read for its <link rel="icon">, /favicon.ico being the
// fallback. UltraMail shows it beside a sender, UltraDesktop at the top of a
// news feed's card.
//
//   std::vector<uint8_t> icon;
//   if (UltraNet_FetchSiteIcon({"https://www.example.com/"},
//                              UltraNet_SiteIconFetchers("Mozilla/5.0 (compatible; MyApp)"), icon))
//       Save("example." + UltraNet_ImageExtension(icon), icon);
//
// The fetch is a few requests one after the other: call it on a worker
// thread. What does the requests is handed in, so a test drives it without a
// network.
// Version: 0.1.0 - out of UltraMail's sender icon cache, for every program
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

struct UltraNetSiteIconFetchers {
    // Reads `url` into `out`; false on any failure (no network, a 404).
    std::function<bool(const std::string& url, std::vector<uint8_t>& out)> image;
    // Reads a web page's HTML - its start is enough, the <head> - and the
    // address it was served from after redirects ("" when unknown).
    std::function<bool(const std::string& url, std::string& html, std::string& finalUrl)> page;
};

// UltraNet's own HTTP: a GET with the certificate checked and a short timeout,
// an icon of at most 512 KB and the first 256 KB of a page.
UltraNetSiteIconFetchers UltraNet_SiteIconFetchers(const std::string& userAgent);

// The icon of the site whose home page is one of `pages`: the first of them
// that answers names the icons, and the best one that is a picture is read
// into `bytes`. With no page answering, each one's /favicon.ico is tried.
// False, with `bytes` empty, when there is none.
bool UltraNet_FetchSiteIcon(const std::vector<std::string>& pages, const UltraNetSiteIconFetchers& fetchers,
                            std::vector<uint8_t>& bytes);

// The icons a web page names, best first, as absolute http(s) URLs resolved
// against `pageUrl`: <link rel="icon"> (and "shortcut icon") at a useful size,
// rel="apple-touch-icon", icons of no stated size, SVG icons, tiny ones, and
// last the site's /favicon.ico. Only the page's <head> is read.
std::vector<std::string> UltraNet_FindSiteIconUrls(const std::string& html, const std::string& pageUrl);

// The image format of a byte buffer, as a file extension ("png", "ico", ...);
// empty when the bytes are not an image the framework can load - what an
// error page or a captive portal looks like.
std::string UltraNet_ImageExtension(const std::vector<uint8_t>& bytes);

// Whether `host` can be a website's and a file's name: lower case, a dot in
// it, nothing but a-z, 0-9, '.' and '-', and no IP address.
bool UltraNet_IsSiteHost(const std::string& host);
