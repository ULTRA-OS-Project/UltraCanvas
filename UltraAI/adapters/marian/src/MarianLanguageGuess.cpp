// UltraAI/adapters/marian/src/MarianLanguageGuess.cpp
// Version: 0.1.0
// Last Modified: 2026-12-26
// Author: UltraAI Module

#include "MarianLanguageGuess.h"

#include "MarianLanguageProfiles.h"
#include "MarianMessageText.h"
#include "MarianUnicode.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <set>
#include <unordered_map>
#include <unordered_set>

namespace UltraAI::Marian {

namespace {

// Three things are added up for a language: how frequent the message's
// triples of letters are in it, its everyday words, and letters it does not
// have. The figures were tried on some 340 chat messages; the checks in
// UltraAI/tests/test_marian_adapter.cpp are other ones.
constexpr double kUnknownTriple = -10.0;
constexpr double kEverydayWord = 5.0;
constexpr double kForeignLetter = -6.0;
constexpr double kSpanishMarks = 5.0;       // a question mark or exclamation mark turned over
// How far the first has to be ahead of the second to be sure.
constexpr double kSure = 2.0;
constexpr double kSureOfTheOthers = 4.0;    // of the same writer's other messages
constexpr double kNotAgainst = 6.0;         // how far behind their language may be in this one

struct EverydayLanguage {
    const char* language;
    const char* letters;        // those beyond a to z that it is written with
    const char* words;          // what a chat is full of, as it is typed there
};

constexpr EverydayLanguage kEveryday[] = {
    {"de", "äöüß",
     "abend aber alles am an arbeit auch auf aus bald bei bescheid bin bis bist bitte da danke "
     "das dass dem den der dich die dir doch dort du eben ein eine einem einen einer er es essen "
     "etwas euch frohe für geburtstag geht gehts genau gerade gestern glaube gleich glückwunsch "
     "gut gute guten hab habe haben hallo halt hast hat haus heute hi hier ich ihr im immer ins "
     "ist ja jemand jetzt kann kannst kein keine klar komm kommst kommt leider lieb liebe mach "
     "machst macht mal mehr mich mir mit moin morgen muss musst nach nachher natürlich nee nein "
     "nicht nichts nie noch nur oder schon schön schöne sehr servus sie sind soll sollen sorry "
     "später super toll tschüss tut um und uns viel vielleicht von vor wann war warst warum was "
     "weihnachten weil weiß wenn wer werde wie wieder wieso will willst wir wird wo wochenende "
     "zeit zu zum zur über"},
    {"en", "",
     "a about after again all already also always am an and anything are at back be because been "
     "before birthday but bye can can't christmas come coming could course did didn't do does doesn't "
     "don't everyone everything for from get go going good got great had happy has have he hello "
     "her here hey hi him his home how i i'll i'm i've idea if in is it it's just know later let's "
     "love maybe me more morning much my need never nice night no nope not now of oh okay on or "
     "our out please really see she should so some someone something soon sorry still stuck sure "
     "thank thanks that that's the their them there there's these they think this those time to "
     "today tomorrow tonight too up us very want was we weekend well were what what's when where "
     "who why will with work would yeah yep yes yesterday you you're your"},
    {"es", "áéíñóúü",
     "a adiós ahora ahí al algo alguien allí aquí ayer bien buen buenas bueno buenos casa casi "
     "claro como con creo cuando cumpleaños cuándo cómo de del desde después donde dónde el ella "
     "ellas ellos en era eres es eso esta estamos este esto estoy está están estás favor feliz "
     "fin fue gracias guapa guapo ha hacer haces hago han has hasta hay he hemos hola hoy idea "
     "ir jaja la las llama llego llámame lo los luego mal mamá mañana me menos mi mucha mucho muy "
     "más nada nadie ni no noche nos nosotros nunca o os papá para perdona perdón pero por porque "
     "pronto puede puedes puedo que quien quiere quieres quiero quizás quién qué se semana si siempre "
     "siento sin sobre somos son soy su sé sí tal también te tengo tiempo tiene tienes todo todos "
     "trabajo tu tío tú un una unas unos va vale vamos vas vez voy y ya yo él"},
    {"fr", "àâæçèéêëîïôœùûüÿ",
     "a ai aime allez anniversaire as au aujourd'hui aussi aux avec avez avons beaucoup bien bientôt "
     "bon bonjour bonne bonsoir c'est ce cela cette chez chose comment coucou d'accord dans de "
     "demain des dois doit du déjà désolé désolée elle elles en encore es est et faire fais fait "
     "hier ici il ils j'ai j'suis jamais je joyeux la le les leur lui là ma maintenant mais maison "
     "mal maman marche mdr me merci mes moi moins mon ne non nous on ont ou ouais oui où papa parce "
     "pardon pas pense personne peut peut-être peux plaît plus pour pourquoi ptdr qu'est-ce quand "
     "que quelqu'un quelque qui quoi rien sa sais salut sans se semaine ses soir sommes son sont "
     "sous stp suis sur sûr t'as ta te temps tes toi ton toujours tous tout toute travail trop "
     "très tu un une va vais vas veut veux vous week-end y à ça était êtes"},
    {"pt", "áâãàçéêíóôõúü",
     "a acho agora ainda algo alguém ali amanhã aniversário ao aqui as até aí beleza bem boa bom "
     "cara casa cedo claro com como da das de depois desculpa desculpe desde dia do dos e ela elas "
     "ele eles em então era esta estamos este estou está estás estão eu favor fazer faço feliz "
     "fim foi gente hoje há ir isso isto jantar já liga logo mais mal mas me menos meu minha muita "
     "muito mãe na nada nas ninguém no noite nos nunca não né nós o obrigada obrigado oi olá onde "
     "ontem os ou pai para pode podes por porque porquê posso pra pro quando que quem quer queres "
     "quero quê se sei sem semana sempre seu sim sinto sobre somos sou sua são talvez também tchau "
     "te tem temos tempo tenho tens teu todos trabalho tu tua tudo tá têm tô um uma umas uns vai "
     "vais valeu vamos você vocês vou à é és"},
    {"ru", "абвгдеёжзийклмнопрстуфхцчшщъыьэюя",
     "ага без больше будем будет будешь буду был была были было быть в вам вас ваш вечером во вот "
     "время все всегда всего всё вчера вы выходных где да давай день для до доброе дом дома думаю "
     "его ей ему если есть еще ещё её за завтра зачем здесь здравствуйте знаю и из извини извините "
     "или им их к как ко когда конечно кто кто-то куда ладно люблю мало мама меньше меня мне много "
     "могу может можешь можно мой моя моё мы на наверное над надо нам нас наш не нельзя нет ни "
     "никогда никто ничего но ночи ну нужно о об он она они оно опять от откуда очень папа плохо "
     "по под пожалуйста позвони пока потом почему при привет про прости просто работа рождения "
     "с сегодня сейчас скоро снова со спасибо та также там твой твоя те тебе тебя то тоже только "
     "тот тут ты у увидимся уже утро утром хорошо хочет хочешь хочу что что-то чтобы эта эти это "
     "этот я"},
    {"it", "àèéìíîòóù",
     "abbiamo adesso al alla allora anche ancora andiamo bene buon buona buonasera buongiorno c'è "
     "casa certo che chi ci ciao come compleanno con credo da dal dei del della delle di dispiace "
     "domani dopo dove e era faccio fai fare fine fino forse già gli grazie ha hai hanno ho i ieri "
     "il in io la lavoro le lei lo loro lui là ma mai male mamma meno mi mia mio molta molto nel "
     "nella nessuno niente no noi non notte o oggi ora papà penso per perché più posso prego presto "
     "puoi può qua qualcosa qualcuno quando quello questa questo qui scusa scusami sei sempre senza "
     "sera settimana si siamo siete so sono su sua sul suo sì tempo ti tu tua tuo tutti tutto un "
     "una uno va vado vai vi voglio voi vuoi vuole è"},
    {"nl", "áéèëïíóöüĳ",
     "al alles alsjeblieft altijd avond bedankt ben bent bij daar dag dank dat de denk deze die "
     "dit doe doei doen doet een en er even ga gaan gaat geen gefeliciteerd gisteren goed goede "
     "haar hallo heb hebben hebt heeft heel hem het hier hij hoe hoi huis iemand iets ik in is "
     "ja je jij jou jouw jullie kan kun kunt later lekker leuk maar mama me meer met mij mijn minder "
     "misschien moet morgen na naar natuurlijk nee niet niets nog nooit nu of omdat onder ons ook "
     "op over papa snel sorry straks tijd toch tot uit van vandaag veel verjaardag voor waar waarom "
     "wanneer want waren was wat we weekend weet wel werk wie wij wil wilt zal ze zij zijn zonder "
     "zou"},
    {"pl", "ąćęłńóśźż",
     "ale bardzo bo był była chcesz chcę ci ciebie cię co coś czas cześć dla dlaczego do dobra "
     "dobry dobrze dom dużo dzisiaj dzięki dziękuję dziś gdzie hej i idziesz idę ja jak jej jest "
     "jestem jesteś jeszcze jutro już kiedy kto ktoś lub ma mam mama mamy masz mi mnie mogę moja "
     "może możesz mu my mój na nas nic nie nigdy nikt o od on ona oni pa po praca proszę przepraszam "
     "przez później się sorry są ta tak tam tata ten teraz też to tu tutaj twój ty u urodziny w "
     "was wczoraj we weekend wieczorem więcej wszystko wy z za zaraz zawsze ze żeby"},
    {"sv", "åäöé",
     "aldrig allt alltid att av bra de den det detta dig din du där efter eller en ett fin från "
     "för förlåt går gör hade han har hej hejdå hem henne hon honom hur här i idag igår ikväll "
     "imorgon inget inte ja jag jobb jättebra kan kanske kommer med men mer mig min mycket måste "
     "nej ni nu när någon något och också okej om oss på redan senare ska snart som så tack tid "
     "till under utan vad var varför vem vi vill är"},
    {"nb", "æøåéòôó",
     "aldri allerede alltid alt at av beklager bra dag de deg den der dere det dette din du eller "
     "en er et etter fint for fra gjør går ha hadde ham han har hei henne her hjem hun hva hvem "
     "hvor hvordan hvorfor ikke ingenting ja jeg jobb kan kanskje kommer kveld litt med meg men "
     "mer min morgen mye må nei noe noen nå når og også om oss på senere skal snart som så takk "
     "tid til under unnskyld uten var vi vil"},
    {"da", "æøåé",
     "af aften aldrig allerede alt altid arbejde at dag de den der det dette dig din du efter eller "
     "en er et farvel fint for fra godt går gør ham han har havde hej hende her hjem hun hvad hvem "
     "hvor hvordan hvorfor hvornår i ikke intet ja jeg kan kommer lige med meget men mere mig min "
     "morgen må måske nej nogen noget nu og også om os på senere skal snart som så tak tid til "
     "uden under undskyld var vi vil"},
    {"cs", "áčďéěíňóřšťúůýž",
     "a aby ahoj ale ano byl byla chceš chci co dnes do dobrá dobrý dobře díky děkuji děkuju dům "
     "hned jak jdeš jdu je ještě jo jsem jsi jsou já jí kde kdo kdy mi moc moje možná mu my má "
     "mám máme máš mě můj může můžeš můžu na ne nebo nic nikdo nikdy nás něco někdo o od on ona "
     "oni po později pro promiň prosím protože proč práce se si ta tady taky tam ten teď ti to "
     "tvůj ty tě u už v ve velmi večer vy vás víc včera všechno vždy z za ze zítra čas čau"},
    {"ro", "ăâîșțşţ",
     "acasă acolo acum ai aici am are asta astăzi avem azi bine buna bună casă ce ceva cine cineva "
     "cu cum curând când că da dar de deja despre din după e ea ei el ele era este eu ești foarte "
     "fără iartă ieri la mai mea mereu merg mergi mersi meu mult mulțumesc mâine mă ne niciodată "
     "nimeni nimic noi nu o pa pe pentru poate pot poți puțin până rog salut sau scuze se seara "
     "sunt suntem să ta te timp toate tot tu târziu tău un unde voi vreau vrei vă îmi în încă îți "
     "și"},
    {"ca", "àçèéíïòóúü",
     "a adéu ahir això al alguna algú allà amb anem aquest aquesta aquí ara aviat avui bon bona "
     "bé casa com de del dels demà des després doncs el ell ella ells els em en ens era es estic "
     "està estàs et ets faig feina fer fins gràcies ha han has he hem hola i ja jo la les mai menys "
     "meu meva molt molta més ningú nit no nosaltres o on per perdó perquè però plau pot pots potser "
     "puc quan que qui què res sempre sense sento sobre soc som sí sóc són també temps tens teu "
     "teva tinc tot tots tu té un una us va vaig vas vespre vols vull és"},
    {"tr", "âçğıîöşüû",
     "akşam ama artık asla az bana belki ben beni benim bir biz bu bugün burada da daha de değil "
     "dün ev evet gibi güzel hayır hemen her hiç ile iyi için iş kadar kim kötü lütfen merhaba "
     "mi mu mı nasıl ne neden nerede niye o onlar orada sana sağol selam sen seni senin siz sonra "
     "tabii tamam teşekkür teşekkürler var ve veya yarın yok zaman çok çünkü özür şey şimdi şu"},
    {"fi", "äöåšž",
     "aika aina anteeksi ehkä ei eilen emme en enemmän et että haluan he hei huomenna hyvin hyvä "
     "hyvää hän illalla ilman ja jo joku joo jos jotain kaikki kanssa kiitos kiitti koska koskaan "
     "koti kotiin kuka kun kyllä me mennään miksi milloin minulla minun minä missä miten mitä moi "
     "moikka mun mutta myöhemmin myös mä niin nyt ole olen olet oli on ovat paljon pian se siellä "
     "sinulla sinun sinä sun sä tai te tämä tänään täällä töissä vielä voi voin voit"},
    {"hu", "áéíóöőúüű",
     "a akarok az azt bocs bocsánat de egy engem este ez ezt ha haza hogy hogyan hol holnap idő "
     "igen is itt jó kell ki kérlek később köszi köszönöm lesz ma meg megyek mert mi mikor minden "
     "mindig mindjárt mit miért most munka már még mész nagyon neked nekem nem ott otthon persze "
     "semmi senki soha sok szia sziasztok talán te tegnap ti tudok tudsz téged több vagy vagyok "
     "valaki valami van volt én és ő ők"},
    {"id", "é",
     "ada adalah aja akan aku anda apa atau bagaimana baik banyak belum besok bisa bukan dan dari "
     "dengan di dia dong gak gimana gue hai halo hari harus ini itu juga kami kamu kapan karena "
     "kasih ke kemarin kenapa kerja kita lagi lebih lo maaf makasih malam mana masih mau mereka "
     "mungkin nanti nggak pada pergi pernah rumah sana sangat saya sekarang selalu selamat semua "
     "seseorang sesuatu siapa sini sudah tak tanpa tapi terima tidak tolong udah untuk waktu ya "
     "yang"},
    {"uk", "абвгґдеєжзиіїйклмнопрстуфхцчшщьюя",
     "або але багато без був бувай буде будеш буду будь була були було більше в вам вас ввечері "
     "вже ви вибач вона вони все всі вчора від він давай де для до добре дуже думаю дякую дім з "
     "за завжди завтра зараз звичайно знаю знову й його йому коли куди ласка люблю мабуть мало "
     "мене мені ми може можеш можна можу моя мій на нам нас не ні ніколи ніхто нічого погано потрібно "
     "потім привіт про просто робота скоро сьогодні та так також там твій тебе ти тобі треба тут "
     "тільки у хочеш хочу хто це цей ця час чому ще що щоб я як якщо є і із їй їх її"},
    {"bg", "абвгдежзийклмнопрстуфхцчшщъьюя",
     "аз без беше би благодаря бях в вас вече ви вие винаги вкъщи време всичко вчера във ги го "
     "да днес до добре добро добър довечера дом е за защо защото здравей здрасти и извинявай или "
     "им има имам имаш искам искаш й как какво кога кой къде ли лошо малко ме мен мене мерси ми "
     "много мога може можеш мой моля моя му на нас не него нещо нея ни ние никога никой нищо но "
     "някой няма нямам от отивам още по повече после преди при работа разбира с са се сега си скоро "
     "след сме сте съжалявам съм със тази там твой те теб тези ти то това този той трябва тук тя "
     "тях утре чао че ще я"},
    {"sr", "абвгдђежзијклљмнњопрстћуфхцчџш",
     "али без била био вас веома вечерас већ ви више време га где да данас до добар добро жао желим "
     "за зато зашто здраво и идем идеш извини или има имам имаш кад када како касније ко код кућа "
     "кући лоше мало ме мене мени ми много могу можда може можеш молим мој моја му на наравно нас "
     "не неко нема немам нешто никад нико ништа ова овај овде ово од он она они по посао после "
     "пре са сада сам све се си смо сте су сутра тамо твој те тебе теби ти то треба ту у увек ускоро "
     "хвала хоћу шта ја је још јој јуче њега ћао ће ћеш ћу"},
};

// Small letters, for the scripts the languages above are written in.
char32_t Lowered(char32_t c) {
    if (c < 0x80) return c >= 'A' && c <= 'Z' ? c + 32 : c;
    if (c >= 0xC0 && c <= 0xDE && c != 0xD7) return c + 32;
    if (c == 0x130) return 'i';
    if (c == 0x178) return 0xFF;
    if ((c >= 0x139 && c <= 0x148) || (c >= 0x179 && c <= 0x17E)) return c % 2 == 1 ? c + 1 : c;
    if ((c >= 0x100 && c <= 0x177) || (c >= 0x218 && c <= 0x21B) || c == 0x490) return c % 2 == 0 ? c + 1 : c;
    if (c >= 0x410 && c <= 0x42F) return c + 32;
    if (c >= 0x400 && c <= 0x40F) return c + 80;
    return c;
}

bool IsKnownLetter(char32_t c) {
    return (c >= 'a' && c <= 'z') || (c >= 0xDF && c <= 0x24F && c != 0xF7) || (c >= 0x430 && c <= 0x52F);
}

// A letter of a script none of the languages is written in: Greek, Arabic,
// Chinese. Punctuation, arrows and emoji lie between.
bool IsOtherScript(char32_t c) {
    return (c >= 0x370 && c <= 0x3FF) || (c >= 0x530 && c <= 0x1DFF) || (c >= 0x3040 && c <= 0xD7FF) ||
           (c >= 0xFB50 && c <= 0xFDFF) || (c >= 0x20000 && c <= 0x3FFFF);
}

using Word = std::u32string;

Word FromUtf8(std::string_view text) {
    Word letters;
    for (size_t at = 0, used = 0; at < text.size(); at += used) letters += DecodeUtf8(text, at, used);
    return letters;
}

// "haha", "kkkkk", "jajaja" are laughter in many languages.
bool IsLaughter(const Word& word) {
    if (word == U"lol" || word == U"xd") return true;
    return word.size() >= 4 && std::set<char32_t>(word.begin(), word.end()).size() <= 2;
}

struct Message {
    std::vector<Word> words;            // in small letters, an apostrophe being part of its word
    bool spanishMarks = false;
};

Message WordsOf(std::string_view text) {
    Message message;
    size_t otherScript = 0, letters = 0;
    for (const MessagePart& part : SplitProtected(text)) {
        if (!part.translate) continue;
        Word word;
        const auto finish = [&]() {
            if (!word.empty() && !IsLaughter(word)) message.words.push_back(word);
            word.clear();
        };
        for (size_t at = 0, used = 0; at < part.text.size(); at += used) {
            char32_t c = Lowered(DecodeUtf8(part.text, at, used));
            if (c >= 0x300 && c <= 0x36F) continue;         // an accent on its own
            if (c == 0x2019) c = '\'';
            if (IsKnownLetter(c)) {
                word += c;
                ++letters;
            } else if (c == '\'' && !word.empty() && word.back() != '\'') {
                word += c;
            } else {
                finish();
                if (IsOtherScript(c)) ++otherScript;
                if (c == 0xBF || c == 0xA1) message.spanishMarks = true;
            }
        }
        finish();
    }
    if (otherScript > letters) message.words.clear();
    return message;
}

// Three letters in one number: none is above U+052F.
uint64_t Triple(char32_t a, char32_t b, char32_t c) {
    return (static_cast<uint64_t>(a) << 42) | (static_cast<uint64_t>(b) << 21) | static_cast<uint64_t>(c);
}

template <typename Fn>
void ForEachTriple(const Word& word, Fn&& fn) {
    const Word padded = U' ' + word + U' ';
    for (size_t i = 0; i + 3 <= padded.size(); ++i) fn(Triple(padded[i], padded[i + 1], padded[i + 2]));
}

struct Language {
    std::string code;
    std::unordered_map<uint64_t, double> triples;
    std::unordered_set<std::u32string> words;
    std::unordered_set<char32_t> letters;

