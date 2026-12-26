// Apps/UltraDesktop/ui/UltraDesktopNewsSources.cpp
// The news feeds the widget board offers. See the header.
// Version: 0.2.0 - FirstNewsSource: the feed a new desktop starts with
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopNewsSources.h"

#include <algorithm>
#include <cctype>

namespace UltraDesktop {

const std::vector<NewsLanguage>& NewsLanguages() {
    static const std::vector<NewsLanguage> languages = {
            {"id", "Bahasa Indonesia", {
                    {"ID", "Indonesia", {
                            {"ANTARA News", "https://www.antaranews.com/rss/terkini.xml"},
                            {"CNN Indonesia", "https://www.cnnindonesia.com/rss"},
                            {"SINDOnews", "https://www.sindonews.com/feed"}}},
                    {"GB", "Britania Raya", {
                            {"BBC News Indonesia", "https://feeds.bbci.co.uk/indonesia/rss.xml"}}},
                    {"DE", "Jerman", {
                            {"DW Indonesia", "https://rss.dw.com/rdf/rss-indo-all"}}}}},
            {"ca", "Català", {
                    {"ES", "Espanya", {
                            {"VilaWeb", "https://www.vilaweb.cat/feed/"},
                            {"Ara", "https://www.ara.cat/rss/"},
                            {"Nació Digital", "https://www.naciodigital.cat/rss"}}}}},
            {"cs", "Čeština", {
                    {"CZ", "Česko", {
                            {"ČT24", "https://ct24.ceskatelevize.cz/rss/hlavni-zpravy"},
                            {"iROZHLAS", "https://www.irozhlas.cz/rss/irozhlas"},
                            {"Novinky.cz", "https://www.novinky.cz/rss"},
                            {"iDNES.cz", "https://servis.idnes.cz/rss.aspx?c=zpravodaj"}}}}},
            {"da", "Dansk", {
                    {"DK", "Danmark", {
                            {"DR Nyheder", "https://www.dr.dk/nyheder/service/feeds/allenyheder"},
                            {"Politiken", "https://politiken.dk/rss/senestenyt.rss"},
                            {"Ingeniøren", "https://ing.dk/rss/nyheder"}}}}},
            {"de", "Deutsch", {
                    {"DE", "Deutschland", {
                            {"tagesschau", "https://www.tagesschau.de/index~rss2.xml"},
                            {"DER SPIEGEL", "https://www.spiegel.de/schlagzeilen/index.rss"},
                            {"DIE ZEIT", "https://newsfeed.zeit.de/index"},
                            {"Frankfurter Allgemeine", "https://www.faz.net/rss/aktuell/"},
                            {"Süddeutsche Zeitung", "https://rss.sueddeutsche.de/rss/Topthemen"},
                            {"n-tv", "https://www.n-tv.de/rss"},
                            {"Deutsche Welle", "https://rss.dw.com/rdf/rss-de-all"},
                            {"heise online", "https://www.heise.de/rss/heise-atom.xml"},
                            {"kicker", "https://newsfeed.kicker.de/news/aktuell"}}},
                    {"AT", "Österreich", {
                            {"ORF News", "https://rss.orf.at/news.xml"},
                            {"DER STANDARD", "https://www.derstandard.at/rss"}}},
                    {"CH", "Schweiz", {
                            {"SRF News", "https://www.srf.ch/news/bnf/rss/1646"},
                            {"Neue Zürcher Zeitung", "https://www.nzz.ch/recent.rss"}}}}},
            {"en", "English", {
                    {"GB", "United Kingdom", {
                            {"BBC News - World", "https://feeds.bbci.co.uk/news/world/rss.xml"},
                            {"BBC News - Top stories", "https://feeds.bbci.co.uk/news/rss.xml"},
                            {"BBC Sport", "https://feeds.bbci.co.uk/sport/rss.xml"},
                            {"The Guardian - World", "https://www.theguardian.com/world/rss"}}},
                    {"US", "United States", {
                            {"NPR News", "https://feeds.npr.org/1001/rss.xml"},
                            {"The New York Times - World", "https://rss.nytimes.com/services/xml/rss/nyt/World.xml"},
                            {"CNBC", "https://www.cnbc.com/id/100003114/device/rss/rss.html"},
                            {"ESPN", "https://www.espn.com/espn/rss/news"},
                            {"Ars Technica", "https://feeds.arstechnica.com/arstechnica/index"},
                            {"The Verge", "https://www.theverge.com/rss/index.xml"},
                            {"NASA", "https://www.nasa.gov/feed/"},
                            {"ScienceDaily", "https://www.sciencedaily.com/rss/all.xml"}}},
                    {"AU", "Australia", {
                            {"ABC News", "https://www.abc.net.au/news/feed/51120/rss.xml"}}},
                    {"CA", "Canada", {
                            {"CBC News", "https://www.cbc.ca/webfeed/rss/rss-topstories"}}},
                    {"DE", "Germany", {
                            {"Deutsche Welle", "https://rss.dw.com/rdf/rss-en-all"}}},
                    {"FR", "France", {
                            {"France 24", "https://www.france24.com/en/rss"}}},
                    {"QA", "Qatar", {
                            {"Al Jazeera", "https://www.aljazeera.com/xml/rss/all.xml"}}}}},
            {"es", "Español", {
                    {"ES", "España", {
                            {"El País", "https://feeds.elpais.com/mrss-s/pages/ep/site/elpais.com/portada"},
                            {"El Mundo", "https://e00-elmundo.uecdn.es/rss/portada.xml"},
                            {"La Vanguardia", "https://www.lavanguardia.com/rss/home.xml"},
                            {"Marca", "https://e00-marca.uecdn.es/rss/portada.xml"},
                            {"Xataka", "https://www.xataka.com/feedburner.xml"}}},
                    {"AR", "Argentina", {
                            {"Clarín", "https://www.clarin.com/rss/lo-ultimo/"}}},
                    {"GB", "Reino Unido", {
                            {"BBC News Mundo", "https://feeds.bbci.co.uk/mundo/rss.xml"}}},
                    {"DE", "Alemania", {
                            {"Deutsche Welle", "https://rss.dw.com/rdf/rss-sp-all"}}},
                    {"FR", "Francia", {
                            {"France 24", "https://www.france24.com/es/rss"}}}}},
            {"fr", "Français", {
                    {"FR", "France", {
                            {"Le Monde", "https://www.lemonde.fr/rss/une.xml"},
                            {"franceinfo", "https://www.francetvinfo.fr/titres.rss"},
                            {"Le Figaro", "https://www.lefigaro.fr/rss/figaro_actualites.xml"},
                            {"France 24", "https://www.france24.com/fr/rss"},
                            {"RFI", "https://www.rfi.fr/fr/rss"},
                            {"L'Équipe", "https://dwh.lequipe.fr/api/edito/rss?path=/"},
                            {"Futura", "https://www.futura-sciences.com/rss/actualites.xml"}}},
                    {"BE", "Belgique", {
                            {"RTBF Info", "https://rss.rtbf.be/article/rss/highlight_rtbf_info.xml"}}},
                    {"CH", "Suisse", {
                            {"RTS Info", "https://www.rts.ch/info/?format=rss/news"}}},
                    {"CA", "Canada", {
                            {"Radio-Canada", "https://ici.radio-canada.ca/info/rss/info/a-la-une"}}},
                    {"GB", "Royaume-Uni", {
                            {"BBC News Afrique", "https://feeds.bbci.co.uk/afrique/rss.xml"}}}}},
            {"it", "Italiano", {
                    {"IT", "Italia", {
                            {"ANSA", "https://www.ansa.it/sito/ansait_rss.xml"},
                            {"la Repubblica", "https://www.repubblica.it/rss/homepage/rss2.0.xml"},
                            {"Corriere della Sera", "https://xml2.corriereobjects.it/rss/homepage.xml"},
                            {"Il Post", "https://www.ilpost.it/feed/"},
                            {"Il Sole 24 Ore", "https://www.ilsole24ore.com/rss/italia.xml"}}}}},
            {"hu", "Magyar", {
                    {"HU", "Magyarország", {
                            {"Telex", "https://telex.hu/rss"},
                            {"HVG", "https://hvg.hu/rss"},
                            {"444", "https://444.hu/feed"},
                            {"Index", "https://index.hu/24ora/rss/"}}}}},
            {"nl", "Nederlands", {
                    {"NL", "Nederland", {
                            {"NOS Nieuws", "https://feeds.nos.nl/nosnieuwsalgemeen"},
                            {"NU.nl", "https://www.nu.nl/rss"},
                            {"Tweakers", "https://feeds.feedburner.com/tweakers/mixed"}}},
                    {"BE", "België", {
                            {"VRT NWS", "https://www.vrt.be/vrtnws/nl.rss.headlines.xml"}}}}},
            {"nb", "Norsk bokmål", {
                    {"NO", "Norge", {
                            {"NRK", "https://www.nrk.no/toppsaker.rss"},
                            {"VG", "https://www.vg.no/rss/feed/"},
                            {"Aftenposten", "https://www.aftenposten.no/rss"}}}}},
            {"pl", "Polski", {
                    {"PL", "Polska", {
                            {"TVN24", "https://tvn24.pl/najwazniejsze.xml"},
                            {"Polsat News", "https://www.polsatnews.pl/rss/wszystkie.xml"},
                            {"RMF24", "https://www.rmf24.pl/fakty/polska/feed"},
                            {"Rzeczpospolita", "https://www.rp.pl/rss_main"}}}}},
            {"pt", "Português", {
                    {"PT", "Portugal", {
                            {"RTP Notícias", "https://www.rtp.pt/noticias/rss"},
                            {"Observador", "https://observador.pt/feed/"},
                            {"Público", "https://feeds.feedburner.com/PublicoRSS"}}},
                    {"BR", "Brasil", {
                            {"Agência Brasil", "https://agenciabrasil.ebc.com.br/rss/ultimasnoticias/feed.xml"},
                            {"g1", "https://g1.globo.com/rss/g1/"},
                            {"Folha de S.Paulo", "https://feeds.folha.uol.com.br/emcimadahora/rss091.xml"}}},
                    {"GB", "Reino Unido", {
                            {"BBC News Brasil", "https://feeds.bbci.co.uk/portuguese/rss.xml"}}}}},
            {"ro", "Română", {
                    {"RO", "România", {
                            {"Digi24", "https://www.digi24.ro/rss"},
                            {"HotNews.ro", "https://hotnews.ro/feed"},
                            {"G4Media", "https://www.g4media.ro/feed"}}}}},
            {"fi", "Suomi", {
                    {"FI", "Suomi", {
                            {"Yle Uutiset", "https://yle.fi/rss/uutiset/paauutiset"},
                            {"Helsingin Sanomat", "https://www.hs.fi/rss/tuoreimmat.xml"},
                            {"Iltalehti", "https://www.iltalehti.fi/rss/uutiset.xml"}}}}},
            {"sv", "Svenska", {
                    {"SE", "Sverige", {
                            {"SVT Nyheter", "https://www.svt.se/rss.xml"},
                            {"Dagens Nyheter", "https://www.dn.se/rss/"},
                            {"Svenska Dagbladet", "https://www.svd.se/feed/articles.rss"},
                            {"Expressen", "https://feeds.expressen.se/nyheter/"}}}}},
            {"vi", "Tiếng Việt", {
                    {"VN", "Việt Nam", {
                            {"VnExpress", "https://vnexpress.net/rss/tin-moi-nhat.rss"},
                            {"Tuổi Trẻ", "https://tuoitre.vn/rss/tin-moi-nhat.rss"},
                            {"Thanh Niên", "https://thanhnien.vn/rss/home.rss"}}},
                    {"GB", "Vương quốc Anh", {
                            {"BBC News Tiếng Việt", "https://feeds.bbci.co.uk/vietnamese/rss.xml"}}}}},
            {"tr", "Türkçe", {
                    {"TR", "Türkiye", {
                            {"NTV", "https://www.ntv.com.tr/gundem.rss"},
                            {"Hürriyet", "https://www.hurriyet.com.tr/rss/anasayfa"},
                            {"TRT Haber", "https://www.trthaber.com/sondakika.rss"}}},
                    {"GB", "Birleşik Krallık", {
                            {"BBC News Türkçe", "https://feeds.bbci.co.uk/turkce/rss.xml"}}},
                    {"DE", "Almanya", {
                            {"DW Türkçe", "https://rss.dw.com/rdf/rss-tur-all"}}}}},
            {"el", "Ελληνικά", {
                    {"GR", "Ελλάδα", {
                            {"Η Καθημερινή", "https://www.kathimerini.gr/feed/"},
                            {"ERT News", "https://www.ertnews.gr/feed"},
                            {"in.gr", "https://www.in.gr/feed/"}}}}},
            {"ru", "Русский", {
                    {"LV", "Латвия", {
                            {"Meduza", "https://meduza.io/rss/all"}}},
                    {"GB", "Великобритания", {
                            {"Русская служба Би-би-си", "https://feeds.bbci.co.uk/russian/rss.xml"}}},
                    {"DE", "Германия", {
                            {"DW на русском", "https://rss.dw.com/rdf/rss-ru-all"}}}}},
            {"uk", "Українська", {
                    {"UA", "Україна", {
                            {"Українська правда", "https://www.pravda.com.ua/rss/"},
                            {"Суспільне Новини", "https://suspilne.media/rss/all.rss"}}},
                    {"GB", "Велика Британія", {
                            {"BBC News Україна", "https://feeds.bbci.co.uk/ukrainian/rss.xml"}}},
                    {"DE", "Німеччина", {
                            {"DW Українською", "https://rss.dw.com/rdf/rss-ukr-all"}}}}},
            {"he", "עברית", {
                    {"IL", "ישראל", {
                            {"ynet", "https://www.ynet.co.il/Integration/StoryRss2.xml"},
                            {"וואלה", "https://rss.walla.co.il/feed/1"},
                            {"מעריב", "https://www.maariv.co.il/Rss/RssChadashot"},
                            {"הארץ", "https://www.haaretz.co.il/srv/rss---feedly"}}}}},
            {"ar", "العربية", {
                    {"QA", "قطر", {
                            {"الجزيرة", "https://www.aljazeera.net/aljazeerarss/a7c186be-1baa-4bd4-9d80-a84db769f779/"
                                        "73d0e1b4-532f-45ef-b135-bfdff8b8cab9"}}},
                    {"AE", "الإمارات العربية المتحدة", {
                            {"سكاي نيوز عربية", "https://www.skynewsarabia.com/rss.xml"}}},
                    {"GB", "المملكة المتحدة", {
                            {"بي بي سي عربي", "https://feeds.bbci.co.uk/arabic/rss.xml"}}},
                    {"FR", "فرنسا", {
                            {"فرانس 24", "https://www.france24.com/ar/rss"}}},
                    {"DE", "ألمانيا", {
                            {"دويتشه فيله", "https://rss.dw.com/rdf/rss-ar-all"}}}}},
            {"hi", "हिन्दी", {
                    {"IN", "भारत", {
                            {"अमर उजाला", "https://www.amarujala.com/rss/breaking-news.xml"},
                            {"आज तक", "https://www.aajtak.in/rssfeeds/?id=home"},
                            {"NDTV इंडिया", "https://feeds.feedburner.com/ndtvkhabar-latest"}}},
                    {"GB", "यूनाइटेड किंगडम", {
                            {"BBC News हिन्दी", "https://feeds.bbci.co.uk/hindi/rss.xml"}}},
                    {"DE", "जर्मनी", {
                            {"DW हिन्दी", "https://rss.dw.com/rdf/rss-hin-all"}}}}},
            {"th", "ไทย", {
                    {"TH", "ไทย", {
                            {"มติชน", "https://www.matichon.co.th/feed"},
                            {"ข่าวสด", "https://www.khaosod.co.th/feed"},
                            {"ประชาไท", "https://prachatai.com/rss.xml"}}},
                    {"GB", "สหราชอาณาจักร", {
                            {"บีบีซีไทย", "https://feeds.bbci.co.uk/thai/rss.xml"}}}}},
            {"zh-Hans", "简体中文", {
                    {"CN", "中国", {
                            {"中国新闻网", "https://www.chinanews.com.cn/rss/scroll-news.xml"}}},
                    {"GB", "英国", {
                            {"BBC News 中文", "https://feeds.bbci.co.uk/zhongwen/simp/rss.xml"}}},
                    {"FR", "法国", {
                            {"法国国际广播电台", "https://www.rfi.fr/cn/rss"}}},
                    {"DE", "德国", {
                            {"德国之声", "https://rss.dw.com/rdf/rss-chi-all"}}}}},
            {"zh-Hant", "繁體中文", {
                    {"TW", "臺灣", {
                            {"自由時報", "https://news.ltn.com.tw/rss/all.xml"}}},
                    {"HK", "香港", {
                            {"香港電台", "https://rthk.hk/rthk/news/rss/c_expressnews_clocal.xml"}}},
                    {"GB", "英國", {
                            {"BBC News 中文", "https://feeds.bbci.co.uk/zhongwen/trad/rss.xml"}}},
                    {"FR", "法國", {
                            {"法國國際廣播電台", "https://www.rfi.fr/tw/rss"}}}}},
            {"ja", "日本語", {
                    {"JP", "日本", {
                            {"NHKニュース", "https://www.nhk.or.jp/rss/news/cat0.xml"},
                            {"朝日新聞", "https://www.asahi.com/rss/asahi/newsheadlines.rdf"},
                            {"Yahoo!ニュース", "https://news.yahoo.co.jp/rss/topics/top-picks.xml"},
                            {"ITmedia NEWS", "https://rss.itmedia.co.jp/rss/2.0/news_bursts.xml"}}},
                    {"GB", "イギリス", {
                            {"BBC News 日本語", "https://feeds.bbci.co.uk/japanese/rss.xml"}}}}},
            {"ko", "한국어", {
                    {"KR", "대한민국", {
                            {"연합뉴스", "https://www.yna.co.kr/rss/news.xml"},
                            {"한겨레", "https://www.hani.co.kr/rss/"},
                            {"조선일보", "https://www.chosun.com/arc/outboundfeeds/rss/?outputType=xml"}}},
                    {"GB", "영국", {
                            {"BBC News 코리아", "https://feeds.bbci.co.uk/korean/rss.xml"}}}}},
    };
    return languages;
}

namespace {

// "de_AT.UTF-8@euro" -> "AT", "zh-Hant-TW" -> "TW", "de" -> "".
std::string RegionOf(const std::string& locale) {
    std::string part;
    bool first = true;
    for (size_t i = 0; i <= locale.size(); ++i) {
        const char c = i < locale.size() ? locale[i] : '\0';
        if (std::isalpha(static_cast<unsigned char>(c))) {
            part += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            continue;
        }
        if (!first && part.size() == 2) return part;
        if (c != '-' && c != '_') break;
        first = false;
        part.clear();
    }
    return {};
}

// Where the feeds of `language` are in `languages`: "pt-BR" is looked for as it is, then as "pt".
std::vector<NewsLanguage>::const_iterator OwnLanguage(const std::vector<NewsLanguage>& languages,
                                                      const std::string& language) {
    const auto of = [&](const std::string& tag) {
        return std::find_if(languages.begin(), languages.end(), [&](const NewsLanguage& l) { return l.tag == tag; });
    };
    const auto own = of(language);
    return own != languages.end() ? own : of(language.substr(0, language.find_first_of("-_")));
}

} // namespace

NewsSource FirstNewsSource(const std::string& language, const std::string& locale) {
    const bool known = OwnLanguage(NewsLanguages(), language) != NewsLanguages().end();
    return NewsLanguagesFor(known ? language : "en", known ? locale : "en-GB").front().countries.front().sources.front();
}

std::vector<NewsLanguage> NewsLanguagesFor(const std::string& language, const std::string& locale) {
    std::vector<NewsLanguage> languages = NewsLanguages();
    const auto found = OwnLanguage(languages, language);
    if (found == languages.end()) return languages;
    const auto own = languages.begin() + (found - languages.cbegin());
    std::rotate(languages.begin(), own, own + 1);
    // The region the desktop's formats are of, else the one its language names.
    for (const std::string& region : {RegionOf(locale), RegionOf(language)}) {
        std::vector<NewsCountry>& countries = languages.front().countries;
        const auto home = std::find_if(countries.begin(), countries.end(),
                                       [&](const NewsCountry& c) { return c.code == region; });
        if (home == countries.end()) continue;
        std::rotate(countries.begin(), home, home + 1);
        break;
    }
    return languages;
}

const NewsSource* FindNewsSource(const std::string& address) {
    for (const NewsLanguage& language : NewsLanguages()) {
        for (const NewsCountry& country : language.countries) {
            for (const NewsSource& source : country.sources) {
                if (source.address == address) return &source;
            }
        }
    }
    return nullptr;
}

} // namespace UltraDesktop
