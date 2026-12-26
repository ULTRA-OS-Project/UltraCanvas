// Apps/UltraDesktop/ui/UltraDesktopNewsSources.cpp
// The news feeds the widget board offers. See the header.
// Version: 0.3.0 - every country has a feed; the table is by country, the language beside each
// Version: 0.2.0 - FirstNewsSource: the feed a new desktop starts with
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopNewsSources.h"

#include "UltraDesktopCountries.h"

#include <algorithm>

namespace UltraDesktop {

const std::vector<NewsLanguage>& NewsLanguages() {
    static const std::vector<NewsLanguage> languages = {
            {"om", "Afaan Oromoo", "ET"},
            {"af", "Afrikaans", "ZA"},
            {"az", "Azərbaycan", "AZ"},
            {"id", "Bahasa Indonesia", "ID"},
            {"ms", "Bahasa Melayu", "MY"},
            {"bs", "Bosanski", "BA"},
            {"ca", "Català", "ES"},
            {"cs", "Čeština", "CZ"},
            {"cy", "Cymraeg", "GB"},
            {"da", "Dansk", "DK"},
            {"de", "Deutsch", "DE"},
            {"et", "Eesti", "EE"},
            {"en", "English", "GB"},
            {"es", "Español", "ES"},
            {"eu", "Euskara", "ES"},
            {"fil", "Filipino", "PH"},
            {"fr", "Français", "FR"},
            {"fo", "Føroyskt", "FO"},
            {"ga", "Gaeilge", "IE"},
            {"gd", "Gàidhlig", "GB"},
            {"gl", "Galego", "ES"},
            {"ha", "Hausa", "NG"},
            {"hr", "Hrvatski", "HR"},
            {"ig", "Igbo", "NG"},
            {"rw", "Ikinyarwanda", "RW"},
            {"is", "Íslenska", "IS"},
            {"it", "Italiano", "IT"},
            {"kl", "Kalaallisut", "GL"},
            {"sw", "Kiswahili", "TZ"},
            {"lv", "Latviešu", "LV"},
            {"lb", "Lëtzebuergesch", "LU"},
            {"lt", "Lietuvių", "LT"},
            {"hu", "Magyar", "HU"},
            {"mt", "Malti", "MT"},
            {"pcm", "Naijá", "NG"},
            {"nl", "Nederlands", "NL"},
            {"nb", "Norsk bokmål", "NO"},
            {"nn", "Norsk nynorsk", "NO"},
            {"uz", "Oʻzbekcha", "UZ"},
            {"pl", "Polski", "PL"},
            {"pt", "Português", "PT"},
            {"ro", "Română", "RO"},
            {"sq", "Shqip", "AL"},
            {"sk", "Slovenčina", "SK"},
            {"sl", "Slovenščina", "SI"},
            {"so", "Soomaali", "SO"},
            {"sr", "Srpski", "RS"},
            {"fi", "Suomi", "FI"},
            {"sv", "Svenska", "SE"},
            {"vi", "Tiếng Việt", "VN"},
            {"tr", "Türkçe", "TR"},
            {"tk", "Türkmen", "TM"},
            {"yo", "Yorùbá", "NG"},
            {"el", "Ελληνικά", "GR"},
            {"be", "Беларуская", "BY"},
            {"bg", "Български", "BG"},
            {"ky", "Кыргызча", "KG"},
            {"mk", "Македонски", "MK"},
            {"mn", "Монгол", "MN"},
            {"ru", "Русский", "RU"},
            {"tg", "Тоҷикӣ", "TJ"},
            {"uk", "Українська", "UA"},
            {"kk", "Қазақша", "KZ"},
            {"hy", "Հայերեն", "AM"},
            {"ka", "ქართული", "GE"},
            {"he", "עברית", "IL"},
            {"ur", "اردو", "PK"},
            {"ar", "العربية", ""},
            {"fa", "فارسی", "IR"},
            {"ps", "پښتو", "AF"},
            {"ti", "ትግርኛ", "ER"},
            {"am", "አማርኛ", "ET"},
            {"ne", "नेपाली", "NP"},
            {"mr", "मराठी", "IN"},
            {"hi", "हिन्दी", "IN"},
            {"bn", "বাংলা", "BD"},
            {"pa", "ਪੰਜਾਬੀ", "IN"},
            {"gu", "ગુજરાતી", "IN"},
            {"ta", "தமிழ்", "IN"},
            {"te", "తెలుగు", "IN"},
            {"kn", "ಕನ್ನಡ", "IN"},
            {"ml", "മലയാളം", "IN"},
            {"si", "සිංහල", "LK"},
            {"th", "ไทย", "TH"},
            {"lo", "ລາວ", "LA"},
            {"my", "မြန်မာ", "MM"},
            {"km", "ខ្មែរ", "KH"},
            {"ja", "日本語", "JP"},
            {"zh-Hans", "简体中文", "CN"},
            {"zh-Hant", "繁體中文", "TW"},
            {"ko", "한국어", "KR"}};
    return languages;
}

const std::vector<NewsCountry>& NewsCountries() {
    static const std::vector<NewsCountry> countries = {
            {"", {
                    {"en", "Deutsche Welle", "https://rss.dw.com/rdf/rss-en-all"},
                    {"en", "France 24", "https://www.france24.com/en/rss"},
                    {"en", "Al Jazeera", "https://www.aljazeera.com/xml/rss/all.xml"},
                    {"es", "BBC News Mundo", "https://feeds.bbci.co.uk/mundo/rss.xml"},
                    {"es", "Deutsche Welle", "https://rss.dw.com/rdf/rss-sp-all"},
                    {"es", "France 24", "https://www.france24.com/es/rss"},
                    {"fr", "BBC News Afrique", "https://feeds.bbci.co.uk/afrique/rss.xml"},
                    {"ar", "الجزيرة", "https://www.aljazeera.net/aljazeerarss/a7c186be-1baa-4bd4-9d80-a84db769f779/73d0e1b4-532f-45ef-b135-bfdff8b8cab9"},
                    {"ar", "بي بي سي عربي", "https://feeds.bbci.co.uk/arabic/rss.xml"},
                    {"ar", "فرانس 24", "https://www.france24.com/ar/rss"},
                    {"ar", "دويتشه فيله", "https://rss.dw.com/rdf/rss-ar-all"},
                    {"zh-Hans", "BBC News 中文", "https://feeds.bbci.co.uk/zhongwen/simp/rss.xml"},
                    {"zh-Hans", "法国国际广播电台", "https://www.rfi.fr/cn/rss"},
                    {"zh-Hans", "德国之声", "https://rss.dw.com/rdf/rss-chi-all"},
                    {"zh-Hant", "BBC News 中文", "https://feeds.bbci.co.uk/zhongwen/trad/rss.xml"},
                    {"zh-Hant", "法國國際廣播電台", "https://www.rfi.fr/tw/rss"},
                    {"sw", "BBC News Swahili", "https://feeds.bbci.co.uk/swahili/rss.xml"}}},
            {"AD", {
                    {"ca", "Diari d'Andorra", "https://www.diariandorra.ad/rss/home.xml"},
                    {"ca", "Bondia", "https://www.bondia.ad/rss.xml"},
                    {"ca", "Altaveu", "https://www.altaveu.com/uploads/feeds/feed_altaveu_ca.xml"}}},
            {"AE", {
                    {"ar", "سكاي نيوز عربية", "https://www.skynewsarabia.com/rss.xml"},
                    {"ar", "الإمارات اليوم", "https://www.emaratalyoum.com/arc/outboundfeeds/rss/?outputType=xml"},
                    {"en", "Khaleej Times", "https://www.khaleejtimes.com/api/v1/collections/top-section.rss"},
                    {"en", "Gulf News", "https://gulfnews.com/feed"},
                    {"en", "The National", "https://www.thenationalnews.com/arc/outboundfeeds/rss/?outputType=xml"}}},
            {"AF", {
                    {"fa", "هشت صبح", "https://8am.media/fa/feed/"},
                    {"fa", "اطلاعات روز", "https://www.etilaatroz.com/feed/"},
                    {"ps", "بي بي سي پښتو", "https://feeds.bbci.co.uk/pashto/rss.xml"},
                    {"en", "Khaama Press", "https://www.khaama.com/feed/"},
                    {"en", "Amu TV", "https://amu.tv/feed/"},
                    {"en", "Ariana News", "https://www.ariananews.af/feed/"}}},
            {"AG", {
                    {"en", "Antigua Observer", "https://antiguaobserver.com/feed/"},
                    {"en", "Antigua.news", "https://antigua.news/feed/"},
                    {"en", "ABS", "https://abstvradio.com/feed/"}}},
            {"AL", {
                    {"sq", "Balkanweb", "https://www.balkanweb.com/feed/"},
                    {"sq", "Reporter.al", "https://www.reporter.al/feed/"},
                    {"en", "Tirana Times", "https://www.tiranatimes.com/feed/"},
                    {"en", "Euronews Albania", "https://euronews.al/en/feed/"}}},
            {"AM", {
                    {"hy", "Հետք", "https://hetq.am/hy/rss"},
                    {"hy", "Ազատություն", "https://www.azatutyun.am/api/"},
                    {"hy", "CivilNet", "https://civilnet.am/hy/rss"},
                    {"en", "Hetq", "https://hetq.am/en/rss"},
                    {"en", "EVN Report", "https://evnreport.com/feed/"}}},
            {"AO", {
                    {"pt", "O País", "https://opais.ao/feed/"},
                    {"pt", "Maka Angola", "https://www.makaangola.org/feed/"},
                    {"pt", "Folha 8", "https://jornalf8.net/feed/"},
                    {"pt", "Expansão", "https://expansao.co.ao/rss"}}},
            {"AR", {
                    {"es", "Clarín", "https://www.clarin.com/rss/lo-ultimo/"},
                    {"es", "La Nación", "https://www.lanacion.com.ar/arc/outboundfeeds/rss/?outputType=xml"},
                    {"es", "Infobae", "https://www.infobae.com/arc/outboundfeeds/rss/"},
                    {"es", "Página/12", "https://www.pagina12.com.ar/arc/outboundfeeds/rss/portada"}}},
            {"AT", {
                    {"de", "ORF News", "https://rss.orf.at/news.xml"},
                    {"de", "DER STANDARD", "https://www.derstandard.at/rss"},
                    {"de", "Die Presse", "https://www.diepresse.com/rss"},
                    {"de", "Kurier", "https://kurier.at/xml/rssd"},
                    {"en", "The Local Austria", "https://feeds.thelocal.com/rss/at"}}},
            {"AU", {
                    {"en", "ABC News", "https://www.abc.net.au/news/feed/51120/rss.xml"},
                    {"en", "The Guardian - Australia", "https://www.theguardian.com/australia-news/rss"},
                    {"en", "The Sydney Morning Herald", "https://www.smh.com.au/rss/feed.xml"},
                    {"en", "Crikey", "https://www.crikey.com.au/feed/"},
                    {"en", "The Conversation", "https://theconversation.com/au/articles.atom"}}},
            {"AZ", {
                    {"az", "APA", "https://apa.az/rss"},
                    {"az", "Trend", "https://az.trend.az/feeds/index.rss"},
                    {"az", "BBC News Azərbaycanca", "https://feeds.bbci.co.uk/azeri/rss.xml"},
                    {"en", "Trend", "https://en.trend.az/feeds/index.rss"},
                    {"en", "OC Media", "https://oc-media.org/feed/"}}},
            {"BA", {
                    {"bs", "Klix", "https://www.klix.ba/rss"},
                    {"bs", "N1", "https://n1info.ba/feed/"},
                    {"bs", "Oslobođenje", "https://www.oslobodjenje.ba/rss.xml"},
                    {"bs", "Radio Sarajevo", "https://radiosarajevo.ba/rss"},
                    {"bs", "Al Jazeera Balkans", "https://balkans.aljazeera.net/rss.xml"},
                    {"sr", "Nezavisne novine", "https://www.nezavisne.com/rss/najnovije"},
                    {"en", "Sarajevo Times", "https://sarajevotimes.com/feed/"}}},
            {"BB", {
                    {"en", "Barbados Today", "https://barbadostoday.bb/feed/"},
                    {"en", "Nation News", "https://nationnews.com/feed/"},
                    {"en", "CBC Barbados", "https://www.cbc.bb/feed/"}}},
            {"BD", {
                    {"bn", "প্রথম আলো", "https://www.prothomalo.com/feed/"},
                    {"bn", "বিবিসি বাংলা", "https://feeds.bbci.co.uk/bengali/rss.xml"},
                    {"en", "Prothom Alo English", "https://en.prothomalo.com/feed/"}}},
            {"BE", {
                    {"fr", "RTBF Info", "https://rss.rtbf.be/article/rss/highlight_rtbf_info.xml"},
                    {"fr", "Le Soir", "https://www.lesoir.be/rss/2/cible_principale"},
                    {"fr", "La Libre", "https://www.lalibre.be/arc/outboundfeeds/rss/?outputType=xml"},
                    {"nl", "VRT NWS", "https://www.vrt.be/vrtnws/nl.rss.headlines.xml"},
                    {"nl", "Het Laatste Nieuws", "https://www.hln.be/home/rss.xml"},
                    {"nl", "De Morgen", "https://www.demorgen.be/in-het-nieuws/rss.xml"},
                    {"de", "BRF Nachrichten", "https://brf.be/feed/"}}},
            {"BF", {
                    {"fr", "Lefaso.net", "https://lefaso.net/spip.php?page=backend"},
                    {"fr", "Burkina 24", "https://burkina24.com/feed/"},
                    {"fr", "Wakat Séra", "https://www.wakatsera.com/feed/"}}},
            {"BG", {
                    {"bg", "Дневник", "https://www.dnevnik.bg/rss/"},
                    {"bg", "Капитал", "https://www.capital.bg/rss/"},
                    {"bg", "Mediapool", "https://www.mediapool.bg/rss"},
                    {"bg", "24 часа", "https://www.24chasa.bg/rss"},
                    {"en", "Novinite", "https://www.novinite.com/services/news_rdf.php"},
                    {"en", "The Sofia Globe", "https://sofiaglobe.com/feed/"}}},
            {"BH", {
                    {"ar", "البلاد", "https://www.albiladpress.com/rss"},
                    {"ar", "مرآة البحرين", "https://bahrainmirror.com/rss.xml"}}},
            {"BI", {
                    {"fr", "Iwacu", "https://www.iwacu-burundi.org/feed/"},
                    {"fr", "SOS Médias Burundi", "https://www.sosmediasburundi.org/feed/"},
                    {"fr", "Yaga", "https://www.yaga-burundi.com/feed/"},
                    {"fr", "ABP", "https://abpinfo.bi/feed/"}}},
            {"BJ", {
                    {"fr", "La Nouvelle Tribune", "https://lanouvelletribune.info/feed/"},
                    {"fr", "24 Heures au Bénin", "https://www.24haubenin.info/spip.php?page=backend"}}},
            {"BN", {
                    {"en", "The Scoop", "https://thescoop.co/feed/"},
                    {"en", "The Bruneian", "https://thebruneian.news/feed/"}}},
            {"BO", {
                    {"es", "Los Tiempos", "https://www.lostiempos.com/rss/portada"},
                    {"es", "La Razón", "https://larazon.bo/feed/"},
                    {"es", "El Deber", "https://eldeber.com.bo/feed/"},
                    {"es", "ABI", "https://abi.bo/feed"}}},
            {"BR", {
                    {"pt", "Agência Brasil", "https://agenciabrasil.ebc.com.br/rss/ultimasnoticias/feed.xml"},
                    {"pt", "g1", "https://g1.globo.com/rss/g1/"},
                    {"pt", "Folha de S.Paulo", "https://feeds.folha.uol.com.br/emcimadahora/rss091.xml"},
                    {"pt", "BBC News Brasil", "https://feeds.bbci.co.uk/portuguese/rss.xml"}}},
            {"BS", {
                    {"en", "Our News", "https://ournews.bs/feed/"},
                    {"en", "ZNS", "https://znsbahamas.com/feed/"}}},
            {"BT", {
                    {"en", "Kuensel", "https://kuenselonline.com/feed/posts"},
                    {"en", "The Bhutanese", "https://thebhutanese.bt/feed/"},
                    {"en", "BBS", "https://www.bbs.bt/feed/"},
                    {"en", "Business Bhutan", "https://businessbhutan.bt/feed/"}}},
            {"BW", {
                    {"en", "Mmegi", "https://www.mmegi.bw/rssFeed/1"},
                    {"en", "The Voice", "https://thevoicebw.com/feed/"}}},
            {"BY", {
                    {"be", "Радыё Свабода", "https://www.svaboda.org/api/"},
                    {"be", "Новы час", "https://novychas.online/rss"},
                    {"be", "Белсат", "https://belsat.eu/rss"},
                    {"ru", "Зеркало", "https://news.zerkalo.io/rss/all.rss"},
                    {"en", "Belsat", "https://en.belsat.eu/rss"}}},
            {"BZ", {
                    {"en", "Amandala", "https://amandala.com.bz/news/feed/"},
                    {"en", "Breaking Belize News", "https://www.breakingbelizenews.com/feed/"}}},
            {"CA", {
                    {"en", "CBC News", "https://www.cbc.ca/webfeed/rss/rss-topstories"},
                    {"en", "Global News", "https://globalnews.ca/feed/"},
                    {"en", "The Globe and Mail", "https://www.theglobeandmail.com/arc/outboundfeeds/rss/category/canada/"},
                    {"en", "National Post", "https://nationalpost.com/feed/"},
                    {"fr", "Radio-Canada", "https://ici.radio-canada.ca/info/rss/info/a-la-une"},
                    {"fr", "La Presse", "https://www.lapresse.ca/actualites/rss"},
                    {"fr", "Le Devoir", "https://www.ledevoir.com/rss/manchettes.xml"}}},
            {"CD", {
                    {"fr", "Radio Okapi", "https://www.radiookapi.net/feed"},
                    {"fr", "Actualite.cd", "https://actualite.cd/feed/"},
                    {"fr", "Politico.cd", "https://www.politico.cd/feed"}}},
            {"CF", {
                    {"fr", "Radio Ndeke Luka", "https://www.radiondekeluka.org/feed/"},
                    {"fr", "Corbeau News", "https://corbeaunews-centrafrique.org/feed/"},
                    {"fr", "Oubangui Médias", "https://oubanguimedias.com/feed/"}}},
            {"CG", {
                    {"fr", "Les Dépêches de Brazzaville", "https://www.adiac-congo.com/flux_rss_home"},
                    {"fr", "Journal de Brazza", "https://www.journaldebrazza.com/feed/"},
                    {"fr", "Vox Congo", "https://vox.cg/feed/"}}},
            {"CH", {
                    {"de", "SRF News", "https://www.srf.ch/news/bnf/rss/1646"},
                    {"de", "Neue Zürcher Zeitung", "https://www.nzz.ch/recent.rss"},
                    {"fr", "RTS Info", "https://www.rts.ch/info/?format=rss/news"},
                    {"fr", "Le Temps", "https://www.letemps.ch/articles.rss"},
                    {"en", "The Local Switzerland", "https://feeds.thelocal.com/rss/ch"}}},
            {"CI", {
                    {"fr", "Abidjan.net", "https://news.abidjan.net/rss/sport.xml"},
                    {"fr", "Fraternité Matin", "https://www.fratmat.info/rssFeed/0"},
                    {"fr", "Connectionivoirienne", "https://connectionivoirienne.net/feed/"},
                    {"fr", "Linfodrome", "https://www.linfodrome.com/rss"}}},
            {"CL", {
                    {"es", "La Tercera", "https://www.latercera.com/arc/outboundfeeds/rss/?outputType=xml"},
                    {"es", "BioBioChile", "https://www.biobiochile.cl/static/feed-rss"},
                    {"es", "Cooperativa", "https://www.cooperativa.cl/noticias/site/tax/port/all/rss____1.xml"}}},
            {"CM", {
                    {"fr", "Journal du Cameroun", "https://www.journalducameroun.com/feed/"},
                    {"fr", "Actu Cameroun", "https://actucameroun.com/feed/"},
                    {"en", "Mimi Mefo Info", "https://mimimefoinfos.com/feed/"}}},
            {"CN", {
                    {"zh-Hans", "中国新闻网", "https://www.chinanews.com.cn/rss/scroll-news.xml"},
                    {"zh-Hans", "爱范儿", "https://www.ifanr.com/feed"},
                    {"zh-Hans", "IT之家", "https://www.ithome.com/rss/"},
                    {"zh-Hans", "奇客Solidot", "https://www.solidot.org/index.rss"},
                    {"zh-Hans", "中国数字时代", "https://chinadigitaltimes.net/chinese/feed/"},
                    {"zh-Hans", "中国新闻网 - 国际", "https://www.chinanews.com.cn/rss/world.xml"},
                    {"en", "Global Times", "https://www.globaltimes.cn/rss/outbrain.xml"},
                    {"en", "China Digital Times", "https://chinadigitaltimes.net/feed/"},
                    {"en", "CGTN", "https://www.cgtn.com/subscribe/rss/section/china.xml"}}},
            {"CO", {
                    {"es", "El Tiempo", "https://www.eltiempo.com/rss/colombia.xml"},
                    {"es", "El Espectador", "https://www.elespectador.com/arc/outboundfeeds/discover/"},
                    {"es", "Semana", "https://www.semana.com/arc/outboundfeeds/rss/?outputType=xml"}}},
            {"CR", {
                    {"es", "La Nación", "https://www.nacion.com/arc/outboundfeeds/rss/?outputType=xml"},
                    {"es", "El Observador", "https://observador.cr/feed/"},
                    {"es", "Semanario Universidad", "https://semanariouniversidad.com/feed/"},
                    {"en", "The Tico Times", "https://ticotimes.net/feed"}}},
            {"CU", {
                    {"es", "Cubadebate", "https://www.cubadebate.cu/feed/"},
                    {"es", "14ymedio", "https://www.14ymedio.com/rss/"},
                    {"es", "CiberCuba", "https://www.cibercuba.com/rss.xml"},
                    {"es", "Diario de Cuba", "https://diariodecuba.com/rss.xml"}}},
            {"CV", {
                    {"pt", "A Nação", "https://www.anacao.cv/feed/"},
                    {"pt", "Expresso das Ilhas", "https://expressodasilhas.cv/rss"}}},
            {"CY", {
                    {"el", "Φιλελεύθερος", "https://www.philenews.com/feed/"},
                    {"el", "Πολίτης", "https://politis.com.cy/feed"},
                    {"el", "Sigmalive", "https://www.sigmalive.com/rss"},
                    {"tr", "Yenidüzen", "https://www.yeniduzen.com/rss"},
                    {"en", "Cyprus Mail", "https://cyprus-mail.com/feed/"},
                    {"en", "In-Cyprus", "https://in-cyprus.philenews.com/feed/"}}},
            {"CZ", {
                    {"cs", "ČT24", "https://ct24.ceskatelevize.cz/rss/hlavni-zpravy"},
                    {"cs", "iROZHLAS", "https://www.irozhlas.cz/rss/irozhlas"},
                    {"cs", "Novinky.cz", "https://www.novinky.cz/rss"},
                    {"cs", "iDNES.cz", "https://servis.idnes.cz/rss.aspx?c=zpravodaj"},
                    {"en", "Radio Prague International", "https://english.radio.cz/rcz-rss/en"},
                    {"en", "Expats.cz", "https://www.expats.cz/feed/"}}},
            {"DE", {
                    {"de", "tagesschau", "https://www.tagesschau.de/index~rss2.xml"},
                    {"de", "DER SPIEGEL", "https://www.spiegel.de/schlagzeilen/index.rss"},
                    {"de", "DIE ZEIT", "https://newsfeed.zeit.de/index"},
                    {"de", "Frankfurter Allgemeine", "https://www.faz.net/rss/aktuell/"},
                    {"de", "Süddeutsche Zeitung", "https://rss.sueddeutsche.de/rss/Topthemen"},
                    {"de", "n-tv", "https://www.n-tv.de/rss"},
                    {"de", "Deutsche Welle", "https://rss.dw.com/rdf/rss-de-all"},
                    {"de", "heise online", "https://www.heise.de/rss/heise-atom.xml"},
                    {"de", "kicker", "https://newsfeed.kicker.de/news/aktuell"},
                    {"en", "The Local Germany", "https://feeds.thelocal.com/rss/de"}}},
            {"DJ", {
                    {"fr", "La Nation", "https://www.lanation.dj/feed/"},
                    {"fr", "Human Village", "https://human-village.org/spip.php?page=backend"},
                    {"fr", "ADI", "https://www.adi.dj/rss"}}},
            {"DK", {
                    {"da", "DR Nyheder", "https://www.dr.dk/nyheder/service/feeds/allenyheder"},
                    {"da", "Politiken", "https://politiken.dk/rss/senestenyt.rss"},
                    {"da", "Ingeniøren", "https://ing.dk/rss/nyheder"},
                    {"en", "The Local Denmark", "https://feeds.thelocal.com/rss/dk"}}},
            {"DM", {
                    {"en", "Dominica News Online", "https://dominicanewsonline.com/news/feed/"},
                    {"en", "Emonews", "https://emonewsdm.com/feed.xml"}}},
            {"DO", {
                    {"es", "Diario Libre", "https://www.diariolibre.com/rss/portada.xml"},
                    {"es", "Hoy", "https://hoy.com.do/rss/home.xml"}}},
            {"DZ", {
                    {"ar", "الشروق", "https://www.echoroukonline.com/feed"},
                    {"ar", "النهار", "https://www.ennaharonline.com/feed/"},
                    {"fr", "TSA", "https://www.tsa-algerie.com/feed/"}}},
            {"EC", {
                    {"es", "El Universo", "https://www.eluniverso.com/arc/outboundfeeds/rss/?outputType=xml"},
                    {"es", "El Comercio", "https://www.elcomercio.com/feed/"},
                    {"es", "Primicias", "https://www.primicias.ec/rss/home.xml"}}},
            {"EE", {
                    {"et", "ERR", "https://www.err.ee/rss"},
                    {"et", "Postimees", "https://www.postimees.ee/rss"},
                    {"et", "Õhtuleht", "https://www.ohtuleht.ee/rss"},
                    {"ru", "ERR", "https://rus.err.ee/rss"},
                    {"en", "ERR News", "https://news.err.ee/rss"}}},
            {"EG", {
                    {"ar", "الشروق", "https://www.shorouknews.com/egypt/rss"},
                    {"ar", "القاهرة 24", "https://www.cairo24.com/rss.aspx"},
                    {"en", "Egypt Independent", "https://egyptindependent.com/feed/"},
                    {"en", "Daily News Egypt", "https://www.dailynewsegypt.com/feed/"},
                    {"en", "Mada Masr", "https://www.madamasr.com/en/feed/"}}},
            {"ER", {
                    {"en", "Awate", "https://awate.com/feed/"},
                    {"en", "allAfrica - Eritrea", "https://allafrica.com/tools/headlines/rdf/eritrea/headlines.rdf"},
                    {"ti", "ቢቢሲ ትግርኛ", "https://feeds.bbci.co.uk/tigrinya/rss.xml"}}},
            {"ES", {
                    {"ca", "VilaWeb", "https://www.vilaweb.cat/feed/"},
                    {"ca", "Ara", "https://www.ara.cat/rss/"},
                    {"ca", "Nació Digital", "https://www.naciodigital.cat/rss"},
                    {"es", "El País", "https://feeds.elpais.com/mrss-s/pages/ep/site/elpais.com/portada"},
                    {"es", "El Mundo", "https://e00-elmundo.uecdn.es/rss/portada.xml"},
                    {"es", "La Vanguardia", "https://www.lavanguardia.com/rss/home.xml"},
                    {"es", "Marca", "https://e00-marca.uecdn.es/rss/portada.xml"},
                    {"es", "Xataka", "https://www.xataka.com/feedburner.xml"},
                    {"en", "El País in English", "https://feeds.elpais.com/mrss-s/pages/ep/site/english.elpais.com/portada"},
                    {"eu", "Berria", "https://www.berria.eus/uploads/feeds/feed_berria_eu.xml"},
                    {"eu", "Argia", "https://www.argia.eus/rss/haria"},
                    {"gl", "Nós Diario", "https://www.nosdiario.gal/rss/"},
                    {"gl", "Praza Pública", "https://praza.gal/rss/novas"}}},
            {"ET", {
                    {"en", "Addis Fortune", "https://addisfortune.news/feed/"},
                    {"am", "ቢቢሲ አማርኛ", "https://feeds.bbci.co.uk/amharic/rss.xml"},
                    {"am", "ፋና", "https://www.fanamc.com/feed/"},
                    {"om", "BBC News Afaan Oromoo", "https://feeds.bbci.co.uk/afaanoromoo/rss.xml"}}},
            {"FI", {
                    {"fi", "Yle Uutiset", "https://yle.fi/rss/uutiset/paauutiset"},
                    {"fi", "Helsingin Sanomat", "https://www.hs.fi/rss/tuoreimmat.xml"},
                    {"fi", "Iltalehti", "https://www.iltalehti.fi/rss/uutiset.xml"},
                    {"sv", "Hufvudstadsbladet", "https://www.hbl.fi/feeds/feed.rss"},
                    {"en", "Yle News", "https://yle.fi/rss/news"}}},
            {"FJ", {
                    {"en", "FBC News", "https://www.fbcnews.com.fj/feed/"},
                    {"en", "Islands Business", "https://islandsbusiness.com/feed/"}}},
            {"FM", {
                    {"en", "Pacific Island Times", "https://www.pacificislandtimes.com/blog-feed.xml"}}},
            {"FO", {
                    {"fo", "Kringvarp Føroya", "https://kvf.fo/rss.xml"}}},
            {"FR", {
                    {"fr", "Le Monde", "https://www.lemonde.fr/rss/une.xml"},
                    {"fr", "franceinfo", "https://www.francetvinfo.fr/titres.rss"},
                    {"fr", "Le Figaro", "https://www.lefigaro.fr/rss/figaro_actualites.xml"},
                    {"fr", "France 24", "https://www.france24.com/fr/rss"},
                    {"fr", "RFI", "https://www.rfi.fr/fr/rss"},
                    {"fr", "L'Équipe", "https://dwh.lequipe.fr/api/edito/rss?path=/"},
                    {"fr", "Futura", "https://www.futura-sciences.com/rss/actualites.xml"},
                    {"en", "The Local France", "https://feeds.thelocal.com/rss/fr"}}},
            {"GA", {
                    {"fr", "Gabon Review", "https://www.gabonreview.com/feed/"},
                    {"fr", "Gabon Media Time", "https://gabonmediatime.com/feed/"},
                    {"fr", "Gabonactu", "https://gabonactu.com/feed/"}}},
            {"GB", {
                    {"en", "BBC News - World", "https://feeds.bbci.co.uk/news/world/rss.xml"},
                    {"en", "BBC News - Top stories", "https://feeds.bbci.co.uk/news/rss.xml"},
                    {"en", "BBC Sport", "https://feeds.bbci.co.uk/sport/rss.xml"},
                    {"en", "The Guardian - World", "https://www.theguardian.com/world/rss"},
                    {"en", "Sky News", "https://feeds.skynews.com/feeds/rss/home.xml"},
                    {"cy", "Golwg360", "https://golwg.360.cymru/ffrwd"},
                    {"cy", "BBC Cymru Fyw", "https://feeds.bbci.co.uk/cymrufyw/rss.xml"},
                    {"gd", "BBC Naidheachdan", "https://feeds.bbci.co.uk/naidheachdan/rss.xml"}}},
            {"GD", {
                    {"en", "NOW Grenada", "https://nowgrenada.com/feed/"}}},
            {"GE", {
                    {"ka", "ნეტგაზეთი", "https://netgazeti.ge/feed/"},
                    {"ka", "ონ.გე", "https://on.ge/rss"},
                    {"ka", "რადიო თავისუფლება", "https://www.radiotavisupleba.ge/api/"},
                    {"ka", "პუბლიკა", "https://publika.ge/feed/"},
                    {"en", "Civil Georgia", "https://civil.ge/feed"}}},
            {"GH", {
                    {"en", "MyJoyOnline", "https://www.myjoyonline.com/feed/"},
                    {"en", "3News", "https://3news.com/feed/"}}},
            {"GL", {
                    {"kl", "KNR", "https://knr.gl/rss"},
                    {"da", "KNR", "https://knr.gl/da/rss"}}},
            {"GM", {
                    {"en", "The Point", "https://thepoint.gm/posts/rss/xml"},
                    {"en", "Kerr Fatou", "https://www.kerrfatou.com/feed/"},
                    {"en", "The Gambia Journal", "https://gambiaj.com/feed/"},
                    {"en", "The Alkamba Times", "https://alkambatimes.com/feed/"}}},
            {"GN", {
                    {"fr", "Africaguinee", "https://www.africaguinee.com/feed/"},
                    {"fr", "Mosaïque Guinée", "https://mosaiqueguinee.com/feed/"},
                    {"fr", "Guinée360", "https://www.guinee360.com/feed/"}}},
            {"GQ", {
                    {"es", "AhoraEG", "https://ahoraeg.com/feed"},
                    {"es", "Real Equatorial Guinea", "https://realequatorialguinea.com/feed/"},
                    {"es", "Diario Rombe", "https://diariorombe.es/feed/"}}},
            {"GR", {
                    {"el", "ERT News", "https://www.ertnews.gr/feed"},
                    {"el", "Η Καθημερινή", "https://www.kathimerini.gr/feed/"},
                    {"el", "in.gr", "https://www.in.gr/feed/"},
                    {"en", "Greek Reporter", "https://greekreporter.com/feed/"}}},
            {"GT", {
                    {"es", "Prensa Libre", "https://www.prensalibre.com/feed/"},
                    {"es", "La Hora", "https://lahora.gt/feed/"},
                    {"es", "Prensa Comunitaria", "https://prensacomunitaria.org/feed/"},
                    {"es", "República", "https://republica.gt/feed/"}}},
            {"GW", {
                    {"pt", "O Democrata", "https://www.odemocratagb.com/?feed=rss2"},
                    {"pt", "Rádio Capital FM", "https://www.capitalnews.gw/feed.xml"},
                    {"en", "allAfrica - Guinea-Bissau", "https://allafrica.com/tools/headlines/rdf/guineabissau/headlines.rdf"}}},
            {"GY", {
                    {"en", "Kaieteur News", "https://www.kaieteurnewsonline.com/feed/"},
                    {"en", "Guyana Chronicle", "https://guyanachronicle.com/feed/"},
                    {"en", "Demerara Waves", "https://demerarawaves.com/feed/"}}},
            {"HK", {
                    {"zh-Hant", "香港電台", "https://rthk.hk/rthk/news/rss/c_expressnews_clocal.xml"},
                    {"zh-Hant", "獨立媒體", "https://www.inmediahk.net/rss.xml"},
                    {"en", "South China Morning Post", "https://www.scmp.com/rss/91/feed"},
                    {"en", "Hong Kong Free Press", "https://hongkongfp.com/feed/"},
                    {"en", "RTHK", "https://rthk.hk/rthk/news/rss/e_expressnews_elocal.xml"}}},
            {"HN", {
                    {"es", "Proceso Digital", "https://proceso.hn/feed/"},
                    {"es", "Criterio", "https://criterio.hn/feed/"},
                    {"es", "Contracorriente", "https://contracorriente.red/feed/"}}},
            {"HR", {
                    {"hr", "Index.hr", "https://www.index.hr/rss"},
                    {"hr", "24sata", "https://www.24sata.hr/feeds/najnovije.xml"},
                    {"hr", "Jutarnji list", "https://www.jutarnji.hr/feed"},
                    {"hr", "N1", "https://n1info.hr/feed/"},
                    {"en", "Croatia Week", "https://www.croatiaweek.com/feed/"},
                    {"en", "Total Croatia News", "https://total-croatia-news.com/feed/"}}},
            {"HT", {
                    {"fr", "Le Nouvelliste", "https://lenouvelliste.com/rss.xml"},
                    {"fr", "HaïtiLibre", "https://www.haitilibre.com/rss-flash.php"},
                    {"en", "The Haitian Times", "https://haitiantimes.com/feed/"}}},
            {"HU", {
                    {"hu", "HVG", "https://hvg.hu/rss"},
                    {"hu", "Telex", "https://telex.hu/rss"},
                    {"hu", "444", "https://444.hu/feed"},
                    {"hu", "Index", "https://index.hu/24ora/rss/"},
                    {"en", "Hungary Today", "https://hungarytoday.hu/feed/"},
                    {"en", "Daily News Hungary", "https://dailynewshungary.com/feed/"}}},
            {"ID", {
                    {"id", "ANTARA News", "https://www.antaranews.com/rss/terkini.xml"},
                    {"id", "CNN Indonesia", "https://www.cnnindonesia.com/rss"},
                    {"id", "SINDOnews", "https://www.sindonews.com/feed"},
                    {"id", "BBC News Indonesia", "https://feeds.bbci.co.uk/indonesia/rss.xml"},
                    {"en", "ANTARA News", "https://en.antaranews.com/rss/news.xml"}}},
            {"IE", {
                    {"en", "RTÉ News", "https://www.rte.ie/feeds/rss/?index=/news/"},
                    {"en", "The Irish Times", "https://www.irishtimes.com/arc/outboundfeeds/feed-irish-news/?from=0&size=20"},
                    {"en", "TheJournal.ie", "https://www.thejournal.ie/feed/"},
                    {"ga", "Tuairisc", "https://tuairisc.ie/feed/"}}},
            {"IL", {
                    {"he", "ynet", "https://www.ynet.co.il/Integration/StoryRss2.xml"},
                    {"he", "וואלה", "https://rss.walla.co.il/feed/1"},
                    {"he", "מעריב", "https://www.maariv.co.il/Rss/RssChadashot"},
                    {"he", "הארץ", "https://www.haaretz.co.il/srv/rss---feedly"},
                    {"en", "The Jerusalem Post", "https://www.jpost.com/rss/rssfeedsfrontpage.aspx"},
                    {"en", "Haaretz", "https://www.haaretz.com/srv/haaretz-latest-headlines"},
                    {"ar", "عرب 48", "https://www.arab48.com/rss"}}},
            {"IN", {
                    {"hi", "अमर उजाला", "https://www.amarujala.com/rss/breaking-news.xml"},
                    {"hi", "आज तक", "https://www.aajtak.in/rssfeeds/?id=home"},
                    {"hi", "NDTV इंडिया", "https://feeds.feedburner.com/ndtvkhabar-latest"},
                    {"hi", "BBC News हिन्दी", "https://feeds.bbci.co.uk/hindi/rss.xml"},
                    {"hi", "दैनिक भास्कर", "https://www.bhaskar.com/rss-v1--category-1061.xml"},
                    {"en", "The Hindu", "https://www.thehindu.com/news/national/feeder/default.rss"},
                    {"en", "NDTV", "https://feeds.feedburner.com/ndtvnews-top-stories"},
                    {"en", "The Times of India", "https://timesofindia.indiatimes.com/rssfeedstopstories.cms"},
                    {"ta", "பிபிசி தமிழ்", "https://feeds.bbci.co.uk/tamil/rss.xml"},
                    {"ta", "இந்து தமிழ்", "https://www.hindutamil.in/feed/"},
                    {"ta", "தினமணி", "https://www.dinamani.com/stories.rss"},
                    {"te", "బీబీసీ తెలుగు", "https://feeds.bbci.co.uk/telugu/rss.xml"},
                    {"te", "News18 తెలుగు", "https://telugu.news18.com/commonfeeds/v1/tel/rss/andhra-pradesh.xml"},
                    {"mr", "बीबीसी मराठी", "https://feeds.bbci.co.uk/marathi/rss.xml"},
                    {"mr", "News18 लोकमत", "https://news18marathi.com/commonfeeds/v1/mar/rss/latest.xml"},
                    {"gu", "બીબીસી ગુજરાતી", "https://feeds.bbci.co.uk/gujarati/rss.xml"},
                    {"pa", "ਬੀਬੀਸੀ ਪੰਜਾਬੀ", "https://feeds.bbci.co.uk/punjabi/rss.xml"},
                    {"kn", "ಪ್ರಜಾವಾಣಿ", "https://www.prajavani.net/feed/"},
                    {"kn", "ವಿಜಯ ಕರ್ನಾಟಕ", "https://vijaykarnataka.com/langapi/sitemap/gstandrssfeed.xml"},
                    {"ur", "سیاست", "https://urdu.siasat.com/feed/"},
                    {"ml", "ഏഷ്യാനെറ്റ് ന്യൂസ്", "https://www.asianetnews.com/rss"},
                    {"ml", "റിപ്പോർട്ടർ", "https://www.reporterlive.com/feed/"},
                    {"ml", "മാതൃഭൂമി", "https://www.mathrubhumi.com/rss"}}},
            {"IQ", {
                    {"ar", "شفق نيوز", "https://shafaq.com/ar?rss=1"},
                    {"ar", "السومرية", "https://www.alsumaria.tv/Rss/News"},
                    {"ar", "بغداد اليوم", "https://baghdadtoday.news/rss.xml"},
                    {"ar", "المدى", "https://almadapaper.net/feed/"},
                    {"en", "Shafaq News", "https://shafaq.com/en?rss=1"},
                    {"en", "Iraqi News", "https://www.iraqinews.com/feed/"}}},
            {"IR", {
                    {"fa", "ایسنا", "https://www.isna.ir/rss"},
                    {"fa", "مهر", "https://www.mehrnews.com/rss"},
                    {"fa", "ایرنا", "https://www.irna.ir/rss"},
                    {"fa", "بی‌بی‌سی فارسی", "https://feeds.bbci.co.uk/persian/rss.xml"},
                    {"fa", "ایران اینترنشنال", "https://www.iranintl.com/fa/feed"},
                    {"fa", "رادیو فردا", "https://www.radiofarda.com/api/"},
                    {"fa", "دویچه وله فارسی", "https://rss.dw.com/rdf/rss-per-all"},
                    {"fa", "آر اف آی", "https://www.rfi.fr/fa/rss"},
                    {"en", "Tehran Times", "https://www.tehrantimes.com/rss"},
                    {"en", "Mehr News", "https://en.mehrnews.com/rss"}}},
            {"IS", {
                    {"is", "RÚV", "https://www.ruv.is/rss/frettir"},
                    {"is", "Morgunblaðið", "https://www.mbl.is/feeds/fp/"},
                    {"is", "Vísir", "https://www.visir.is/rss/allt"},
                    {"is", "Heimildin", "https://heimildin.is/rss/"},
                    {"en", "Iceland Review", "https://www.icelandreview.com/feed/"},
                    {"en", "The Reykjavík Grapevine", "https://grapevine.is/feed/"}}},
            {"IT", {
                    {"it", "ANSA", "https://www.ansa.it/sito/ansait_rss.xml"},
                    {"it", "la Repubblica", "https://www.repubblica.it/rss/homepage/rss2.0.xml"},
                    {"it", "Corriere della Sera", "https://xml2.corriereobjects.it/rss/homepage.xml"},
                    {"it", "Il Post", "https://www.ilpost.it/feed/"},
                    {"it", "Il Sole 24 Ore", "https://www.ilsole24ore.com/rss/italia.xml"},
                    {"en", "ANSA English", "https://www.ansa.it/english/news/english_nr_rss.xml"},
                    {"en", "Wanted in Rome", "https://www.wantedinrome.com?format=rss"},
                    {"de", "Rai News Südtirol", "https://www.rainews.it/tgr/tagesschau/rss/tutti"},
                    {"de", "Salto", "https://salto.bz/de/rss.xml"},
                    {"de", "Südtirol News", "https://www.suedtirolnews.it/feed"}}},
            {"JM", {
                    {"en", "Jamaica Gleaner", "https://jamaica-gleaner.com/feed/rss.xml"},
                    {"en", "Jamaica Observer", "https://www.jamaicaobserver.com/feed/"}}},
            {"JO", {
                    {"ar", "عمون", "https://www.ammonnews.net/rss.php?type=news&id=3"},
                    {"ar", "الغد", "https://alghad.com/rss"},
                    {"ar", "رؤيا الإخباري", "https://en.royanews.tv/rss"},
                    {"ar", "حبر", "https://www.7iber.com/feed/"}}},
            {"JP", {
                    {"ja", "NHKニュース", "https://www.nhk.or.jp/rss/news/cat0.xml"},
                    {"ja", "朝日新聞", "https://www.asahi.com/rss/asahi/newsheadlines.rdf"},
                    {"ja", "Yahoo!ニュース", "https://news.yahoo.co.jp/rss/topics/top-picks.xml"},
                    {"ja", "ITmedia NEWS", "https://rss.itmedia.co.jp/rss/2.0/news_bursts.xml"},
                    {"ja", "BBC News 日本語", "https://feeds.bbci.co.uk/japanese/rss.xml"},
                    {"en", "The Japan Times", "https://www.japantimes.co.jp/feed/"},
                    {"en", "Japan Today", "https://japantoday.com/feed"},
                    {"en", "The Mainichi", "https://mainichi.jp/rss/etc/english_latest.rss"}}},
            {"KE", {
                    {"en", "Nation", "https://nation.africa/kenya/rss.xml"},
                    {"en", "The Standard", "https://www.standardmedia.co.ke/rss/headlines.php"},
                    {"en", "Capital News", "https://www.capitalfm.co.ke/news/feed/"},
                    {"sw", "Taifa Leo", "https://taifaleo.nation.co.ke/feed/"}}},
            {"KG", {
                    {"ky", "Азаттык", "https://www.azattyk.org/api/"},
                    {"ky", "Кактус", "https://kaktus.media/?rss"},
                    {"ky", "BBC News Кыргыз Кызматы", "https://feeds.bbci.co.uk/kyrgyz/rss.xml"},
                    {"ru", "24.kg", "https://24.kg/rss/"},
                    {"ru", "Kloop", "https://kloop.kg/feed/"},
                    {"en", "The Times of Central Asia", "https://timesca.com/feed/"},
                    {"en", "24.kg", "https://24.kg/english/rss/"}}},
            {"KH", {
                    {"km", "វីអូឌី", "https://vodkhmer.news/feed/"},
                    {"km", "RFI ខ្មែរ", "https://www.rfi.fr/km/rss"},
                    {"en", "CamboJA News", "https://cambojanews.com/feed/"}}},
            {"KI", {
                    {"en", "Islands Business - Kiribati", "https://islandsbusiness.com/tag/kiribati/feed/"},
                    {"en", "RNZ Pacific", "https://www.rnz.co.nz/rss/pacific.xml"}}},
            {"KM", {
                    {"fr", "Comores Infos", "https://www.comoresinfos.net/feed/"},
                    {"fr", "Habari za Comores", "https://www.habarizacomores.com/feeds/posts/default"}}},
            {"KN", {
                    {"en", "The St Kitts Nevis Observer", "https://www.thestkittsnevisobserver.com/feed/"},
                    {"en", "ZIZ", "https://zizonline.com/feed/"}}},
            {"KP", {
                    {"en", "NK News", "https://www.nknews.org/feed/"},
                    {"en", "38 North", "https://www.38north.org/feed/"},
                    {"en", "Daily NK", "https://www.dailynk.com/english/feed/"},
                    {"ko", "데일리NK", "https://www.dailynk.com/feed/"},
                    {"ko", "통일뉴스", "https://www.tongilnews.com/rss/allArticle.xml"}}},
            {"KR", {
                    {"ko", "연합뉴스", "https://www.yna.co.kr/rss/news.xml"},
                    {"ko", "한겨레", "https://www.hani.co.kr/rss/"},
                    {"ko", "조선일보", "https://www.chosun.com/arc/outboundfeeds/rss/?outputType=xml"},
                    {"ko", "BBC News 코리아", "https://feeds.bbci.co.uk/korean/rss.xml"},
                    {"en", "Yonhap News", "https://en.yna.co.kr/RSS/news.xml"},
                    {"en", "The Korea Herald", "https://www.koreaherald.com/rss/newsAll"}}},
            {"KW", {
                    {"ar", "الراي", "https://www.alraimedia.com/rssFeed/0"},
                    {"ar", "الأنباء", "https://www.alanba.com.kw/alanba_rssfeed/kuwait-news.xml"},
                    {"ar", "الجريدة", "https://www.aljarida.com/rssFeed/1"},
                    {"en", "Kuwait Times", "https://kuwaittimes.com/rssFeed/0"},
                    {"en", "Arab Times", "https://www.arabtimesonline.com/rssFeed/47/"},
                    {"en", "Times Kuwait", "https://timeskuwait.com/feed/"}}},
            {"KZ", {
                    {"kk", "Азаттық", "https://www.azattyq.org/api/"},
                    {"kk", "Tengrinews", "https://kaz.tengrinews.kz/news.rss"},
                    {"kk", "Егемен Қазақстан", "https://egemen.kz/rss"},
                    {"ru", "Tengrinews", "https://tengrinews.kz/news.rss"},
                    {"ru", "Власть", "https://vlast.kz/feed/"},
                    {"en", "The Astana Times", "https://astanatimes.com/feed/"}}},
            {"LA", {
                    {"lo", "RFA ລາວ", "https://www.rfa.org/arc/outboundfeeds/lao/rss/"},
                    {"en", "The Laotian Times", "https://laotiantimes.com/feed/"}}},
            {"LB", {
                    {"ar", "النهار", "https://www.annahar.com/rss"},
                    {"ar", "لبنان 24", "https://www.lebanon24.com/Rss/News/1/لبنان"},
                    {"ar", "المدن", "https://www.almodon.com/rss"},
                    {"en", "Naharnet", "https://www.naharnet.com/tags/lebanon/en/feed.atom"},
                    {"en", "The961", "https://www.the961.com/feed/"}}},
            {"LC", {
                    {"en", "The Voice", "https://thevoiceslu.com/feed/"},
                    {"en", "St. Lucia Times", "https://stluciatimes.com/feed/"}}},
            {"LI", {
                    {"de", "Landesspiegel", "https://landesspiegel.li/feed/"},
                    {"de", "Lie:zeit", "https://www.lie-zeit.li/feed/"}}},
            {"LK", {
                    {"si", "බීබීසී සිංහල", "https://feeds.bbci.co.uk/sinhala/rss.xml"},
                    {"en", "Daily Mirror", "https://www.dailymirror.lk/rss/breaking_news/108"},
                    {"en", "NewsWire", "https://www.newswire.lk/feed/"},
                    {"ta", "தமிழ்மிரர்", "https://www.tamilmirror.lk/rss/breaking-news/175"}}},
            {"LR", {
                    {"en", "FrontPage Africa", "https://frontpageafricaonline.com/feed/"},
                    {"en", "The New Dawn", "https://thenewdawnliberia.com/feed/"},
                    {"en", "GNN Liberia", "https://gnnliberia.com/feed/"}}},
            {"LS", {
                    {"en", "Lesotho Times", "https://lestimes.com/?feed=rss2"},
                    {"en", "The Reporter", "https://www.thereporter.co.ls/feed/"}}},
            {"LT", {
                    {"lt", "LRT", "https://www.lrt.lt/?rss"},
                    {"lt", "15min", "https://www.15min.lt/rss"},
                    {"lt", "Lrytas", "https://www.lrytas.lt/rss.xml"},
                    {"lt", "Verslo žinios", "https://www.vz.lt/rss"},
                    {"en", "LRT English", "https://www.lrt.lt/en/news-in-english?rss"}}},
            {"LU", {
                    {"de", "Tageblatt", "https://www.tageblatt.lu/news.rss"},
                    {"lb", "RTL", "https://www.rtl.lu/rss/headlines"},
                    {"en", "RTL Today", "https://today.rtl.lu/rss/headlines"}}},
            {"LV", {
                    {"lv", "LSM", "https://www.lsm.lv/rss/"},
                    {"lv", "Delfi", "https://www.delfi.lv/rss/index.xml"},
                    {"lv", "TVNET", "https://www.tvnet.lv/rss"},
                    {"lv", "Diena", "https://diena.lv/rss"},
                    {"ru", "LSM", "https://rus.lsm.lv/rss/"},
                    {"en", "LSM", "https://eng.lsm.lv/rss/"}}},
            {"LY", {
                    {"ar", "عين ليبيا", "https://www.eanlibya.com/feed/"},
                    {"ar", "المرصد", "https://almarsad.co/feed/"},
                    {"en", "Libya Herald", "https://libyaherald.com/feed/"},
                    {"en", "Libya Review", "https://libyareview.com/feed/"}}},
            {"MA", {
                    {"ar", "هسبريس", "https://www.hespress.com/feed"},
                    {"fr", "Hespress", "https://fr.hespress.com/feed"},
                    {"fr", "Yabiladi", "https://www.yabiladi.com/rss"}}},
            {"MC", {
                    {"fr", "Monaco-Matin", "https://www.nicematin.com/monaco/rss"},
                    {"fr", "Monaco Hebdo", "https://monaco-hebdo.com/feed/"},
                    {"en", "Monaco Life", "https://monacolife.net/feed/"},
                    {"en", "NEWS.MC", "https://news.mc/feed/"}}},
            {"MD", {
                    {"ro", "Ziarul de Gardă", "https://www.zdg.md/feed/"},
                    {"ro", "NewsMaker", "https://newsmaker.md/ro/feed/"},
                    {"ro", "Unimedia", "https://unimedia.info/ro/rss/all/"},
                    {"ro", "Moldova 1", "https://moldova1.md/rss"},
                    {"ru", "NewsMaker", "https://newsmaker.md/feed/"}}},
            {"ME", {
                    {"sr", "Vijesti", "https://www.vijesti.me/rss"},
                    {"sr", "Dan", "https://www.dan.co.me/feed/"},
                    {"sr", "Antena M", "https://rss.antenam.net/"}}},
            {"MG", {
                    {"fr", "Midi Madagasikara", "https://midi-madagasikara.mg/feed/"},
                    {"fr", "L'Express de Madagascar", "https://www.lexpress.mg/rss.xml"},
                    {"fr", "Madagascar Tribune", "https://www.madagascar-tribune.com/spip.php?page=backend"},
                    {"fr", "NewsMada", "https://newsmada.com/feed/"}}},
            {"MH", {
                    {"en", "The Marshall Islands Journal", "https://marshallislandsjournal.com/feed/"}}},
            {"MK", {
                    {"mk", "МКД", "https://www.mkd.mk/feed"},
                    {"mk", "360 степени", "https://360stepeni.mk/feed/"},
                    {"mk", "Слободен печат", "https://www.slobodenpecat.mk/feed/"},
                    {"mk", "МИА", "https://mia.mk/feed"},
                    {"sq", "TV21", "https://tv21.tv/feed/"},
                    {"en", "Meta.mk", "https://meta.mk/en/feed/"}}},
            {"ML", {
                    {"fr", "Journal du Mali", "https://www.journaldumali.com/feed/"},
                    {"fr", "Studio Tamani", "https://www.studiotamani.org/feed"},
                    {"fr", "Malijet", "https://malijet.com/rss"}}},
            {"MM", {
                    {"my", "ဧရာဝတီ", "https://burma.irrawaddy.com/feed"},
                    {"my", "DVB", "https://burmese.dvb.no/feed"},
                    {"my", "ဘီဘီစီမြန်မာ", "https://feeds.bbci.co.uk/burmese/rss.xml"},
                    {"en", "The Irrawaddy", "https://www.irrawaddy.com/feed"},
                    {"en", "Myanmar Now", "https://myanmar-now.org/en/feed/"}}},
            {"MN", {
                    {"mn", "iKon", "https://ikon.mn/rss"},
                    {"mn", "Монцамэ", "https://montsame.mn/mn/rss.xml"},
                    {"en", "News.mn", "https://news.mn/en/feed/"},
                    {"en", "AKIpress Mongolia", "https://akipress.com/rss/mongolia.rss"}}},
            {"MO", {
                    {"pt", "Hoje Macau", "https://hojemacau.com.mo/feed/"},
                    {"pt", "Ponto Final", "https://pontofinal-macau.com/feed/"},
                    {"en", "Macau Daily Times", "https://macaudailytimes.com.mo/feed"}}},
            {"MR", {
                    {"ar", "صحراء ميديا", "https://saharamedias.net/feed/"},
                    {"ar", "الأخبار", "https://www.alakhbar.info/latest/rss/"},
                    {"fr", "Le Calame", "https://lecalame.info/?q=rss.xml"}}},
            {"MT", {
                    {"en", "Times of Malta", "https://timesofmalta.com/rss"},
                    {"en", "Lovin Malta", "https://lovinmalta.com/feed/"},
                    {"mt", "Newsbook", "https://newsbook.com.mt/feed/"}}},
            {"MU", {
                    {"fr", "Le Mauricien", "https://www.lemauricien.com/feed/"},
                    {"fr", "Défi Media", "https://defimedia.info/rss.xml"},
                    {"en", "ION News", "https://ionnews.mu/feed/"}}},
            {"MV", {
                    {"en", "Maldives Independent", "https://maldivesindependent.com/api/rss"},
                    {"en", "Corporate Maldives", "https://corporatemaldives.com/feed/"},
                    {"en", "PSM News", "https://psmnews.mv/en/feed"}}},
            {"MW", {
                    {"en", "Nyasa Times", "https://www.nyasatimes.com/feed/"},
                    {"en", "The Nation", "https://mwnation.com/feed/"},
                    {"en", "The Times", "https://times.mw/feed/"}}},
            {"MX", {
                    {"es", "El Universal", "https://www.eluniversal.com.mx/arc/outboundfeeds/rss/?outputType=xml"},
                    {"es", "La Jornada", "https://www.jornada.com.mx/rss/edicion.xml"},
                    {"es", "El Financiero", "https://www.elfinanciero.com.mx/arc/outboundfeeds/rss/?outputType=xml"},
                    {"en", "Mexico News Daily", "https://mexiconewsdaily.com/feed/"}}},
            {"MY", {
                    {"ms", "Berita Harian", "https://www.bharian.com.my/feed"},
                    {"ms", "Harian Metro", "https://www.hmetro.com.my/feed"},
                    {"en", "Malaysiakini", "https://www.malaysiakini.com/rss/en/news.rss"},
                    {"en", "New Straits Times", "https://www.nst.com.my/feed"},
                    {"en", "Free Malaysia Today", "https://www.freemalaysiatoday.com/feed/"},
                    {"en", "Malay Mail", "https://www.malaymail.com/feed/rss/malaysia"}}},
            {"MZ", {
                    {"pt", "O País", "https://opais.co.mz/feed/"},
                    {"pt", "Carta de Moçambique", "https://cartamz.com/feed/"},
                    {"en", "Club of Mozambique", "https://clubofmozambique.com/feed/"}}},
            {"NA", {
                    {"en", "The Namibian", "https://www.namibian.com.na/feed/"},
                    {"en", "New Era", "https://neweralive.na/feed/"},
                    {"en", "Windhoek Observer", "https://www.observer24.com.na/feed/"},
                    {"de", "Allgemeine Zeitung", "https://www.az.com.na/rssFeed/4"}}},
            {"NE", {
                    {"fr", "Studio Kalangou", "https://www.studiokalangou.org/feed"},
                    {"fr", "Aïr Info", "https://airinfoagadez.com/feed/"},
                    {"fr", "Niger Inter", "https://nigerinter.com/feed/"}}},
            {"NG", {
                    {"en", "Punch", "https://punchng.com/feed/"},
                    {"en", "Premium Times", "https://www.premiumtimesng.com/feed"},
                    {"en", "Vanguard", "https://www.vanguardngr.com/feed/"},
                    {"en", "Channels Television", "https://www.channelstv.com/feed/"},
                    {"ha", "BBC News Hausa", "https://feeds.bbci.co.uk/hausa/rss.xml"},
                    {"yo", "BBC News Yorùbá", "https://feeds.bbci.co.uk/yoruba/rss.xml"},
                    {"ig", "BBC News Ìgbò", "https://feeds.bbci.co.uk/igbo/rss.xml"},
                    {"pcm", "BBC News Pidgin", "https://feeds.bbci.co.uk/pidgin/rss.xml"}}},
            {"NI", {
                    {"es", "Confidencial", "https://confidencial.digital/feed/"},
                    {"es", "Despacho 505", "https://www.despacho505.com/feed/"}}},
            {"NL", {
                    {"nl", "NOS Nieuws", "https://feeds.nos.nl/nosnieuwsalgemeen"},
                    {"nl", "NU.nl", "https://www.nu.nl/rss"},
                    {"nl", "Tweakers", "https://feeds.feedburner.com/tweakers/mixed"},
                    {"en", "DutchNews", "https://www.dutchnews.nl/feed/"},
                    {"en", "NL Times", "https://nltimes.nl/rssfeed2"}}},
            {"NO", {
                    {"nb", "NRK", "https://www.nrk.no/toppsaker.rss"},
                    {"nb", "VG", "https://www.vg.no/rss/feed/"},
                    {"nb", "Aftenposten", "https://www.aftenposten.no/rss"},
                    {"nn", "Framtida", "https://framtida.no/feed"},
                    {"en", "The Local Norway", "https://feeds.thelocal.com/rss/no"},
                    {"en", "Norway's News in English", "https://www.newsinenglish.no/feed/"}}},
            {"NP", {
                    {"ne", "अनलाइनखबर", "https://www.onlinekhabar.com/feed"},
                    {"ne", "सेतोपाटी", "https://www.setopati.com/feed"},
                    {"ne", "रातोपाटी", "https://www.ratopati.com/feed"},
                    {"ne", "बीबीसी नेपाली", "https://feeds.bbci.co.uk/nepali/rss.xml"},
                    {"en", "The Kathmandu Post", "https://kathmandupost.com/rss"},
                    {"en", "OnlineKhabar", "https://english.onlinekhabar.com/feed"},
                    {"en", "Nepali Times", "https://nepalitimes.com/feed"}}},
            {"NR", {
                    {"en", "The Guardian - Nauru", "https://www.theguardian.com/world/nauru/rss"},
                    {"en", "Islands Business - Nauru", "https://islandsbusiness.com/tag/nauru/feed/"}}},
            {"NZ", {
                    {"en", "RNZ", "https://www.rnz.co.nz/rss/national.xml"},
                    {"en", "The New Zealand Herald", "https://www.nzherald.co.nz/arc/outboundfeeds/rss/curated/78/?outputType=xml"},
                    {"en", "Stuff", "https://www.stuff.co.nz/rss"}}},
            {"OM", {
                    {"ar", "عمان", "https://www.omandaily.om/rssFeed/0"},
                    {"ar", "الرؤية", "https://alroya.om/rss/category/all"},
                    {"ar", "أثير", "https://www.atheer.om/arc/outboundfeeds/rss/?outputType=xml"},
                    {"en", "Oman Observer", "https://www.omanobserver.om/rssFeed/home-page"}}},
            {"PA", {
                    {"es", "TVN", "https://www.tvn-2.com/rss/"},
                    {"es", "Panamá América", "https://www.panamaamerica.com.pa/rss.xml"}}},
            {"PE", {
                    {"es", "RPP", "https://rpp.pe/rss"},
                    {"es", "El Comercio", "https://elcomercio.pe/arc/outboundfeeds/rss/?outputType=xml"},
                    {"es", "Gestión", "https://gestion.pe/arc/outboundfeeds/rss/?outputType=xml"}}},
            {"PG", {
                    {"en", "Post-Courier", "https://www.postcourier.com.pg/feed/"}}},
            {"PH", {
                    {"en", "Rappler", "https://www.rappler.com/feed/"},
                    {"en", "Philippine Daily Inquirer", "https://www.inquirer.net/fullfeed/"},
                    {"en", "GMA News", "https://data.gmanetwork.com/gno/rss/news/feed.xml"},
                    {"en", "Philstar", "https://www.philstar.com/rss/headlines"},
                    {"fil", "Balita", "https://balita.mb.com.ph/rssFeed/0/"}}},
            {"PK", {
                    {"ur", "بی بی سی اردو", "https://feeds.bbci.co.uk/urdu/rss.xml"},
                    {"ur", "ایکسپریس", "https://www.express.pk/feed/"},
                    {"en", "Dawn", "https://www.dawn.com/feeds/home"},
                    {"en", "The Express Tribune", "https://tribune.com.pk/feed/home"},
                    {"en", "Geo News", "https://www.geo.tv/rss/1/1"}}},
            {"PL", {
                    {"pl", "TVN24", "https://tvn24.pl/najwazniejsze.xml"},
                    {"pl", "Polsat News", "https://www.polsatnews.pl/rss/wszystkie.xml"},
                    {"pl", "RMF24", "https://www.rmf24.pl/fakty/polska/feed"},
                    {"pl", "Rzeczpospolita", "https://www.rp.pl/rss_main"},
                    {"en", "Notes from Poland", "https://notesfrompoland.com/feed/"}}},
            {"PR", {
                    {"es", "El Nuevo Día", "https://www.elnuevodia.com/arc/outboundfeeds/rss/?outputType=xml"},
                    {"es", "Primera Hora", "https://www.primerahora.com/arc/outboundfeeds/rss/?outputType=xml"},
                    {"es", "Metro", "https://www.metro.pr/arc/outboundfeeds/rss/?outputType=xml"}}},
            {"PS", {
                    {"ar", "شبكة قدس", "https://qudsn.co/feed/"},
                    {"ar", "وطن", "https://www.wattan.net/rss"}}},
            {"PT", {
                    {"pt", "RTP Notícias", "https://www.rtp.pt/noticias/rss"},
                    {"pt", "Observador", "https://observador.pt/feed/"},
                    {"pt", "Público", "https://feeds.feedburner.com/PublicoRSS"},
                    {"en", "The Portugal News", "https://www.theportugalnews.com/rss"},
                    {"en", "Portugal Resident", "https://www.portugalresident.com/feed/"}}},
            {"PW", {
                    {"en", "Island Times", "https://islandtimes.org/feed/"}}},
            {"PY", {
                    {"es", "ABC Color", "https://www.abc.com.py/arc/outboundfeeds/rss/?outputType=xml"},
                    {"es", "La Nación", "https://www.lanacion.com.py/arc/outboundfeeds/rss/?outputType=xml"}}},
            {"QA", {
                    {"en", "Doha News", "https://dohanews.co/feed/"},
                    {"en", "Gulf Times", "https://www.gulf-times.com/rssFeed/9"},
                    {"ar", "الشرق", "https://al-sharq.com/rss/latestNews"}}},
            {"RO", {
                    {"ro", "Digi24", "https://www.digi24.ro/rss"},
                    {"ro", "HotNews.ro", "https://hotnews.ro/feed"},
                    {"ro", "G4Media", "https://www.g4media.ro/feed"},
                    {"en", "Romania Insider", "https://www.romania-insider.com/feed"},
                    {"hu", "Maszol", "https://maszol.ro/rss"},
                    {"hu", "Transtelex", "https://transtelex.ro/rss"}}},
            {"RS", {
                    {"sr", "N1", "https://n1info.rs/feed/"},
                    {"sr", "Danas", "https://www.danas.rs/feed/"},
                    {"sr", "Blic", "https://www.blic.rs/rss/danasnje-vesti"},
                    {"sr", "BBC News na srpskom", "https://feeds.bbci.co.uk/serbian/lat/rss.xml"},
                    {"sr", "B92", "https://www.b92.net/rss/b92/info"},
                    {"en", "Balkan Insight", "https://balkaninsight.com/feed/"},
                    {"en", "European Western Balkans", "https://europeanwesternbalkans.com/feed/"}}},
            {"RU", {
                    {"ru", "Meduza", "https://meduza.io/rss/all"},
                    {"ru", "Русская служба Би-би-си", "https://feeds.bbci.co.uk/russian/rss.xml"},
                    {"ru", "DW на русском", "https://rss.dw.com/rdf/rss-ru-all"},
                    {"ru", "Коммерсантъ", "https://www.kommersant.ru/RSS/news.xml"},
                    {"ru", "Новая газета Европа", "https://novayagazeta.eu/feed/rss"},
                    {"ru", "ТАСС", "https://tass.ru/rss/v2.xml"},
                    {"ru", "РБК", "https://rssexport.rbc.ru/rbcnews/news/30/full.rss"},
                    {"en", "The Moscow Times", "https://www.themoscowtimes.com/rss/news"},
                    {"en", "Meduza", "https://meduza.io/rss/en/all"}}},
            {"RW", {
                    {"en", "The New Times", "https://www.newtimes.co.rw/rssFeed/14"},
                    {"en", "KT Press", "https://www.ktpress.rw/feed/"},
                    {"rw", "BBC News Gahuza", "https://feeds.bbci.co.uk/gahuza/rss.xml"},
                    {"rw", "Umuseke", "https://umuseke.rw/feed/"},
                    {"rw", "Kigali Today", "https://www.kigalitoday.com/spip.php?page=backend"}}},
            {"SA", {
                    {"ar", "سبق", "https://sabq.org/api/rss/articles"},
                    {"ar", "الشرق الأوسط", "https://aawsat.com/feed"},
                    {"en", "Saudi Gazette", "https://saudigazette.com.sa/rssFeed/74"}}},
            {"SB", {
                    {"en", "Solomon Star", "https://www.solomonstarnews.com/feed/index.xml"},
                    {"en", "SIBC", "https://www.sibconline.com.sb/feed/"},
                    {"en", "The Island Sun", "https://theislandsun.com.sb/feed/"},
                    {"en", "In-depth Solomons", "https://indepthsolomons.com.sb/feed/"}}},
            {"SC", {
                    {"en", "SBC", "https://www.sbc.sc/feed/"},
                    {"en", "The Seychelles Independent", "https://theseychellesindependent.com/feed/"}}},
            {"SD", {
                    {"ar", "سودان تربيون", "https://sudantribune.net/feed"},
                    {"ar", "التغيير", "https://www.altaghyeer.info/ar/feed/"},
                    {"en", "Radio Dabanga", "https://www.dabangasudan.org/en/feed"}}},
            {"SE", {
                    {"sv", "SVT Nyheter", "https://www.svt.se/rss.xml"},
                    {"sv", "Dagens Nyheter", "https://www.dn.se/rss/"},
                    {"sv", "Svenska Dagbladet", "https://www.svd.se/feed/articles.rss"},
                    {"sv", "Expressen", "https://feeds.expressen.se/nyheter/"},
                    {"en", "The Local Sweden", "https://feeds.thelocal.com/rss/se"},
                    {"en", "Radio Sweden", "https://api.sr.se/api/rss/program/2054"}}},
            {"SG", {
                    {"en", "The Straits Times", "https://www.straitstimes.com/news/singapore/rss.xml"},
                    {"en", "CNA", "https://www.channelnewsasia.com/api/v1/rss-outbound-feed?_format=xml"},
                    {"zh-Hans", "8视界", "https://www.8world.com/api/v1/rss-outbound-feed?_format=xml"},
                    {"ms", "Berita Harian", "https://www.beritaharian.sg/rss.xml"}}},
            {"SI", {
                    {"sl", "RTV SLO", "https://img.rtvslo.si/feeds/00.xml"},
                    {"sl", "24ur", "https://www.24ur.com/rss"},
                    {"sl", "Delo", "https://www.delo.si/rss/"},
                    {"sl", "Dnevnik", "https://www.dnevnik.si/rss.xml"},
                    {"sl", "N1", "https://n1info.si/feed/"}}},
            {"SK", {
                    {"sk", "Aktuality.sk", "https://www.aktuality.sk/rss/"},
                    {"sk", "Denník N", "https://dennikn.sk/feed/"},
                    {"sk", "Pravda", "https://spravy.pravda.sk/rss/xml/"},
                    {"sk", "STVR Správy", "https://spravy.stvr.sk/feed/"},
                    {"en", "The Slovak Spectator", "https://spectator.sme.sk/rss"}}},
            {"SL", {
                    {"en", "Sierraloaded", "https://sierraloaded.sl/feed/"},
                    {"en", "The Sierra Leone Telegraph", "https://www.thesierraleonetelegraph.com/feed/"},
                    {"en", "Politico SL", "https://www.politicosl.com/rss.xml"}}},
            {"SM", {
                    {"it", "San Marino RTV", "https://www.sanmarinortv.sm/rss.xml"},
                    {"it", "Libertas", "https://www.libertas.sm/feed/"},
                    {"it", "Giornale.sm", "https://giornalesm.com/feed/"}}},
            {"SN", {
                    {"fr", "Seneweb", "https://www.seneweb.com/feed"},
                    {"fr", "Dakaractu", "https://www.dakaractu.com/xml/syndication.rss"},
                    {"fr", "SeneNews", "https://www.senenews.com/feed"},
                    {"fr", "APS", "https://aps.sn/feed/"}}},
            {"SO", {
                    {"en", "Garowe Online", "https://www.garoweonline.com/feed/en"},
                    {"en", "Somali Guardian", "https://somaliguardian.com/feed/"},
                    {"en", "Shabelle", "https://shabellemedia.com/feed/"},
                    {"so", "Horseed Media", "https://horseedmedia.net/feed/"},
                    {"so", "BBC News Somali", "https://feeds.bbci.co.uk/somali/rss.xml"}}},
            {"SR", {
                    {"nl", "Starnieuws", "https://www.starnieuws.com/rss/starnieuws.rss"},
                    {"nl", "Suriname Herald", "https://www.srherald.com/feed/"},
                    {"nl", "De Ware Tijd", "https://dwtonline.com/feed/"}}},
            {"SS", {
                    {"en", "Radio Tamazuj", "https://www.radiotamazuj.org/en/feed"},
                    {"en", "Eye Radio", "https://www.eyeradio.org/feed/"},
                    {"en", "Sudans Post", "https://www.sudanspost.com/feed/"}}},
            {"ST", {
                    {"pt", "Téla Nón", "https://www.telanon.info/feed/"},
                    {"pt", "STP-Press", "https://www.stp-press.st/feed/"},
                    {"pt", "RSTP", "https://www.rstp.st/feed/"}}},
            {"SV", {
                    {"es", "elsalvador.com", "https://www.elsalvador.com/rss.xml"},
                    {"es", "Diario Co Latino", "https://www.diariocolatino.com/feed/"},
                    {"es", "Gato Encerrado", "https://gatoencerrado.news/feed/"}}},
            {"SY", {
                    {"ar", "عنب بلدي", "https://www.enabbaladi.net/feed/"},
                    {"ar", "زمان الوصل", "https://www.zamanalwsl.net/rss"},
                    {"en", "Enab Baladi", "https://english.enabbaladi.net/feed/"},
                    {"en", "North Press", "https://npasyria.com/en/feed/"}}},
            {"SZ", {
                    {"en", "Eswatini Observer", "https://eswatiniobserver.com/feed/"},
                    {"en", "Times of Eswatini", "https://times.co.sz/feed/"}}},
            {"TD", {
                    {"fr", "Alwihda Info", "https://www.alwihdainfo.com/rss/"},
                    {"fr", "Le Pays", "https://www.lepaystchad.com/feed/"},
                    {"fr", "Le Tchadanthropus", "https://www.letchadanthropus-tribune.com/feed/"}}},
            {"TG", {
                    {"fr", "Togo First", "https://www.togofirst.com/fr/rss-fr"},
                    {"fr", "iciLomé", "https://icilome.com/feed/"},
                    {"fr", "Global Actu", "https://globalactu.com/feed/"}}},
            {"TH", {
                    {"th", "มติชน", "https://www.matichon.co.th/feed"},
                    {"th", "ข่าวสด", "https://www.khaosod.co.th/feed"},
                    {"th", "ประชาไท", "https://prachatai.com/rss.xml"},
                    {"th", "บีบีซีไทย", "https://feeds.bbci.co.uk/thai/rss.xml"},
                    {"th", "THE STANDARD", "https://thestandard.co/feed/"},
                    {"en", "Bangkok Post", "https://www.bangkokpost.com/rss/data/topstories.xml"},
                    {"en", "Prachatai English", "https://prachataienglish.com/rss.xml"},
                    {"en", "Khaosod English", "https://www.khaosodenglish.com/feed/"}}},
            {"TJ", {
                    {"tg", "Радиои Озодӣ", "https://www.ozodi.org/api/"},
                    {"tg", "Asia-Plus", "https://asiaplustj.info/tj/rss.xml"},
                    {"tg", "Ховар", "https://khovar.tj/feed/"},
                    {"ru", "Asia-Plus", "https://asiaplustj.info/ru/rss.xml"},
                    {"ru", "Ховар", "https://khovar.tj/rus/feed/"},
                    {"ru", "Авеста", "https://avesta.tj/feed/"},
                    {"en", "The Diplomat - Central Asia", "https://thediplomat.com/regions/central-asia/feed/"}}},
            {"TL", {
                    {"pt", "Tatoli", "https://pt.tatoli.tl/feed/"},
                    {"pt", "Diligente", "https://www.diligenteonline.com/feed/"},
                    {"en", "Tatoli", "https://en.tatoli.tl/feed/"}}},
            {"TM", {
                    {"ru", "Хроника Туркменистана", "https://www.hronikatm.com/feed/"},
                    {"tk", "Azatlyk Radiosy", "https://www.azathabar.com/api/"},
                    {"en", "News Central Asia", "https://www.newscentralasia.net/feed/"}}},
            {"TN", {
                    {"ar", "موزاييك", "https://www.mosaiquefm.net/ar/rss"},
                    {"fr", "Business News", "https://businessnews.com.tn/feed/"},
                    {"fr", "Kapitalis", "https://kapitalis.com/tunisie/feed/"},
                    {"fr", "La Presse de Tunisie", "https://www.lapresse.tn/feed/"},
                    {"fr", "Tunisie Numérique", "https://www.tunisienumerique.com/feed/"}}},
            {"TO", {
                    {"en", "Matangi Tonga", "https://matangitonga.to/rss.xml"},
                    {"en", "Kaniva Tonga", "https://www.kanivatonga.co.nz/feed/"},
                    {"en", "Talanoa 'o Tonga", "https://talanoaotonga.to/feed/"}}},
            {"TR", {
                    {"tr", "NTV", "https://www.ntv.com.tr/gundem.rss"},
                    {"tr", "Hürriyet", "https://www.hurriyet.com.tr/rss/anasayfa"},
                    {"tr", "TRT Haber", "https://www.trthaber.com/sondakika.rss"},
                    {"tr", "BBC News Türkçe", "https://feeds.bbci.co.uk/turkce/rss.xml"},
                    {"tr", "DW Türkçe", "https://rss.dw.com/rdf/rss-tur-all"},
                    {"en", "Hürriyet Daily News", "https://www.hurriyetdailynews.com/rss/news"},
                    {"en", "Bianet English", "https://bianet.org/rss/english"},
                    {"en", "Daily Sabah", "https://www.dailysabah.com/rss/home-page"}}},
            {"TT", {
                    {"en", "CNC3", "https://www.cnc3.co.tt/feed/"},
                    {"en", "IzzSo", "https://izzso.com/feed/"}}},
            {"TV", {
                    {"en", "Islands Business - Tuvalu", "https://islandsbusiness.com/tag/tuvalu/feed/"}}},
            {"TW", {
                    {"zh-Hant", "自由時報", "https://news.ltn.com.tw/rss/all.xml"},
                    {"zh-Hant", "中央社", "https://feeds.feedburner.com/rsscna/politics"},
                    {"zh-Hant", "公視新聞", "https://news.pts.org.tw/xml/newsfeed.xml"},
                    {"zh-Hant", "報導者", "https://www.twreporter.org/a/rss2.xml"},
                    {"zh-Hant", "關鍵評論網", "https://www.thenewslens.com/feed/feedly"},
                    {"zh-Hant", "聯合新聞網", "https://udn.com/news/rssfeed"},
                    {"zh-Hant", "iThome", "https://www.ithome.com.tw/rss"},
                    {"en", "Taipei Times", "https://www.taipeitimes.com/xml/index.rss"},
                    {"en", "Focus Taiwan", "https://feeds.feedburner.com/rsscna/engnews/"}}},
            {"TZ", {
                    {"en", "The Citizen", "https://www.thecitizen.co.tz/tanzania/rss.xml"},
                    {"sw", "Mwananchi", "https://www.mwananchi.co.tz/mw/rss.xml"},
                    {"sw", "HabariLeo", "https://habarileo.co.tz/feed/"}}},
            {"UA", {
                    {"uk", "Українська правда", "https://www.pravda.com.ua/rss/"},
                    {"uk", "Суспільне Новини", "https://suspilne.media/rss/all.rss"},
                    {"uk", "BBC News Україна", "https://feeds.bbci.co.uk/ukrainian/rss.xml"},
                    {"uk", "DW Українською", "https://rss.dw.com/rdf/rss-ukr-all"},
                    {"en", "The Kyiv Independent", "https://kyivindependent.com/feed/rss/"},
                    {"en", "Ukrainska Pravda", "https://www.pravda.com.ua/eng/rss/"},
                    {"en", "Ukrinform", "https://www.ukrinform.net/rss/block-lastnews"}}},
            {"UG", {
                    {"en", "Daily Monitor", "https://www.monitor.co.ug/uganda/rss.xml"},
                    {"en", "The Independent", "https://www.independent.co.ug/feed/"},
                    {"en", "Nile Post", "https://nilepost.co.ug/feed/"}}},
            {"US", {
                    {"en", "NPR News", "https://feeds.npr.org/1001/rss.xml"},
                    {"en", "The New York Times - World", "https://rss.nytimes.com/services/xml/rss/nyt/World.xml"},
                    {"en", "CNBC", "https://www.cnbc.com/id/100003114/device/rss/rss.html"},
                    {"en", "Ars Technica", "https://feeds.arstechnica.com/arstechnica/index"},
                    {"en", "The Verge", "https://www.theverge.com/rss/index.xml"},
                    {"en", "NASA", "https://www.nasa.gov/feed/"},
                    {"en", "ScienceDaily", "https://www.sciencedaily.com/rss/all.xml"},
                    {"en", "CBS Sports", "https://www.cbssports.com/rss/headlines/"}}},
            {"UY", {
                    {"es", "la diaria", "https://ladiaria.com.uy/feeds/articulos/"},
                    {"es", "Montevideo Portal", "https://www.montevideo.com.uy/anxml.aspx?58"},
                    {"es", "El Observador", "https://www.elobservador.com.uy/rss/pages/home.xml"}}},
            {"UZ", {
                    {"uz", "Kun.uz", "https://kun.uz/news/rss"},
                    {"uz", "Gazeta.uz", "https://www.gazeta.uz/oz/rss/"},
                    {"uz", "Daryo", "https://daryo.uz/oz/rss-full/"},
                    {"uz", "BBC News O'zbek", "https://feeds.bbci.co.uk/uzbek/rss.xml"},
                    {"ru", "Gazeta.uz", "https://www.gazeta.uz/ru/rss/"},
                    {"ru", "Podrobno.uz", "https://podrobno.uz/rss/"},
                    {"en", "Daryo", "https://daryo.uz/en/feed/"},
                    {"en", "UzDaily", "https://www.uzdaily.uz/en/rss/"}}},
            {"VA", {
                    {"en", "Vatican News", "https://www.vaticannews.va/en.rss.xml"},
                    {"it", "Vatican News", "https://www.vaticannews.va/it.rss.xml"},
                    {"es", "Vatican News", "https://www.vaticannews.va/es.rss.xml"},
                    {"de", "Vatican News", "https://www.vaticannews.va/de.rss.xml"},
                    {"fr", "Vatican News", "https://www.vaticannews.va/fr.rss.xml"},
                    {"pt", "Vatican News", "https://www.vaticannews.va/pt.rss.xml"},
                    {"pl", "Vatican News", "https://www.vaticannews.va/pl.rss.xml"}}},
            {"VC", {
                    {"en", "Searchlight", "https://www.searchlight.vc/feed/"},
                    {"en", "iWitness News", "https://www.iwnsvg.com/feed/"},
                    {"en", "St Vincent Times", "https://www.stvincenttimes.com/feed/"}}},
            {"VE", {
                    {"es", "El Nacional", "https://www.elnacional.com/feed/"},
                    {"es", "Efecto Cocuyo", "https://efectococuyo.com/feed/"},
                    {"es", "El Pitazo", "https://elpitazo.net/feed/"}}},
            {"VN", {
                    {"vi", "VnExpress", "https://vnexpress.net/rss/tin-moi-nhat.rss"},
                    {"vi", "Tuổi Trẻ", "https://tuoitre.vn/rss/tin-moi-nhat.rss"},
                    {"vi", "Thanh Niên", "https://thanhnien.vn/rss/home.rss"},
                    {"vi", "BBC News Tiếng Việt", "https://feeds.bbci.co.uk/vietnamese/rss.xml"},
                    {"en", "VnExpress International", "https://e.vnexpress.net/rss/news.rss"},
                    {"en", "Tuoi Tre News", "https://news.tuoitre.vn/home.rss"},
                    {"en", "VietnamPlus", "https://en.vietnamplus.vn/rss/home.rss"}}},
            {"VU", {
                    {"en", "VBTC", "https://www.vbtc.vu/feed"}}},
            {"WS", {
                    {"en", "Talamua", "https://talamua.com/?feed=rss2"},
                    {"en", "Newsline Samoa", "https://newslinesamoa.com/feed/"}}},
            {"XK", {
                    {"sq", "Koha", "https://www.koha.net/rss"},
                    {"sq", "Telegrafi", "https://telegrafi.com/feed/"},
                    {"en", "Prishtina Insight", "https://prishtinainsight.com/feed/"},
                    {"sr", "Kosovo Online", "https://www.kosovo-online.com/rss.xml"}}},
            {"YE", {
                    {"ar", "عدن الغد", "https://www.adngad.net/feed"},
                    {"ar", "المشهد اليمني", "https://www.almashhad.news/feed"},
                    {"ar", "يمن مونيتور", "https://www.yemenmonitor.com/feed/"},
                    {"en", "Yemen Online", "https://www.yemenonline.info/feed"},
                    {"en", "Sana'a Center", "https://sanaacenter.org/feed"}}},
            {"ZA", {
                    {"en", "Daily Maverick", "https://www.dailymaverick.co.za/dmrss/"},
                    {"en", "The Citizen", "https://www.citizen.co.za/feed/"},
                    {"en", "GroundUp", "https://groundup.org.za/sitenews/rss/"},
                    {"af", "Maroela Media", "https://maroelamedia.co.za/feed/"}}},
            {"ZM", {
                    {"en", "Lusaka Times", "https://www.lusakatimes.com/feed/"},
                    {"en", "News Diggers", "https://diggers.news/feed/"},
                    {"en", "Zambia Monitor", "https://www.zambiamonitor.com/feed/"}}},
            {"ZW", {
                    {"en", "NewsDay", "https://www.newsday.co.zw/feed"},
                    {"en", "CITE", "https://cite.org.zw/feed/"},
                    {"en", "263Chat", "https://263chat.com/feed/"},
                    {"en", "The Zimbabwean", "https://www.thezimbabwean.co/feed/"},
                    {"en", "Bulawayo24", "https://bulawayo24.com/rss"}}}};
    return countries;
}
std::vector<NewsSource> NewsOf(const std::string& country, const std::string& language) {
    const auto& all = NewsCountries();
    const auto found = std::find_if(all.begin(), all.end(), [&](const NewsCountry& c) { return c.code == country; });
    if (found == all.end()) return {};
    std::vector<NewsSource> sources = found->sources;
    const NewsLanguage* own = FindNewsLanguage(language);
    std::stable_partition(sources.begin(), sources.end(),
                          [&](const NewsSource& source) { return own && source.language == own->tag; });
    return sources;
}

const NewsLanguage* FindNewsLanguage(const std::string& tag) {
    for (const std::string& wanted : {tag, tag.substr(0, tag.find_first_of("-_"))}) {
        for (const NewsLanguage& language : NewsLanguages()) {
            if (language.tag == wanted) return &language;
        }
    }
    return nullptr;
}

std::vector<NewsCountry> NewsIn(const std::string& language, const std::string& locale) {
    const NewsLanguage* wanted = FindNewsLanguage(language);
    if (!wanted) return {};
    const auto in = [&](const std::string& code) {
        NewsCountry country{code, NewsOf(code, wanted->tag)};
        std::erase_if(country.sources, [&](const NewsSource& source) { return source.language != wanted->tag; });
        return country;
    };
    std::vector<NewsCountry> countries;
    for (const Country& country : Countries()) {
        if (NewsCountry found = in(country.code); !found.sources.empty()) countries.push_back(std::move(found));
    }
    if (NewsCountry none = in(""); !none.sources.empty()) countries.push_back(std::move(none));
    for (const std::string& region : {RegionOfLocale(locale), RegionOfLocale(language), wanted->home}) {
        const auto first = std::find_if(countries.begin(), countries.end(),
                                        [&](const NewsCountry& c) { return c.code == region; });
        // A locale that names no region is not the feeds of no country.
        if (first == countries.end() || (region.empty() && !wanted->home.empty())) continue;
        std::rotate(countries.begin(), first, first + 1);
        break;
    }
    return countries;
}

NewsSource FirstNewsSource(const std::string& language, const std::string& locale) {
    std::vector<NewsCountry> countries = NewsIn(language, locale);
    if (countries.empty()) countries = NewsIn("en", "en-GB");
    return countries.front().sources.front();
}

const NewsSource* FindNewsSource(const std::string& address) {
    for (const NewsCountry& country : NewsCountries()) {
        for (const NewsSource& source : country.sources) {
            if (source.address == address) return &source;
        }
    }
    return nullptr;
}

} // namespace UltraDesktop
