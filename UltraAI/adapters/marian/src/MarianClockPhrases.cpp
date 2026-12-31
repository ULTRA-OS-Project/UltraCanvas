// UltraAI/adapters/marian/src/MarianClockPhrases.cpp
// Version: 0.2.0 - Japanese and Chinese
// Version: 0.1.0
// Last Modified: 2026-12-31
// Author: UltraAI Module

#include "MarianClockPhrases.h"

#include "MarianUnicode.h"

#include <algorithm>
#include <map>
#include <mutex>
#include <optional>
#include <vector>

namespace UltraAI::Marian {

namespace {

// ===== THE TABLE =====
//
// Everything in it is written the way Fold makes a message: small letters,
// "půl" as "pul", "επτά" as "επτα". '/' stands between words that do the same,
// '_' for the space inside "dua belas".

enum class Script {
    Latin,          // read without the accents, which a chat leaves out
    Own,            // read as it is
    Glued,          // the same, and the words hang together: "일곱시 반에"
    Unspaced,       // the same, and there are no spaces between words at all
};

// The hours from `first` on, in one of the forms a language says them in.
struct HourForm {
    char form;
    int first;
    const char* words;
    const char* before = "";        // written before the time, for what the form said
    const char* after = "";
};

// One way to say a time. In `pattern`:
//   half/halb    one of these words
//   ?uur         may be there
//   <om/tot      stands before it, and stays
//   >बजे          stands after it, and stays
//   !malam       does not stand after it
//   ^这           does not stand before it
//   H, Hd        an hour in any form, or in form d; in digits too
//   hd           the same, and in words only: "o 10 px" is no time
//   M            minutes up to 59: in words or two digits
//   m            up to 29: in digits without "minutes" only 5, 10 ...:
//                "2 voor 1" is an offer
//   w            the same as m, and in words only: "15 на 20" is a size
//   W            10 to 59, in words or two digits: "三点五" is 3.5
//   T            a whole time in digits: "19.30", which the models leave so
//   E            an hour in digits after noon, 13 to 24: "at 18"
//   $            the clause ends here: "v 18 případech" is no time
// The time is the hour, `offset` minutes and `each` times M.
struct Phrase {
    const char* pattern;
    int offset;
    int each = 0;
    const char* before = "";
    const char* after = "";
};

struct ClockLanguage {
    const char* code;
    Script script;
    std::vector<HourForm> hours;
    const char* minutes;            // "vijf=5 tien=10"
    std::vector<Phrase> phrases;
    const char* counted = "";       // after it, it was no time: "half acht liter"
    const char* at = "";            // after these, `before` is not written again
    const char* endings = "";       // what may hang on an hour in digits: "8'e"
    const char* evening = "";       // near these, 8 is 20:00: the models make it 8 a.m.
    const char* otherDay = "";      // unless one of these is near too
};

constexpr const char* kSwedishHours = "ett/en tva tre fyra fem sex sju atta nio tio elva tolv";
constexpr const char* kDanishHours = "et/en to tre fire fem seks syv otte ni ti elleve tolv";
constexpr const char* kNorwegianHours = "ett/en to tre fire fem seks sju/syv atte ni ti elleve/elve tolv";

// The Chinese numbers from `first` to `last`, as the table writes hours (" "
// between) or minutes ("十五=15").
std::string HanNumbers(int first, int last, bool minutes) {
    static constexpr const char* digits[] = {"", "一", "二", "三", "四", "五", "六", "七", "八", "九"};
    std::string list;
    for (int n = first; n <= last; ++n) {
        std::string name = n >= 20 ? digits[n / 10] : "";
        if (n >= 10) name += "十";
        name += digits[n % 10];
        if (!list.empty()) list += ' ';
        list += name;
        if (minutes) list += '=' + std::to_string(n);
        else if (n == 2) list += "/两/兩";
    }
    return list;
}

std::vector<ClockLanguage> ClockLanguages() {
    static const std::string hanHours = HanNumbers(1, 24, false);
    static const std::string hanMinutes = HanNumbers(1, 59, true) + " 零五=5 〇五=5";
    return {
    {"nl", Script::Latin,
     {{' ', 1, "een twee drie vier vijf zes zeven acht negen tien elf twaalf"}},
     "vijf=5 tien=10 twintig=20 vijfentwintig=25",
     {{"m ?minuten/minuut/min voor half H ?uur", -30, -1},
      {"m ?minuten/minuut/min over half H ?uur", -30, 1},
      {"half H ?uur", -30},
      {"kwart/kwartier voor H ?uur", -15},
      {"kwart/kwartier over H ?uur", 15},
      {"m ?minuten/minuut/min voor H ?uur", 0, -1},
      {"m ?minuten/minuut/min over H ?uur", 0, 1},
      {"<om/tot/vanaf/tegen/rond/rondom/voor/na/is/al H uur M", 0, 1},
      {"<om/tot/vanaf/tegen/rond/rondom/is/al H uur", 0}},
     "uur uren minuten dag dagen week weken maand maanden jaar mensen man personen kinderen kilo kg gram liter "
     "euro procent meter km keer stuks punten lang"},
    {"sv", Script::Latin,
     {{' ', 1, kSwedishHours}},
     "fem=5 tio=10 tjugo=20 tjugofem=25",
     {{"?klockan/klocka/kl m ?minuter/min i halv H", -30, -1, "kl "},
      {"?klockan/klocka/kl m ?minuter/min over halv H", -30, 1, "kl "},
      {"?klockan/klocka/kl halv H", -30, 0, "kl "},
      {"?klockan/klocka/kl kvart i H", -15, 0, "kl "},
      {"?klockan/klocka/kl kvart over H", 15, 0, "kl "},
      {"klockan/klocka/kl m ?minuter/min i H", 0, -1, "kl "},
      {"w ?minuter/min i H", 0, -1, "kl "},
      {"m minuter/min i H", 0, -1, "kl "},
      {"?klockan/klocka/kl m ?minuter/min over H", 0, 1, "kl "},
      {"klockan/klocka/kl T", 0, 0, "kl "},
      {"klockan/klocka/kl H", 0, 0, "kl "}},
     "timmar timme minuter dagar dag veckor vecka manader manad ar personer barn kilo kg gram liter kronor procent "
     "meter km ganger stycken poang rad",
     "vid till fore efter runt kring fran sedan innan ar", "",
     "ikvall kvall kvallen", "imorgon morgon morse imorse bitti"},
    {"da", Script::Latin,
     {{' ', 1, kDanishHours}},
     "fem=5 ti=10 tyve=20 femogtyve=25",
     {{"?klokken/klokka/kl m ?minutter/min i halv H", -30, -1, "kl "},
      {"?klokken/klokka/kl m ?minutter/min over halv H", -30, 1, "kl "},
      {"?klokken/klokka/kl halv H", -30, 0, "kl "},
      {"?klokken/klokka/kl kvart/kvarter i H", -15, 0, "kl "},
      {"?klokken/klokka/kl kvart/kvarter over H", 15, 0, "kl "},
      {"klokken/klokka/kl m ?minutter/min i H", 0, -1, "kl "},
      {"w ?minutter/min i H", 0, -1, "kl "},
      {"m minutter/min i H", 0, -1, "kl "},
      {"?klokken/klokka/kl m ?minutter/min over H", 0, 1, "kl "},
      {"klokken/klokka/kl T", 0, 0, "kl "},
      {"klokken/klokka/kl H", 0, 0, "kl "}},
     "timer time minutter dage dag uger uge maneder maned ar personer born kilo kg gram liter kroner procent meter "
     "km gange stykker point traek",
     "ved til for efter omkring fra siden inden er", "",
     "aften aftenen", "morgen morges formiddag"},
    {"nb", Script::Latin,
     {{' ', 1, kNorwegianHours}},
     "fem=5 ti=10 tjue=20 tjuefem=25",
     {{"?klokka/klokken/kl m ?minutter/min pa halv H", -30, -1, "kl "},
      {"?klokka/klokken/kl m ?minutter/min over halv H", -30, 1, "kl "},
      {"?klokka/klokken/kl halv H", -30, 0, "kl "},
      {"?klokka/klokken/kl kvart/kvarter pa H", -15, 0, "kl "},
      {"?klokka/klokken/kl kvart/kvarter over H", 15, 0, "kl "},
      {"klokka/klokken/kl m ?minutter/min pa H", 0, -1, "kl "},
      {"w ?minutter/min pa H", 0, -1, "kl "},
      {"m minutter/min pa H", 0, -1, "kl "},
      {"?klokka/klokken/kl m ?minutter/min over H", 0, 1, "kl "},
      {"klokka/klokken/kl T", 0, 0, "kl "},
      {"klokka/klokken/kl H", 0, 0, "kl "}},
     "timer time minutter dager dag uker uke maneder maned ar personer barn kilo kg gram liter kroner prosent meter "
     "km ganger stykker poeng rad",
     "ved til for etter rundt omkring fra siden innen er", "",
     "kveld kvelden", "morgen morges formiddag"},
    {"fi", Script::Latin,
     {{' ', 1, "yksi/yhden kaksi/kahden kolme/kolmen nelja/neljan viisi/viiden kuusi/kuuden seitseman kahdeksan "
               "yhdeksan kymmenen yksitoista kaksitoista"},
      {'l', 1, "yhdelta kahdelta kolmelta neljalta viidelta kuudelta seitsemalta kahdeksalta yhdeksalta kymmenelta "
               "yhdeltatoista kahdeltatoista"},
      {'n', 1, "yhteen kahteen kolmeen neljaan viiteen kuuteen seitsemaan kahdeksaan yhdeksaan kymmeneen "
               "yhteentoista kahteentoista"}},
     "viisi=5 viitta=5 viiden=5 kymmenen=10 kymmenta=10 kaksikymmenta=20 viittatoista=15 viisitoista=15",
     {{"varttia/vartin/vartti vaille/vailla/vajaa H", -15, 0, "klo "},
      {"varttia/vartin/vartti yli H", 15, 0, "klo "},
      {"m ?minuuttia vaille/vailla/vajaa puoli H", -30, -1, "klo "},
      {"m ?minuuttia yli puoli H", -30, 1, "klo "},
      {"m ?minuuttia vaille/vailla/vajaa H", 0, -1, "klo "},
      {"m ?minuuttia yli H", 0, 1, "klo "},
      {"puoli H", -30, 0, "klo "},
      {"<klo/kello T", 0}, {"<klo/kello E $", 0}},
     "tuntia minuuttia paivaa viikkoa kuukautta vuotta henkea ihmista lasta kiloa kg grammaa litraa euroa "
     "prosenttia metria km kertaa kappaletta pistetta",
     "kello klo"},
    {"pl", Script::Latin,
     {{'a', 1, "pierwsza druga trzecia czwarta piata szosta siodma osma dziewiata dziesiata jedenasta dwunasta"},
      {'j', 1, "pierwszej drugiej trzeciej czwartej piatej szostej siodmej osmej dziewiatej dziesiatej jedenastej "
               "dwunastej"},
      {'x', 13, "trzynastej czternastej pietnastej szesnastej siedemnastej osiemnastej dziewietnastej dwudziestej "
                "dwudziestej_pierwszej dwudziestej_drugiej dwudziestej_trzeciej"}},
     "piec=5 dziesiec=10 pietnascie=15 dwadziescia=20 dwadziescia_piec=25 trzydziesci=30 czterdziesci=40 "
     "czterdziesci_piec=45 piecdziesiat=50",
     {{"wpol do H", -30, 0, "o "},
      {"w pol do H", -30, 0, "o "},
      {"kwadrans po H", 15, 0, "o "},
      {"za kwadrans Ha", -15, 0, "o "},
      {"m ?minut po Hj", 0, 1, "o "},
      {"za m ?minut Ha", 0, -1, "o "},
      {"<o/od/do/przed/po/okolo hx M", 0, 1},
      {"<o/od/do/przed/po/okolo hx", 0},
      {"<o/od/do/przed/po/okolo Hj M", 0, 1},
      {"<o/godz/godzinie T", 0}, {"<o/godz/godzinie E $", 0}},
     "godziny godzin minut minuty dni tygodni miesiecy lat osob osoby kilo kg litry litrow zlotych zl procent "
     "metrow km razy sztuk punktow klasy klasa",
     "o od do po przed okolo juz jest teraz"},
    {"cs", Script::Latin,
     {{'o', 1, "jedne/jedna druhe treti ctvrte pate seste sedme osme devate desate jedenacte dvanacte"},
      {'k', 1, "jedna/jednu/jednou dve tri ctyri pet sest sedm osm devet deset jedenact dvanact trinact ctrnact "
               "patnact sestnact sedmnact osmnact devatenact dvacet"}},
     "pet=5 deset=10 patnact=15 dvacet=20 dvacet_pet=25 petadvacet=25 tricet=30 ctyricet=40 ctyricet_pet=45 "
     "petactyricet=45 padesat=50",
     {{"za m ?minut pul Ho", -30, -1, "v "},
      {"pul Ho", -30, 0, "v "},
      {"tri ctvrte/ctvrti/ctvrt na Hk", -15, 0, "v "},
      {"trictvrte na Hk", -15, 0, "v "},
      {"ctvrt na Hk", -45, 0, "v "},
      {"za m ?minut Hk", 0, -1, "v "},
      {"m ?minut po Ho", 0, 1, "v "},
      {"<v/ve/od/do Hk ?hodin M", 0, 1},
      {"<v/ve T", 0}, {"<v/ve E $", 0}},
     "hodiny hodina hodin minut minuty dni dnu tydny tydnu mesicu let lidi lide osob kilo kg litru korun procent "
     "metru km krat kusu bodu",
     "v ve o od do uz je po pred kolem"},
    {"uk", Script::Own,
     {{'a', 1, "перша друга третя четверта пята шоста сьома восьма девята десята одинадцята дванадцята"},
      {'u', 1, "першу другу третю четверту пяту шосту сьому восьму девяту десяту одинадцяту дванадцяту"},
      {'i', 1, "першої другої третьої четвертої пятої шостої сьомої восьмої девятої десятої одинадцятої "
               "дванадцятої"},
      {'j', 1, "першій другій третій четвертій пятій шостій сьомій восьмій девятій десятій одинадцятій "
               "дванадцятій тринадцятій чотирнадцятій пятнадцятій шістнадцятій сімнадцятій вісімнадцятій "
               "девятнадцятій двадцятій двадцять_першій двадцять_другій двадцять_третій"}},
     "пять=5 десять=10 пятнадцять=15 двадцять=20 двадцять_пять=25 тридцять=30 сорок=40 сорок_пять=45 пятдесят=50",
     {{"пів на Hu", -30, 0, "о "},
      {"пів Hi", -30, 0, "о "},
      {"за чверть Ha", -15, 0, "о "},
      {"без чверті Ha", -15, 0, "о "},
      {"чверть по/після Hj", 15, 0, "о "},
      {"чверть на Hu", -45, 0, "о "},
      {"m ?хвилин по Hj", 0, 1, "о "},
      {"за m ?хвилин Ha", 0, -1, "о "},
      {"w ?хвилин на Hu", -60, 1, "о "},
      {"m хвилин на Hu", -60, 1, "о "},
      {"<о/об/до/після/від/з Hj M", 0, 1},
      {"<о/об T", 0}, {"<о/об E $", 0}},
     "години годин хвилин хвилини днів дні тижнів місяців років людей осіб кілограмів кг літрів гривень грн "
     "відсотків метрів км разів штук",
     "о об до після близько від з вже зараз"},
    {"hu", Script::Own,
     {{' ', 1, "egy kettő/két három négy öt hat hét nyolc kilenc tíz tizenegy tizenkettő"},
      {'k', 1, "egykor kettőkor/kettokor háromkor/haromkor négykor/negykor ötkor/otkor hatkor hétkor/hetkor nyolckor "
               "kilenckor tízkor/tizkor tizenegykor tizenkettőkor/tizenkettokor", "", "-kor"},
      {'r', 1, "egyre kettőre háromra négyre ötre hatra hétre nyolcra kilencre tízre tizenegyre tizenkettőre", "",
       "-ra"},
      {'g', 1, "egyig kettőig háromig négyig ötig hatig hétig nyolcig kilencig tízig tizenegyig tizenkettőig", "",
       "-ig"},
      {'t', 1, "egytől kettőtől háromtól négytől öttől hattól héttől nyolctól kilenctől tíztől tizenegytől "
               "tizenkettőtől", "", "-tól"}},
     "öt=5 tíz=10 negyed=15 húsz=20 huszonöt=25 harminc=30 negyven=40 negyvenöt=45 ötven=50",
     {{"m perccel múlt/elmúlt fél H", -30, 1},
      {"m perc múlva fél H", -30, -1},
      {"m perccel múlt/elmúlt H", 0, 1},
      {"m perc múlva H", 0, -1},
      {"háromnegyed/haromnegyed H", -15},
      {"negyed H", -45},
      {"fél H", -30},
      {"fel hk", -30},                  // "fel" by itself is "up"
      {"H óra/ora harminckor", 30, 0, "", "-kor"},
      {"H óra/ora negyvenötkor", 45, 0, "", "-kor"},
      {"H óra/ora M", 0, 1}},
     "óra órás óráig órát perc nap napot hét hetet hónap év ember fő gyerek kiló kg gramm liter deka forint ft euró "
     "százalék méter km alkalom darab pont perccel"},
    {"it", Script::Latin,
     {{' ', 1, "una due tre quattro cinque sei sette otto nove dieci undici dodici"}},
     "cinque=5 dieci=10 quindici=15 venti=20 venticinque=25 trenta=30 quaranta=40 quarantacinque=45 cinquanta=50",
     {{"<alle/le/all/dalle/dall/l/verso/ore/delle/entro H e mezza/mezzo", 30},
      {"<alle/le/all/dalle/dall/l/verso/ore/delle/entro H e ?un quarto", 15},
      {"<alle/le/all/dalle/dall/l/verso/ore/delle/entro H e tre quarti", 45},
      {"<alle/le/all/dalle/dall/l/verso/ore/delle/entro H meno ?un quarto", -15},
      {"<alle/le/all/dalle/dall/l/verso/ore/delle/entro H meno m", 0, -1},
      {"<alle/le/all/dalle/dall/l/verso/ore/delle/entro H e M", 0, 1},
      {"<alle/dalle/ore T", 0}},
     "ore ora minuti minuto giorni giorno settimane mesi anni persone ragazzi ragazze bambini chili kg litri euro "
     "percento metri km volte pezzi punti di"},
    {"ro", Script::Latin,
     {{' ', 1, "unu/una doua trei patru cinci sase sapte opt noua zece unsprezece doisprezece/douasprezece"}},
     "cinci=5 zece=10 douazeci=20 douazeci_si_cinci=25 treizeci=30 patruzeci=40 patruzeci_si_cinci=45 cincizeci=50",
     {{"<la/ora/pe/dupa/pana/inainte/e/este/spre H si jumatate", 30},
      {"<la/ora/pe/dupa/pana/inainte/e/este/spre H jumate", 30},
      {"<la/ora/pe/dupa/pana/inainte/e/este/spre H jumatate", 30},
      {"<la/ora/pe/dupa/pana/inainte/e/este/spre H si jumate", 30},
      {"<la/ora/pe/dupa/pana/inainte/e/este/spre H si un sfert", 15},
      {"<la/ora/pe/dupa/pana/inainte/e/este/spre H fara un sfert", -15},
      {"<la/ora/pe/dupa/pana/inainte/e/este/spre H fara m", 0, -1},
      {"<la/ora/pe/dupa/pana/inainte/e/este/spre H si M", 0, 1},
      {"<la/ora/dupa/pana T", 0}, {"<la/ora E $", 0}},
     "ore ora minute zile zi saptamani luni ani persoane oameni copii kilograme kile kg litri lei euro suta metri km "
     "ori bucati puncte"},
    {"ca", Script::Latin,
     {{' ', 1, "una dues tres quatre cinc sis set vuit nou deu onze dotze"}},
     "cinc=5 deu=10 vint=20 vint_i_cinc=25",
     {{"dos quarts de/d H", -30, 0, "les "},
      {"tres quarts de/d H", -15, 0, "les "},
      {"un quart de/d H", -45, 0, "les "},
      {"<les/la H i mitja", 30},
      {"<les/la H i quart", 15},
      {"<les/la H menys quart", -15},
      {"<les/la H menys m", 0, -1},
      {"<les/la H i m", 0, 1}},
     "hores hora minuts dies dia setmanes mesos anys persones nens quilos kg litres euros metres km vegades punts",
     "les la"},
    {"id", Script::Latin,
     {{' ', 1, "satu dua tiga empat lima enam tujuh delapan sembilan sepuluh sebelas dua_belas"}},
     "lima=5 sepuluh=10 lima_belas=15 seperempat=15 dua_puluh=20 dua_puluh_lima=25 setengah=30 tiga_puluh=30",
     {{"?jam/pukul/jm setengah H", -30, 0, "pukul "},
      {"jam/pukul/jm H kurang m ?menit", 0, -1, "pukul "},
      {"jam/pukul/jm H lewat/lebih M ?menit", 0, 1, "pukul "},
      {"jam/pukul/jm H !malam/pagi/siang/sore", 0, 0, "pukul "}},
     "jam menit hari minggu bulan tahun orang anak kilo kg liter juta ribu rupiah persen meter km kali buah potong"},
    {"el", Script::Own,
     {{'h', 1, "μια/μιασ δυο τρεισ τεσσερισ/τεσσερεισ πεντε εξι επτα/εφτα οκτω/οχτω εννια/εννεα δεκα "
               "εντεκα/ενδεκα δωδεκα"},
      {'m', 1, "μιαμιση δυομιση/δυομισι τρεισημιση/τρεισημισι τεσσερισημιση/τεσσερισημισι πεντεμιση/πεντεμισι "
               "εξιμιση/εξιμισι επταμιση/επταμισι/εφταμιση/εφταμισι οκταμιση/οχταμιση/οκταμισι/οχταμισι/οκτωμισι/οχτωμισι/οκτωμιση/οχτωμιση "
               "εννιαμιση/εννιαμισι δεκαμιση/δεκαμισι εντεκαμιση/εντεκαμισι δωδεκαμιση/δωδεκαμισι"}},
     "πεντε=5 δεκα=10 εικοσι=20 εικοσι_πεντε=25 εικοσιπεντε=25 τριαντα=30 σαραντα=40",
     {{"<στισ/τισ/στη/στην/τη/την/οι/κατα/ωσ/μεχρι/ειναι hm", 30},
      {"<στισ/τισ/στη/στην/τη/την/οι/κατα/ωσ/μεχρι/ειναι Hh και μιση/μισι", 30},
      {"<στισ/τισ/στη/στην/τη/την/οι/κατα/ωσ/μεχρι/ειναι Hh και τεταρτο", 15},
      {"<στισ/τισ/στη/στην/τη/την/οι/κατα/ωσ/μεχρι/ειναι Hh παρα τεταρτο", -15},
      {"<στισ/τισ/στη/στην/τη/την/οι/κατα/ωσ/μεχρι/ειναι Hh παρα m", 0, -1},
      {"<στισ/τισ/στη/στην/τη/την/οι/κατα/ωσ/μεχρι/ειναι Hh και m", 0, 1},
      {"<στισ/τισ T", 0}, {"<στισ/τισ E $", 0}},
     "ωρεσ ωρα λεπτα μερεσ μερα ημερεσ εβδομαδεσ μηνεσ χρονια ατομα παιδια κιλα λιτρα ευρω μετρα χιλιομετρα φορεσ "
     "κομματια ποντουσ"},
    {"vi", Script::Own,
     {{' ', 1, "một hai ba bốn/tư năm sáu bảy/bẩy tám chín mười mười_một mười_hai"}},
     "năm=5 mười=10 mười_lăm=15 mười_năm=15 hai_mươi=20 hai_mươi_lăm=25 ba_mươi=30 bốn_mươi=40 bốn_lăm=45 "
     "bốn_mươi_lăm=45 năm_mươi=50",
     {{"kém m ?phút H giờ/h/g", 0, -1},
      {"H giờ/h/g rưỡi", 30},
      {"<lúc/khoảng/tầm/trước/sau/đến/từ H rưỡi", 30},
      {"H giờ/h/g kém m ?phút", 0, -1},
      {"H giờ/h/g M ?phút/p", 0, 1},
      {"<lúc/khoảng/tầm/đến/từ E giờ/h/g", 0}},
     "người ngày tuần tháng năm tiếng cái con kg cân lít đồng nghìn triệu mét km lần"},
    {"tr", Script::Latin,
     {{' ', 1, "bir iki uc dort bes alti yedi sekiz dokuz on on_bir on_iki"},
      {'e', 1, "bire ikiye uce dorde bese altiya yediye sekize dokuza ona on_bire on_ikiye"},
      {'i', 1, "biri ikiyi ucu dordu besi altiyi yediyi sekizi dokuzu onu on_biri on_ikiyi"}},
     "bes=5 on=10 ceyrek=15 yirmi=20 yirmi_bes=25",
     {{"H bucukta", 30, 0, "", "'da"},
      {"H bucuktan", 30, 0, "", "'dan"},
      {"H bucuga", 30, 0, "", "'a"},
      {"<saat H bucuk", 30},
      {"H bucuk >gibi/civari/sularinda/oldu", 30},
      {"He m kala", 0, -1, "", "'te"},
      {"He m var", 0, -1},
      {"Hi m gece", 0, 1, "", "'te"},
      {"Hi m geciyor", 0, 1}},
     "saat dakika gun hafta ay yil kisi cocuk kilo kg litre lira tl metre km kere kez tane puan", "",
     "e a ye ya i u yi yu"},
    {"ar", Script::Own,
     {{' ', 1, "الواحدة/الواحده الثانية/الثانيه الثالثة/الثالثه الرابعة/الرابعه الخامسة/الخامسه السادسة/السادسه "
               "السابعة/السابعه الثامنة/الثامنه التاسعة/التاسعه العاشرة/العاشره الحادية_عشرة/الحادية_عشر/الحاديه_عشر "
               "الثانية_عشرة/الثانية_عشر/الثانيه_عشر"},
      {'s', 1, "واحدة/واحده/وحدة/وحده ثنتين/تنتين/اثنين/اتنين ثلاثة/ثلاثه/تلاتة/تلاته اربعة/اربعه خمسة/خمسه ستة/سته "
               "سبعة/سبعه ثمانية/ثمانيه/تمانية/تمانيه تسعة/تسعه عشرة/عشره حداشر/احدعش/حدعش اتناشر/اثنعش/اطنعش"}},
     "خمس=5 خمسة=5 خمسه=5 عشر=10 عشرة=10 عشره=10 ثلث=20 تلت=20 ربع=15 ربعا=15 الربع=15 الثلث=20",
     {{"H والنصف/ونصف/ونص/والنص", 30},
      {"H والربع/وربع", 15},
      {"H والثلث/وثلث/وتلت", 20},
      {"H الا m ?دقائق", 0, -1},
      {"H وعشر/وعشرة ?دقائق", 10},
      {"H وخمس/وخمسة ?دقائق", 5},
      {"<الساعة/الساعه/عالساعة/ساعة Hs والنصف/ونصف/ونص/والنص", 30},
      {"<الساعة/الساعه/عالساعة/ساعة Hs والربع/وربع", 15},
      {"<الساعة/الساعه/عالساعة/ساعة Hs والثلث/وثلث/وتلت", 20},
      {"<الساعة/الساعه/عالساعة/ساعة Hs الا m", 0, -1}},
     "ساعات ساعة دقيقة ايام يوم اسابيع اشهر سنوات سنة اشخاص اطفال كيلو كغ لتر دولار متر مرات"},
    {"he", Script::Own,
     {{' ', 1, "אחת שתיים/שתים שלוש ארבע חמש שש שבע שמונה תשע עשר אחת_עשרה/אחתעשרה שתים_עשרה/שתיים_עשרה"},
      {'b', 1, "באחת בשתיים/בשתים בשלוש בארבע בחמש בשש בשבע בשמונה בתשע בעשר באחת_עשרה בשתים_עשרה/בשתיים_עשרה",
       "ב-"},
      {'l', 1, "לאחת לשתיים/לשתים לשלוש לארבע לחמש לשש לשבע לשמונה לתשע לעשר לאחת_עשרה לשתים_עשרה/לשתיים_עשרה",
       "ל-"},
      {'m', 1, "מאחת משתיים/משתים משלוש מארבע מחמש משש משבע משמונה מתשע מעשר מאחת_עשרה משתים_עשרה/משתיים_עשרה",
       "מ-"}},
     "וחמישה=5 ועשרה=10 ועשרים=20",
     {{"ברבע hl", -15, 0, "ב-!"}, {"ברבע ל H", -15, 0, "ב-!"},
      {"בעשרה hl", -10, 0, "ב-!"}, {"בחמישה hl", -5, 0, "ב-!"}, {"בעשרים hl", -20, 0, "ב-!"},
      {"רבע hl", -15, 0, "!"}, {"רבע ל H", -15, 0, "!"},
      {"עשרה hl", -10, 0, "!"}, {"חמישה hl", -5, 0, "!"}, {"עשרים hl", -20, 0, "!"},
      {"<בשעה/השעה/שעה/עד/אחרי/לפני/בסביבות/כבר/עכשיו H וחצי", 30},
      {"<בשעה/השעה/שעה/עד/אחרי/לפני/בסביבות/כבר/עכשיו H ורבע", 15},
      {"hb וחצי", 30}, {"hb ורבע", 15}, {"hl וחצי", 30}, {"hl ורבע", 15}, {"hm וחצי", 30}, {"hm ורבע", 15},
      {"<ב/ל/מ H וחצי", 30}, {"<ב/ל/מ H ורבע", 15},
      {"hb w ?דקות", 0, 1}},
     "שעות שעה דקות ימים יום שבועות חודשים שנים אנשים ילדים קילו קג ליטר שקל שקלים אחוז מטר קמ פעמים נקודות"},
    {"hi", Script::Own,
     {{' ', 1, "एक दो तीन चार पांच छह/छः/छ/छे सात आठ नौ दस ग्यारह बारह"}},
     "पांच=5 दस=10 पंद्रह=15 पन्द्रह=15 बीस=20 पच्चीस=25 तीस=30 चालीस=40 पैंतालीस=45 पचास=50",
     {{"साढे H >बजे/बजकर", 30},
      {"सवा H >बजे", 15},
      {"पौने H >बजे", -15},
      {"H बजकर M मिनट >पर/हो/हुए/में", 0, 1},
      {"H बजने में m मिनट", 0, -1}},
     ""},
    {"ko", Script::Glued,
     {{' ', 1, "한 두 세 네 다섯 여섯 일곱 여덟 아홉 열 열한 열두"}},
     "오=5 십=10 십오=15 이십=20 이십오=25 삼십=30 사십=40 사십오=45 오십=50",
     {{"H 시 m 분 전", 0, -1},
      {"H 시 반", 30},
      {"H 시 M 분", 0, 1},
      {"E 시", 0}},
     "시간 시간전"},
    {"th", Script::Unspaced,
     {{' ', 1, "หนึ่ง/นึง สอง สาม สี่ ห้า หก เจ็ด แปด เก้า สิบ สิบเอ็ด"}},
     "สิบ=10 สิบห้า=15 ยี่สิบ=20 สามสิบ=30 สี่สิบห้า=45",
     {{"H ทุ่ม ครึ่ง", 18 * 60 + 30},
      {"H ทุ่ม", 18 * 60},
      {"ตี H ครึ่ง", 30},
      {"ตี H", 0},
      {"บ่าย H ?โมง ครึ่ง", 12 * 60 + 30},
      {"บ่าย H ?โมง", 12 * 60},
      {"H โมง ครึ่ง เย็น", 12 * 60 + 30},
      {"H โมง เย็น ครึ่ง", 12 * 60 + 30},
      {"H โมง เย็น", 12 * 60},
      {"H โมง ครึ่ง", 30},
      {"H โมง เช้า", 0},
      {"T >น", 0}},
     ""},
    // Only what the models get wrong: they know "7時半", and make 19時 a nine.
    {"ja", Script::Glued,
     {{' ', 1, hanHours.c_str()}, {'E', 13, "十三 十四 十五 十六 十七 十八 十九 二十 二十一 二十二 二十三 二十四"}},
     hanMinutes.c_str(),
     {{"H 時 m 分 前", 0, -1},
      {"H 時 m 分", 0, 1},
      {"H 時 M 分", 0, 1},
      {"E 時 半", 30},
      {"E 時", 0}},
     "時間 時間半"},
    {"zh-Hans", Script::Glued,
     {{' ', 1, hanHours.c_str()}},
     hanMinutes.c_str(),
     {{"差 m 分 H 点 ?钟", 0, -1},
      {"差 一刻 H 点 ?钟", -15},
      {"H 点 差 m 分", 0, -1},
      {"H 点 差 一刻", -15},
      {"H 点 一刻", 15},
      {"H 点 三刻", 45},
      {"H 点 半", 30},
      {"^这/那/有/每/哪/同 H 点 ?过 m 分", 0, 1},
      {"^这/那/有/每/哪/同 H 点 ?过 M 分", 0, 1},
      {"^这/那/有/每/哪/同 H 点 W !分", 0, 1}},
     "重要 关键 明显 清楚 有趣 必要 有用 公里 公斤 米 元 块 倍 个 度 岁 万 亿"},
    {"zh-Hant", Script::Glued,
     {{' ', 1, hanHours.c_str()}},
     hanMinutes.c_str(),
     {{"差 m 分 H 點 ?鐘/鍾", 0, -1},
      {"差 一刻 H 點 ?鐘/鍾", -15},
      {"H 點 差 m 分", 0, -1},
      {"H 點 差 一刻", -15},
      {"H 點 一刻", 15},
      {"H 點 三刻", 45},
      {"H 點 半", 30},
      {"^這/那/有/每/哪/同 H 點 ?過 m 分", 0, 1},
      {"^這/那/有/每/哪/同 H 點 ?過 M 分", 0, 1},
      {"^這/那/有/每/哪/同 H 點 W !分", 0, 1}},
     "重要 關鍵 明顯 清楚 有趣 必要 有用 公里 公斤 米 元 塊 倍 個 度 歲 萬 億"},
    };
}

// Words that are times by themselves.
struct Fixed {
    const char* code;
    const char* pattern;
    int minutes;
    int each = 0;                   // as in Phrase
};
constexpr Fixed kFixed[] = {
    {"hi", "डेढ >बजे", 90}, {"hi", "ढाई >बजे", 150}, {"hi", "अढाई >बजे", 150}, {"hi", "सवा >बजे", 75},
    {"hi", "पौन >बजे", 12 * 60 + 45},
    {"it", "mezzogiorno e mezzo/mezza", 12 * 60 + 30},
    {"ja", "0/零 時 m 分", 0, 1}, {"ja", "0/零 時 M 分", 0, 1}, {"ja", "0/零 時 半", 30},
    {"zh-Hans", "0/零 点 m 分", 0, 1}, {"zh-Hans", "0/零 点 M 分", 0, 1}, {"zh-Hans", "0/零 点 半", 30},
    {"zh-Hant", "0/零 點 m 分", 0, 1}, {"zh-Hant", "0/零 點 M 分", 0, 1}, {"zh-Hant", "0/零 點 半", 30},
    {"th", "บ่ายโมง ครึ่ง", 13 * 60 + 30}, {"th", "บ่ายโมง", 13 * 60}, {"th", "เที่ยงคืน ครึ่ง", 30},
    {"th", "เที่ยง ครึ่ง", 12 * 60 + 30}, {"th", "ทุ่ม ครึ่ง", 19 * 60 + 30},
};

// ===== READING =====

// The letter without its accent, for the Latin ones of these languages.
const char* PlainLatin(char32_t c) {
    static const struct { std::u32string_view letters; const char* plain; } kPlain[] = {
        {U"àáâãäåāăą", "a"}, {U"çćč", "c"}, {U"ďđ", "d"}, {U"èéêëęě", "e"}, {U"ğ", "g"}, {U"ìíîïı", "i"},
        {U"ł", "l"}, {U"ñńň", "n"}, {U"òóôõöøő", "o"}, {U"ř", "r"}, {U"śşšș", "s"}, {U"ťţț", "t"},
        {U"ùúûüůűū", "u"}, {U"ýÿ", "y"}, {U"źżž", "z"}, {U"æ", "ae"}, {U"œ", "oe"}, {U"ĳ", "ij"}};
    for (const auto& entry : kPlain)
        if (entry.letters.find(c) != std::u32string_view::npos) return entry.plain;
    return nullptr;
}

// The way the table is written: small, and without what a chat leaves out.
void AppendFolded(std::string& out, char32_t c, Script script) {
    c = SmallLetter(c);
    if (c >= 0xFF10 && c <= 0xFF19) c = c - 0xFF10 + '0';       // the wide digits of a Japanese keyboard
    if (script == Script::Latin) {
        if (const char* plain = PlainLatin(c)) { out += plain; return; }
    }
    switch (c) {
        case 0x3AC: c = 0x3B1; break;                                       // Greek accents
        case 0x3AD: c = 0x3B5; break;
        case 0x3AE: c = 0x3B7; break;
        case 0x3AF: case 0x3CA: case 0x390: c = 0x3B9; break;
        case 0x3CC: c = 0x3BF; break;
        case 0x3CD: case 0x3CB: case 0x3B0: c = 0x3C5; break;
        case 0x3CE: c = 0x3C9; break;
        case 0x3C2: c = 0x3C3; break;                                       // the s at the end of a word
        case 0x622: case 0x623: case 0x625: case 0x671: c = 0x627; break;   // alef with a sign
        case 0x640: return;                                                 // a stretched line
        case 0x901: c = 0x902; break;                                       // Hindi: the two nasal signs
        case 0x93C: return;                                                 // and the dot below
        case 0x95C: c = 0x921; break;
        case 0x95D: c = 0x922; break;
        default: break;
    }
    if ((c >= 0x591 && c <= 0x5C7) || (c >= 0x64B && c <= 0x65F) || c == 0x670) return;     // vowel signs
    AppendUtf8(out, c);
}

struct Word {
    std::string text;               // folded
    size_t begin = 0, end = 0;      // in the message
    int number = -1;                // of one or two digits
};

std::vector<std::string> Split(std::string_view list, char at) {
    std::vector<std::string> parts;
    for (size_t start = 0; start <= list.size();) {
        const size_t end = std::min(list.find(at, start), list.size());
        if (end > start) parts.emplace_back(list.substr(start, end - start));
        start = end + 1;
    }
    return parts;
}

// "dua_belas": two words.
using Name = std::vector<std::string>;
struct Named {
    Name words;
    int value = 0;
    size_t form = 0;                // of an hour: its place in the table
};

struct Item {
    enum class Kind { Words, Hour, Minutes, Time, Before, After, NotBefore, NotAfter, End } kind = Kind::Words;
    std::vector<std::string> words;
    bool optional = false;
    char form = 0;                  // Hour: 0 for any
    int least = 1;                  // Hour, in digits
    int fewest = 0, most = 59;      // Minutes
    bool digits = true;             // Hour, Minutes: in digits too
};

struct Rule {
    std::vector<Item> items;
    int offset = 0, each = 0;
    std::string before, after;
    bool fixed = false;             // `offset` is the time
    bool time = false;              // it holds a T
};

struct Language {
    const ClockLanguage* table = nullptr;
    std::vector<Named> hours, minutes;
    std::vector<Rule> rules;
    std::vector<std::string> counted, at, endings, evening, otherDay;
    std::vector<std::string> vocabulary;            // Script::Glued: the words to find, the longest first
};

bool In(const std::string& word, const std::vector<std::string>& list) {
    return std::find(list.begin(), list.end(), word) != list.end();
}

Rule MakeRule(const char* pattern, int offset, int each, const char* before, const char* after) {
    Rule rule;
    rule.offset = offset;
    rule.each = each;
    rule.before = before;
    rule.after = after;
    for (std::string text : Split(pattern, ' ')) {
        Item item;
        if (text[0] == '<') item.kind = Item::Kind::Before;
        else if (text[0] == '>') item.kind = Item::Kind::After;
        else if (text[0] == '!') item.kind = Item::Kind::NotAfter;
        else if (text[0] == '^') item.kind = Item::Kind::NotBefore;
        else if (text[0] == '?') item.optional = true;
        else if (text == "T") item.kind = Item::Kind::Time;
        else if (text == "$") item.kind = Item::Kind::End;
        else if (text == "E") { item.kind = Item::Kind::Hour; item.form = 'E'; item.least = 13; }
        else if (text == "H" || (text.size() == 2 && (text[0] == 'H' || text[0] == 'h'))) {
            item.kind = Item::Kind::Hour;
            item.form = text.size() > 1 ? text[1] : '\0';
            item.digits = text[0] == 'H';
        }
        else if (text == "M" || text == "m" || text == "w" || text == "W") {
            item.kind = Item::Kind::Minutes;
            item.fewest = text == "W" ? 10 : 0;
            item.most = text == "M" || text == "W" ? 59 : 29;
            item.digits = text != "w";
        }
        if (item.kind == Item::Kind::Words || item.kind == Item::Kind::Before || item.kind == Item::Kind::After ||
            item.kind == Item::Kind::NotAfter || item.kind == Item::Kind::NotBefore) {
            if (item.kind != Item::Kind::Words || item.optional) text.erase(0, 1);
            item.words = Split(text, '/');
        }
        rule.time = rule.time || item.kind == Item::Kind::Time;
        rule.items.push_back(std::move(item));
    }
    return rule;
}

Language ReadLanguage(const ClockLanguage& table) {
    Language language;
    language.table = &table;
    size_t place = 0;
    for (const HourForm& form : table.hours) {
        int hour = form.first;
        for (const std::string& names : Split(form.words, ' ')) {
            for (const std::string& name : Split(names, '/')) language.hours.push_back({Split(name, '_'), hour, place});
            ++hour;
        }
        ++place;
    }
    for (const std::string& entry : Split(table.minutes, ' ')) {
        const size_t equals = entry.find('=');
        language.minutes.push_back({Split(entry.substr(0, equals), '_'), std::stoi(entry.substr(equals + 1)), 0});
    }
    // "dua belas" before "dua".
    const auto longest = [](const Named& a, const Named& b) { return a.words.size() > b.words.size(); };
    std::stable_sort(language.hours.begin(), language.hours.end(), longest);
    std::stable_sort(language.minutes.begin(), language.minutes.end(), longest);
    for (const Phrase& p : table.phrases) language.rules.push_back(MakeRule(p.pattern, p.offset, p.each, p.before, p.after));
    for (const Fixed& f : kFixed) {
        if (std::string_view(f.code) != table.code) continue;
        language.rules.push_back(MakeRule(f.pattern, f.minutes, f.each, "", ""));
        language.rules.back().fixed = true;
    }
    language.counted = Split(table.counted, ' ');
    language.at = Split(table.at, ' ');
    language.endings = Split(table.endings, ' ');
    language.evening = Split(table.evening, ' ');
    language.otherDay = Split(table.otherDay, ' ');
    if (table.script == Script::Glued || table.script == Script::Unspaced) {
        std::vector<std::string>& all = language.vocabulary;
        for (const Named& n : language.hours) all.insert(all.end(), n.words.begin(), n.words.end());
        for (const Named& n : language.minutes) all.insert(all.end(), n.words.begin(), n.words.end());
        for (const Rule& rule : language.rules)
            for (const Item& item : rule.items) all.insert(all.end(), item.words.begin(), item.words.end());
        all.insert(all.end(), language.counted.begin(), language.counted.end());
        std::stable_sort(all.begin(), all.end(),
                         [](const std::string& a, const std::string& b) { return a.size() > b.size(); });
    }
    return language;
}

const Language* FindLanguage(const std::string& code) {
    static std::mutex mutex;
    static std::map<std::string, Language> read;
    std::lock_guard<std::mutex> lock(mutex);
    const auto known = read.find(code);
    if (known != read.end()) return &known->second;
    static const std::vector<ClockLanguage> tables = ClockLanguages();     // the languages read point into it
    for (const ClockLanguage& table : tables)
        if (code == table.code) return &read.emplace(code, ReadLanguage(table)).first->second;
    return nullptr;
}

std::string Written(int minutes) {
    const int rest = minutes % 60;
    return std::to_string(minutes / 60) + (rest < 10 ? ":0" : ":") + std::to_string(rest);
}

class Reader {
public:
    Reader(std::string_view text, const Language& language) : text_(text), language_(language) {
        const Script script = language.table->script;
        for (size_t at = 0, used = 0; at < text.size();) {
            char32_t c = DecodeUtf8(text, at, used);
            const auto isDigit = [](char32_t d) { return IsDigit(d) || (d >= 0xFF10 && d <= 0xFF19); };
            const bool digits = c != kInvalidCharacter && isDigit(c);
            if (!digits && (c == kInvalidCharacter || !IsLetter(c))) { at += used; continue; }
            Word word;
            word.begin = at;
            if ((script == Script::Glued || script == Script::Unspaced) && !digits) {
                // The longest word of the table that is here, or one letter.
                word.end = at + used;
                for (const std::string& known : language.vocabulary) {
                    if (text.substr(at, known.size()) != known) continue;
                    word.end = at + known.size();
                    break;
                }
                word.text = std::string(text.substr(at, word.end - at));
                at = word.end;
                words_.push_back(std::move(word));
                continue;
            }
            while (at < text.size()) {
                c = DecodeUtf8(text, at, used);
                if (c == kInvalidCharacter) break;
                // "п'ять" is one word, "all'una" two.
                if (!digits && script == Script::Own && (c == '\'' || c == 0x2019 || c == 0x2BC) && at > word.begin) {
                    size_t next = 0;
                    const char32_t after = DecodeUtf8(text, at + used, next);
                    if (after == kInvalidCharacter || !IsLetter(after)) break;
                    at += used;
                    continue;
                }
                if (digits ? !isDigit(c) : !IsLetter(c)) break;
                AppendFolded(word.text, c, script);
                at += used;
            }
            word.end = at;
            if (digits && word.text.size() <= 2) word.number = std::stoi(word.text);
            words_.push_back(std::move(word));
        }
    }

