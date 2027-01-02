// Tests/UltraNet/test_site_icon.cpp
// A website's icon: the ones its page names, ranked and resolved, and the
// fetch with made-up answers - the page that answers, the favicon fallback,
// an error page that is no picture. No network.
#include "test_framework.h"

#include <UltraNet/UltraNetSiteIcon.h>

#include <algorithm>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace {

std::vector<uint8_t> Png() { return { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A, 0, 0, 0, 0 }; }

// A web of made-up pages and pictures, and what was asked of it.
struct Web {
    std::map<std::string, std::string> pages;                  // address -> HTML
    std::map<std::string, std::string> moved;                  // address -> where it is served from
    std::map<std::string, std::vector<uint8_t>> files;
    std::vector<std::string> asked;

    UltraNetSiteIconFetchers Fetchers() {
        UltraNetSiteIconFetchers fetchers;
        fetchers.image = [this](const std::string& url, std::vector<uint8_t>& out) {
            asked.push_back(url);
            const auto file = files.find(url);
            if (file == files.end()) return false;
            out = file->second;
            return true;
        };
        fetchers.page = [this](const std::string& url, std::string& html, std::string& finalUrl) {
            asked.push_back(url);
            const auto page = pages.find(url);
            if (page == pages.end()) return false;
            html = page->second;
            const auto to = moved.find(url);
            finalUrl = to == moved.end() ? "" : to->second;
            return true;
        };
        return fetchers;
    }
};

} // namespace

TEST(site_icon_urls_are_ranked_and_resolved) {
    const std::string html =
        "<!doctype html><html><head><title>Shop</title>\n"
        "<link rel=\"stylesheet\" href=\"/s.css\">\n"
        "<link rel=\"icon\" href=\"/favicon-16.png\" sizes=\"16x16\">\n"
        "<link rel='icon' type='image/png' sizes='32x32' href='img/fav32.png?v=2&amp;x=1'>\n"
        "<link rel=\"apple-touch-icon\" href=\"//cdn.example.net/touch.png\">\n"
        "<link rel=\"icon\" href=\"/icon.svg\" type=\"image/svg+xml\">\n"
        "<link rel=\"mask-icon\" href=\"/mask.svg\" color=\"#000\">\n"
        "<LINK REL=\"SHORTCUT ICON\" HREF=\"../legacy.ico\">\n"
        "<link rel=\"icon\" href=\"data:image/png;base64,AAAA\">\n"
        "<link rel=\"icon\" href=\"javascript:alert(1)\">\n"
        "</head><body><link rel=\"icon\" href=\"/late.png\"></body></html>";
    const auto urls = UltraNet_FindSiteIconUrls(html, "https://www.example.com/en/index.html?lang=en");
    const std::vector<std::string> expected = {
        "https://www.example.com/en/img/fav32.png?v=2&x=1",   // a size a badge can use
        "https://cdn.example.net/touch.png",                  // the home-screen icon
        "https://www.example.com/legacy.ico",                 // no stated size
        "https://www.example.com/icon.svg",                   // SVG
        "https://www.example.com/favicon-16.png",             // tiny
        "https://www.example.com/favicon.ico",                // the fallback
    };
    REQUIRE_EQ(urls.size(), expected.size());
    for (std::size_t i = 0; i < expected.size(); ++i) REQUIRE_EQ(urls[i], expected[i]);

    // A page that names no icon still has the site's /favicon.ico.
    const auto bare = UltraNet_FindSiteIconUrls("<html><body>Hello</body></html>", "http://example.org");
    REQUIRE_EQ(bare.size(), static_cast<std::size_t>(1));
    REQUIRE_EQ(bare[0], std::string("http://example.org/favicon.ico"));
}

TEST(site_icon_is_the_best_picture_the_first_answering_page_names) {
    Web web;
    web.pages["https://www.example.org/"] =
        "<head><link rel=icon sizes=64x64 href=/gone.png><link rel=icon href=small.ico></head>";
    web.moved["https://www.example.org/"] = "https://www.example.org/en/";
    // An error page in a picture's place is passed over.
    const std::string sorry = "<html>Not found</html>";
    web.files["https://www.example.org/gone.png"] = std::vector<uint8_t>(sorry.begin(), sorry.end());
    web.files["https://www.example.org/en/small.ico"] = { 0, 0, 1, 0, 1, 0, 16, 16, 0, 0 };
    std::vector<uint8_t> icon;
    REQUIRE(UltraNet_FetchSiteIcon({ "https://example.org/", "https://www.example.org/", "https://other.example.org/" },
                                   web.Fetchers(), icon));
    REQUIRE_EQ(UltraNet_ImageExtension(icon), std::string("ico"));
    REQUIRE(std::find(web.asked.begin(), web.asked.end(), "https://other.example.org/") == web.asked.end());
}

TEST(site_icon_falls_back_to_the_favicon) {
    Web web;
    web.files["https://www.example.net/favicon.ico"] = Png();
    std::vector<uint8_t> icon;
    REQUIRE(UltraNet_FetchSiteIcon({ "https://example.net/", "https://www.example.net/" }, web.Fetchers(), icon));
    REQUIRE_EQ(UltraNet_ImageExtension(icon), std::string("png"));
    // Nothing anywhere: no icon, and nothing left in the buffer.
    REQUIRE(!UltraNet_FetchSiteIcon({ "https://nothing.example.net/" }, web.Fetchers(), icon));
    REQUIRE(icon.empty());
    REQUIRE(!UltraNet_FetchSiteIcon({ "https://example.net/" }, UltraNetSiteIconFetchers{}, icon));
}

TEST(site_host_is_a_website_name) {
    REQUIRE(UltraNet_IsSiteHost("www.example.org"));
    REQUIRE(UltraNet_IsSiteHost("xn--mnchen-3ya.example"));
    REQUIRE(!UltraNet_IsSiteHost("localhost"));
    REQUIRE(!UltraNet_IsSiteHost("192.168.0.10"));
    REQUIRE(!UltraNet_IsSiteHost("Example.org"));
    REQUIRE(!UltraNet_IsSiteHost("../../etc.example"));
    REQUIRE(!UltraNet_IsSiteHost(""));
}
