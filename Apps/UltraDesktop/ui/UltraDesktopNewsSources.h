// Apps/UltraDesktop/ui/UltraDesktopNewsSources.h
// The news feeds the widget board offers by name: for every language the
// desktop speaks, by the country each is published in. No window and no
// network in here; what a feed's address answers is read as any other's
// (FetchNewsFeed, UltraDesktopWidgetFeeds.h).
//
// Languages and countries are named in the language itself - "Deutsch",
// "Österreich" - as a list of languages always is: whoever reads the feed
// reads its heading, whatever language the desktop is in.
//
// Every feed is its publisher's own, read over HTTPS and without an account.
// Publishers move their feeds: `UltraDesktopWidgetFeedsTest --check-sources`
// reads them all and names the ones that no longer answer, to be replaced or
// taken out here. A card that already shows one keeps its address.
// Version: 0.2.0 - FirstNewsSource
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <string>
#include <vector>

namespace UltraDesktop {

struct NewsSource {
    std::string name;          // "tagesschau"
    std::string address;       // "https://www.tagesschau.de/index~rss2.xml"
};

struct NewsCountry {
    std::string code;          // ISO 3166-1: "AT"
    std::string name;          // in the language of its feeds: "Österreich"
    std::vector<NewsSource> sources;
};

struct NewsLanguage {
    std::string tag;           // as the catalogues' folders: "de", "zh-Hant"; Brazil's is under "pt"
    std::string name;          // "Deutsch"
    std::vector<NewsCountry> countries;
};

// Every language with its feeds, by the languages' own names: the Latin
// alphabet first, then the Greek, the Cyrillic and the others.
const std::vector<NewsLanguage>& NewsLanguages();

// The same with the reader's own first: the language of `language` ("de",
// "pt-BR"; nothing moves for one that has no feeds) and, in it, the country
// of `locale` ("de-AT", "de_AT.UTF-8").
std::vector<NewsLanguage> NewsLanguagesFor(const std::string& language, const std::string& locale);

// The first of those: the feed a new desktop starts with. The BBC's world news
// in English for a language that has no feeds.
NewsSource FirstNewsSource(const std::string& language, const std::string& locale);

// The one read from this address; nullptr for any other address.
const NewsSource* FindNewsSource(const std::string& address);

} // namespace UltraDesktop