    // What the words from `i` on say, and the word after them.
    struct Found { std::string text; size_t next = 0; };
    std::optional<Found> FindAt(size_t i) const {
        for (const Rule& rule : language_.rules)
            if (std::optional<Found> found = Match(rule, i)) return found;
        return std::nullopt;
    }

    size_t Count() const { return words_.size(); }
    const Word& At(size_t i) const { return words_[i]; }

private:
    // Whether nothing but spaces, a hyphen, an apostrophe or the full stop of
    // "kl." stands between word `i` and the next.
    bool Joined(size_t i) const {
        if (i + 1 >= words_.size()) return false;
        const std::string_view gap = text_.substr(words_[i].end, words_[i + 1].begin - words_[i].end);
        if (gap == ". " || gap == ".") return words_[i].text == "kl";
        if (gap == "-" || gap == "'" || gap == "\xE2\x80\x99") return true;
        for (size_t at = 0, used = 0; at < gap.size(); at += used) {
            const char32_t c = DecodeUtf8(gap, at, used);
            if (c != ' ' && c != '\t' && c != 0xA0 && c != 0x202F) return false;
        }
        return true;
    }

    // Whether the digits at `i` and the ones after them are one number, a
    // date, a price or a time.
    bool GluedDigits(size_t i) const {
        if (i + 1 >= words_.size()) return false;
        const auto digit = [](const Word& word) { return IsDigit(static_cast<unsigned char>(word.text[0])); };
        if (!digit(words_[i]) || !digit(words_[i + 1])) return false;
        const std::string_view gap = text_.substr(words_[i].end, words_[i + 1].begin - words_[i].end);
        return gap == "." || gap == "," || gap == ":" || gap == "/";
    }
    // Whether the digits at `i` are a piece of one, or of an amount.
    bool PieceOfNumber(size_t i) const {
        if ((i > 0 && GluedDigits(i - 1)) || GluedDigits(i)) return true;
        const std::string_view rest = text_.substr(words_[i].end);
        return !rest.empty() && (rest[0] == '%' || rest.substr(0, 3) == "\xE2\x82\xAC");
    }

