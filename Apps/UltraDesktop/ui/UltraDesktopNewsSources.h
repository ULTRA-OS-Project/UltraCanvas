// Apps/UltraDesktop/ui/UltraDesktopNewsSources.h
// The news feeds the widget board offers by name: for every country, and in
// every language they are in. No window and no network in here; what a feed's
// address answers is read as any other's (FetchNewsFeed,
// UltraDesktopWidgetFeeds.h).
//
// A feed stands under the country it is news for, wherever its publisher
// sits: BBC News Türkçe under Türkiye, The Irrawaddy under Myanmar - and for
// the few small countries whose own publishers have no feed, one about the
// country. What is for the readers of a language in many countries (Al
// Jazeera, BBC News Mundo) stands under none.
//
// Every feed is its publisher's own, read over HTTPS and without an account.
// Publishers move their feeds: `UltraDesktopWidgetFeedsTest --check-sources`
// reads them all and names the ones that no longer answer, to be replaced or
// taken out here (on GitHub: .github/workflows/news-feed-check.yml). A card
// that already shows one keeps its address.
// Version: 0.3.0 - every country: the list is by country (NewsCountries), a language's feeds are NewsIn
// Version: 0.2.0 - FirstNewsSource
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <string>
#include <vector>

namespace UltraDesktop {

struct NewsSource {
    std::string language;      // NewsLanguage::tag
    std::string name;          // "tagesschau"
    std::string address;       // "https://www.tagesschau.de/index~rss2.xml"
};

struct NewsCountry {
    std::string code;          // ISO 3166-1, "AT" (CountryName says its name); "" for no one country
    std::vector<NewsSource> sources;
};

struct NewsLanguage {
    std::string tag;           // as the catalogues' folders: "de", "zh-Hant"; Brazil's is under "pt"
    std::string name;          // in itself, as a list of languages always is: "Deutsch"
    std::string home;          // the country whose feeds come first for a reader from none of them: "DE"
};

// Every country with its feeds, by code; the one of no one country is first.
const std::vector<NewsCountry>& NewsCountries();
// The feeds of one of them, those in the reader's language first; empty for a country that is not on the list.
std::vector<NewsSource> NewsOf(const std::string& country, const std::string& language);

// Every language there is a feed in, by the languages' own names: the Latin
// alphabet first, then the Greek, the Cyrillic and the others.
const std::vector<NewsLanguage>& NewsLanguages();
// The one a language tag means: "pt-BR" is looked for as it is, then as "pt"; nullptr for one with no feeds.
const NewsLanguage* FindNewsLanguage(const std::string& tag);
// The feeds in one language by country: the country of `locale` ("de-AT",
// "de_AT.UTF-8") first, else the one `language` names ("pt-BR"), else the
// language's home; the others by name, and at last what is for no one country.
std::vector<NewsCountry> NewsIn(const std::string& language, const std::string& locale);

// The first of those: the feed a new desktop starts with. The BBC's world news
// in English for a language that has no feeds.
NewsSource FirstNewsSource(const std::string& language, const std::string& locale);

// The one read from this address; nullptr for any other address.
const NewsSource* FindNewsSource(const std::string& address);

} // namespace UltraDesktop