    // `rank` 0 is the most frequent triple.
    void AddTriple(uint64_t triple, size_t rank) {
        triples.emplace(triple, std::max(kUnknownTriple, -2.2 - std::log(static_cast<double>(rank) + 9.0)));
    }
};

std::vector<Language> ReadLanguages() {
    std::vector<Language> languages;
    for (const EverydayLanguage& everyday : kEveryday) {
        Language language;
        language.code = everyday.language;
        for (const char32_t c : FromUtf8(everyday.letters)) language.letters.insert(c);
        std::vector<Word> words;
        Word word;
        for (const char32_t c : FromUtf8(everyday.words) + U' ') {
            if (c != U' ') {
                word += c;
                continue;
            }
            words.push_back(word);
            language.words.insert(word);
            word.clear();
        }

        const auto profile = std::find_if(std::begin(kLanguageProfiles), std::end(kLanguageProfiles),
                                          [&](const LanguageProfile& p) { return language.code == p.language; });
        size_t rank = 0;
        if (profile != std::end(kLanguageProfiles)) {
            const Word triples = FromUtf8(profile->triples);
            for (size_t i = 0; i + 3 <= triples.size(); i += 4)
                language.AddTriple(Triple(triples[i], triples[i + 1], triples[i + 2]), rank++);
        } else {
            // No translations to count in: the everyday words' own triples.
            std::vector<std::pair<uint64_t, int>> counts;
            for (const Word& w : words) {
                ForEachTriple(w, [&](uint64_t triple) {
                    const auto known = std::find_if(counts.begin(), counts.end(),
                                                    [&](const auto& count) { return count.first == triple; });
                    if (known == counts.end()) counts.emplace_back(triple, 1);
                    else ++known->second;
                });
            }
            std::stable_sort(counts.begin(), counts.end(),
                             [](const auto& a, const auto& b) { return a.second > b.second; });
            for (const auto& count : counts) language.AddTriple(count.first, rank++);
        }
        languages.push_back(std::move(language));
    }
    return languages;
}

const std::vector<Language>& Languages() {
    static const std::vector<Language> languages = ReadLanguages();
    return languages;
}

// The first of them when it is far enough ahead.
std::string Clearly(const std::vector<LanguageScore>& scores, double ahead) {
    if (scores.size() < 2 || scores[0].score - scores[1].score < ahead) return {};
    return scores[0].language;
}

} // namespace

std::vector<LanguageScore> ScoreLanguages(std::string_view text) {
    const Message message = WordsOf(text);
    std::vector<LanguageScore> scores;
    if (message.words.empty()) return scores;
    for (const Language& language : Languages()) {
        double score = message.spanishMarks && language.code == "es" ? kSpanishMarks : 0.0;
        for (const Word& word : message.words) {
            ForEachTriple(word, [&](uint64_t triple) {
                const auto known = language.triples.find(triple);
                score += known == language.triples.end() ? kUnknownTriple : known->second;
            });
            if (language.words.count(word)) score += kEverydayWord;
            for (size_t i = 0; i < word.size(); ++i) {
                if (word[i] < 0x80) continue;
                // Bulgarian has the soft sign too, but only before an o.
                const bool strange = word[i] == U'\u044C' && language.code == "bg" &&
                                     (i + 1 == word.size() || word[i + 1] != U'\u043E');
                if (strange || !language.letters.count(word[i])) score += kForeignLetter;
            }
        }
        scores.push_back({language.code, score});
    }
    std::stable_sort(scores.begin(), scores.end(),
                     [](const LanguageScore& a, const LanguageScore& b) { return a.score > b.score; });
    return scores;
}

std::string GuessLanguage(std::string_view text, const std::vector<std::string>& sameWriter) {
    const std::vector<LanguageScore> scores = ScoreLanguages(text);
    if (scores.empty()) return {};
    const std::string alone = Clearly(scores, kSure);
    if (!alone.empty() || sameWriter.empty()) return alone;

    std::string others;
    for (const std::string& message : sameWriter) others += message + "\n";
    const std::string language = Clearly(ScoreLanguages(others), kSureOfTheOthers);
    const auto here = std::find_if(scores.begin(), scores.end(),
                                   [&](const LanguageScore& s) { return s.language == language; });
    return here != scores.end() && scores[0].score - here->score <= kNotAgainst ? language : std::string();
}

} // namespace UltraAI::Marian