    // Whether nothing of the clause follows word `i`.
    bool ClauseEnds(size_t i) const {
        const std::string_view rest = text_.substr(words_[i].end);
        if (rest.empty()) return true;
        if (std::string_view(".,;!?)\n\r").find(rest[0]) == std::string_view::npos) return false;
        return rest.size() == 1 || rest[1] < '0' || rest[1] > '9';
    }

    bool Is(size_t i, const Name& name) const {
        for (size_t k = 0; k < name.size(); ++k) {
            if (i + k >= words_.size() || words_[i + k].text != name[k]) return false;
            if (k + 1 < name.size() && !Joined(i + k)) return false;
        }
        return true;
    }

    std::optional<Found> Match(const Rule& rule, size_t start) const {
        size_t at = start;              // the word the next item is to match
        int hour = -1, minutes = 0;
        std::string before = rule.before, after = rule.after;
        bool any = false;               // something matched yet
        bool bare = false;              // minutes such as "7", nothing saying yet that they are some
        const auto joined = [&]() { return !any || Joined(at - 1); };
        for (const Item& item : rule.items) {
            switch (item.kind) {
                case Item::Kind::Before:
                    if (start == 0 || !Joined(start - 1) || !In(words_[start - 1].text, item.words)) return std::nullopt;
                    break;
                case Item::Kind::NotBefore:
                    if (start > 0 && Joined(start - 1) && In(words_[start - 1].text, item.words)) return std::nullopt;
                    break;
                case Item::Kind::After:
                    if (at >= words_.size() || !joined() || !In(words_[at].text, item.words)) return std::nullopt;
                    break;
                case Item::Kind::End:
                    if (at == 0 || !ClauseEnds(at - 1)) return std::nullopt;
                    break;
                case Item::Kind::Time:
                    if (at + 1 >= words_.size() || !joined() || words_[at].number < 0 || words_[at + 1].number < 0 ||
                        words_[at + 1].text.size() != 2 || words_[at].number > 24 || words_[at + 1].number > 59) return std::nullopt;
                    if (!GluedDigits(at) || (at > 0 && GluedDigits(at - 1)) || GluedDigits(at + 1)) return std::nullopt;
                    hour = words_[at].number;
                    minutes = words_[at + 1].number;
                    at += 2;
                    any = true;
                    break;
                case Item::Kind::NotAfter:
                    if (at < words_.size() && joined() && In(words_[at].text, item.words)) return std::nullopt;
                    break;
                case Item::Kind::Words:
                    if (at < words_.size() && joined() && In(words_[at].text, item.words)) { ++at; any = true; bare = bare && !item.optional; }
                    else if (!item.optional) return std::nullopt;
                    break;
                case Item::Kind::Hour: {
                    if (at >= words_.size() || !joined()) return std::nullopt;
                    if (words_[at].number >= 0) {
                        hour = words_[at].number;
                        if (!item.digits || hour < item.least || hour > 24 || PieceOfNumber(at)) return std::nullopt;
                        ++at;
                        if (item.form != 0 && item.least == 1 && !language_.endings.empty()) {
                            if (at >= words_.size() || !Joined(at - 1) || !In(words_[at].text, language_.endings)) return std::nullopt;
                            ++at;
                        }
                    } else {
                        const Named* found = nullptr;
                        for (const Named& name : language_.hours) {
                            const HourForm& form = *(language_.table->hours.begin() + name.form);
                            if (item.form != 0 && form.form != item.form) continue;
                            if (!Is(at, name.words)) continue;
                            found = &name;
                            break;
                        }
                        if (!found) return std::nullopt;
                        const HourForm& form = *(language_.table->hours.begin() + found->form);
                        hour = found->value;
                        at += found->words.size();
                        // A '!' says that the phrase knows better than the form.
                        if (before.empty() || before.back() != '!') before += form.before;
                        if (after.empty()) after = form.after;
                    }
                    any = true;
                    break;
                }
                case Item::Kind::Minutes: {
                    if (at >= words_.size() || !joined()) return std::nullopt;
                    if (words_[at].number >= 0) {
                        minutes = words_[at].number;
                        const bool whole = item.most < 30 || words_[at].text.size() == 2;
                        if (!item.digits || !whole || PieceOfNumber(at)) return std::nullopt;
                        bare = minutes % 5 != 0 && item.most < 30;
                        ++at;
                    } else {
                        const auto name = std::find_if(language_.minutes.begin(), language_.minutes.end(),
                                                       [&](const Named& n) { return Is(at, n.words); });
                        if (name == language_.minutes.end()) return std::nullopt;
                        minutes = name->value;
                        at += name->words.size();
                    }
                    if (minutes < item.fewest || minutes > item.most) return std::nullopt;
                    any = true;
                    break;
                }
            }
        }
        if (!any || bare || (hour < 0 && !rule.fixed)) return std::nullopt;
        if (at < words_.size() && Joined(at - 1) && In(words_[at].text, language_.counted)) return std::nullopt;
        // "3D": the digits are part of a name.
        const size_t end = words_[at - 1].end;
        if (words_[at - 1].number >= 0 && end < text_.size() && text_[end] >= 'A' && text_[end] <= 'Z') return std::nullopt;

        int time = rule.offset + rule.each * minutes;
        if (!rule.fixed) {
            // Before one is twelve something, on a clock that does not say
            // which half of the day.
            if (time < 0 && hour == 1) hour = 13;
            time += hour * 60;
            if (rule.time) time += minutes;
        }
        if (time < 0 || time > 24 * 60) return std::nullopt;
        if (time >= 5 * 60 && time < 12 * 60 && IsInTheEvening(start, at)) time += 12 * 60;

        if (!before.empty() && before.back() == '!') before.pop_back();
        if (!rule.before.empty() && start > 0 && Joined(start - 1) && In(words_[start - 1].text, language_.at)) before.clear();
        // "Klockan åtta" begins with a capital.
        if (!before.empty() && before[0] >= 'a' && before[0] <= 'z' && IsCapital(words_[start].begin)) before[0] -= 32;
        return Found{before + Written(time) + after, at};
    }

    bool IsCapital(size_t at) const {
        size_t used = 0;
        const char32_t c = DecodeUtf8(text_, at, used);
        return c != kInvalidCharacter && SmallLetter(c) != c;
    }

    // An evening word is one of the three words on either side.
    bool IsInTheEvening(size_t first, size_t next) const {
        if (language_.evening.empty()) return false;
        bool evening = false, other = false;
        const auto look = [&](size_t i) {
            const bool tomorrow = In(words_[i].text, language_.otherDay);
            const bool itsEvening = i + 1 < words_.size() && In(words_[i + 1].text, language_.evening);
            evening = evening || In(words_[i].text, language_.evening);
            other = other || (tomorrow && !itsEvening);
        };
        for (size_t i = first, n = 0; i-- > 0 && n < 3 && SameSentence(i); ++n) look(i);
        for (size_t i = next, n = 0; i < words_.size() && n < 3 && SameSentence(i - 1); ++i, ++n) look(i);
        return evening && !other;
    }
    bool SameSentence(size_t i) const {
        const std::string_view gap = text_.substr(words_[i].end, words_[i + 1].begin - words_[i].end);
        return words_[i].text == "kl" || gap.find_first_of(".!?\n\r") == std::string_view::npos;
    }

    std::string_view text_;
    const Language& language_;
    std::vector<Word> words_;
};

} // namespace

std::string WriteClockPhrases(std::string_view text, const std::string& code) {
    const Language* language = FindLanguage(code);
    if (!language) return std::string(text);
    const Reader reader(text, *language);
    std::string result;
    size_t copied = 0;
    for (size_t i = 0; i < reader.Count();) {
        const auto found = reader.FindAt(i);
        if (!found) { ++i; continue; }
        result += text.substr(copied, reader.At(i).begin - copied);
        const bool unspaced = language->table->script == Script::Unspaced;
        if (unspaced && !result.empty() && result.back() != ' ') result += ' ';
        result += found->text;
        copied = reader.At(found->next - 1).end;
        if (unspaced && copied < text.size() && text[copied] != ' ') result += ' ';
        i = found->next;
    }
    result += text.substr(copied);
    return result;
}

} // namespace UltraAI::Marian
