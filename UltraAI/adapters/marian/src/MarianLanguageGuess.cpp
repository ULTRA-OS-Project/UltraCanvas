// UltraAI/adapters/marian/src/MarianLanguageGuess.cpp
// Version: 0.3.0 - Japanese and Chinese, by their characters
// Version: 0.2.0 - 41 languages; the writer's other messages count unless this one speaks against them
// Version: 0.1.0
// Last Modified: 2026-12-31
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
constexpr double kEverydayWord = 7.0;
constexpr double kForeignLetter = -6.0;
constexpr double kNeighbour = -4.0;         // a language without a model: rarer in a chat than one with
// Japanese and Chinese, by the character: neither has kana, but for a の that
// is in fashion in Chinese; one the language does not write with; a text with
// no kana at all; and simplified Chinese where nothing says which it is.
constexpr double kKanaInChinese = -8.0;
constexpr double kNoInChinese = -2.0;
constexpr double kForeignHan = -5.0;
constexpr double kJapaneseWithoutKana = -4.0;
constexpr double kJapaneseAnswer = 6.0;
constexpr double kSimplified = 2.5;
constexpr double kSpanishMarks = 5.0;       // a question mark or exclamation mark turned over
// How far the first has to be ahead of the second to be sure.
constexpr double kSure = 2.0;
constexpr double kSureOfOneWord = 6.0;      // "Tak" is Polish, Danish and Indonesian
constexpr double kSureOfTheOthers = 4.0;    // of the same writer's other messages
constexpr double kNotAgainst = 8.0;         // how far behind their language may be in this one

struct EverydayLanguage {
    const char* language;
    const char* letters;        // those beyond a to z that it is written with
    const char* words;          // what a chat is full of, as it is typed there
    char32_t first = 1, last = 0;       // and every letter from this one to that one
    bool neighbour = false;             // without a model; here so that it is not taken for another
};

constexpr EverydayLanguage kEveryday[] = {
    {"de", "äöüß",
     "abend abendessen aber alles am an anrufen arbeit arzt auch auf aus auto bahn bald bei bescheid "
     "bier bin bis bist bitte brauche brauchst bring bringen bringst brot bus da daheim danke das "
     "dass dem den denke der dich die dienstag dir doch donnerstag dort du eben ein eine einem einen "
     "einer einfach eingeschlafen er es essen etwas euch euer fertig film foto fotos freitag freue "
     "freund freundin freut frohe frühstück frühstücken für geburtstag gefallen gefunden geht gehts "
     "geil geld gemacht genau gerade geschlafen gestern getan glaube gleich glücklich glückwunsch "
     "gut gute guten hab habe haben hallo halt handy hast hat haus heute hi hier ich ihr im immer "
     "ins ist ja jahr jemand jetzt kaffee kann kannst kauf kaufen kaufst kein keine kind kinder kino "
     "klar komm kommst kommt krank krass laden leider lieb liebe liebling läuft mach machst macht "
     "mal mehr mich milch minuten mir mit mitbringen mittag mittagessen mittwoch moin montag morgen "
     "muss musst mutter möchte möchtest müde nach nachher nachricht nacht natürlich nee nein nicht "
     "nichts nie noch nur oder ohne passt problem regen regnet ruf rufe samstag schatz schlafe "
     "schlafen schon schule schön schöne sehe sehen sehr servus sie siehst sind soll sollen sonntag "
     "sorry spät später steckst stimmt stunden super tage tee toll traurig treffen trinken tschüss "
     "tut um und uns unterwegs vater vergessen vergiss verloren verpasst viel vielleicht von vor "
     "wann war warst warte warten wartest warum was weihnachten weil weiß weißt welche welcher wenn "
     "wer werde wetter wie wieder wieso wieviel will willst wir wird wissen wo woche wochenende wohl "
     "wollen zeit zu zug zum zur zusammen über"},
    {"en", "",
     "a about after again all already also always am an and anyone anything are asleep at awesome "
     "back be because been beer before birthday bread breakfast bring bus but buy bye call called "
     "calling can can't car child christmas cinema coffee come coming cool could course days dear "
     "did didn't dinner do doctor does doesn't doing don't done drink eat eating evening everyone "
     "everything father fell film food for forget forgot found friday friend friends from get glad "
     "go going gonna good got gotta great had happy has have he hello her here hey hi him his home "
     "honey hours how hungry i i'll i'm i've idea if in into is it it's just kids knew know late "
     "later leave leaving left let's lost love lunch made make many maybe me meet meeting message "
     "milk minutes missed monday money more morning mother movie movies much my need never nice "
     "night no nope not now of oh okay on or other our out perfect phone photo photos please problem "
     "rain raining ready really running sad saturday school see she shop should sick sleep sleeping "
     "slept so some someone something soon sorry sounds still stuck sunday sure take tea than thank "
     "thanks that that's the their them then there there's these they think this those thursday time "
     "tired to today together tomorrow tonight too took train tuesday up us very wait waiting wanna "
     "want was way we weather wednesday week weekend welcome well were what what's when where which "
     "who why will with without wonderful work worries would yeah year yep yes yesterday you you're "
     "your"},
    {"es", "áéíñóúü",
     "a adiós ahora ahí al algo alguien allí amiga amigo amor antes aquí así autobús ayer año beber "
     "bien buen buenas bueno buenos bus café camino cansada cansado cariño casa casi cena cenar "
     "cerveza cielo cine claro coche colegio comer comida como compra comprar con creo cuando "
     "cumpleaños cuál cuándo cuánto cuántos cómo dale de del desayuno desde después dinero domingo "
     "donde dormida dormido dormir dormí duermo días dónde el ella ellas ellos en encanta encantado "
     "encontré enferma enfermo era eres es escuela eso espera espero esta estamos este esto estoy "
     "está están estás favor feliz fin foto fotos fue genial gracias guapa guapo ha hacer haces hago "
     "han has hasta hay he hecho hemos hola horas hoy idea igual ir jaja jueves juntos la las leche "
     "lista listo llama llamar llamo llego llueve lluvia llámame lo los luego lunes madre mal mamá "
     "martes mañana me mejor menos mensaje mi minutos miércoles mucha mucho muy más médico móvil "
     "nada nadie necesito ni niño niños no noche noches nos nosotros nuestra nuestro nunca o "
     "olvidado olvides os otra otro oye padre pan papá para película peor perdido perdona perdí "
     "perdón perfecto pero por porque problema problemas pronto puede puedes puedo que quedé quien "
     "quiere quieres quiero quisiera quizás quién qué saber sabes se semana si siempre siento sin "
     "sobre sofá solo somos son soy su sábado sé sí sólo tal también tarde tardes te tengo tiempo "
     "tienda tiene tienes todo todos trabajo trae traer traigo tren triste tu té tío tú un una unas "
     "unos va vale vamos vas vaya vemos ven venga vengo venir veo ves vez vienes viernes voy vuestra "
     "vuestro y ya yo él"},
    {"fr", "àâæçèéêëîïôœùûüÿ",
     "a acheter achète ai aime allez ami amie amour an anniversaire année appeler appelle apporte "
     "après argent arrive arrivé as attendre attends au aujourd'hui aussi autre aux avant avec avez "
     "avons beaucoup besoin bien bientôt bises bisous bière boire bon bonjour bonne bonsoir boulot "
     "bus c'est café canapé ce cela cette chez chose chéri chérie ciné cinéma combien comment "
     "content contente coucou crois d'accord dans de demain des dimanche docteur dois doit dormi "
     "dormir dors du déjeuner déjà désolé désolée dîner elle elles en encore endormi endormie enfant "
     "enfants ensemble es est et faire fais fait fatigué fatiguée film génial heure heures heureuse "
     "heureux hier ici il ils j'ai j'suis jamais je jeudi jours joyeux juste la lait le les leur lui "
     "lundi là ma magasin maintenant mais maison mal malade maman manger mangé marche mardi mdr me "
     "merci mercredi mes message midi mieux minutes moi moins mon mère médecin météo ne nickel non "
     "notre nous nuit on ont ou ouais oublie oublié oui où pain papa parce pardon parfait pas pense "
     "perdu personne peut peut-être peux photo photos plaît pleut pluie plus portable pour pourquoi "
     "problème prêt prête ptdr père qu'est-ce quand que quel quelle quelqu'un quelque qui quoi raté "
     "rien route sa sais salut samedi sans savoir se semaine ses seulement soir sommes son sont "
     "souci sous stp suis super sur sûr t'as ta tard te temps tes thé toi tombé ton toujours tous "
     "tout toute train travail triste trop trouvé très tu téléphone un une va vais vas vendredi "
     "venir veut veux viens vient voir vois voit voiture votre voudrais vous vraiment week-end y à "
     "ça école était êtes"},
    {"pt", "áâãàçéêíóôõúü",
     "a abraço acho adormeci agora ainda algo alguém ali almoço amanhã amiga amigo amor aniversário "
     "ano antes ao aqui as assim até autocarro aí beber beijo beijos beleza bem boa bom breve cadê "
     "café caminho cansada cansado cara carro casa cedo celular cerveja chove chovendo chuva chá "
     "cinema claro com comboio comer comida como compra comprar criança crianças da das de depois "
     "desculpa desculpe desde dia dias dinheiro do doente domingo dormi dormindo dormir dos durmo e "
     "ela elas ele eles em encontrei então era escola espera esperando esquece esqueça esqueças esta "
     "estamos este estou está estás estão eu favor fazer faço feito feliz filhos filme fim fiquei "
     "fixe foi foto fotos galera gente hoje horas há ir isso isto jantar juntos já legal leite liga "
     "ligar ligo logo loja mais mal mas me melhor menos mensagem meu minha minutos muita muito mãe "
     "médico na nada nas ninguém no noite nos nossa nosso nunca não né nós o obrigada obrigado oi "
     "olá onde ontem os ou outra outro pai para perdi perdido perfeito pior pode podes por porque "
     "porquê posso pra preciso pro problema problemas pronta pronto pão qual quando quanto quantos "
     "quarta que quem quer queres queria querida querido quero quinta quê sabe saber sabes se "
     "segunda sei sem semana sempre seu sexta sim sinto sobre sofá somos sou sua sábado são só "
     "talvez também tarde tchau te telemóvel tem temos tempo tenho tens terça teu todos trabalho "
     "traz trazer trem triste tu tua tudo tá têm tô um uma umas uns vai vais valeu vamos vejo vem "
     "vemos venho vens ver vir você vocês vossa vou à é és ótima ótimo ônibus"},
    {"ru", "абвгдеёжзийклмнопрстуфхцчшщъыьэюя",
     "автобус ага без болен больна больше брат будем будет будешь буду был была были было быть в вам "
     "вас ваш ваша весь вечер вечера вечером видел вместе во воскресенье вот врач время все всегда "
     "всего встретимся всё вторник вчера вы выходных где год готов готова готово грустно да давай "
     "давайте делаешь день деньги дети диване для дней до доброе дождь дом дома дороге дорогой друг "
     "другой думаешь думаю его едешь еду ей ему если есть еще ещё её ждать жду за забудь забыл "
     "забыла завтра завтрак заснул заснула зачем звонить здесь здравствуйте знает знаешь знаю и идет "
     "иду идёт идёшь из извини извините или им их к как какая какие какой кино классно ко когда "
     "конечно кофе кто кто-то куда купи купить ладно лучше любимая любимый люблю магазин мало мама "
     "мать машина меньше меня милая милый минут мне много могу может можешь можно мой молоко моя моё "
     "мы на наверное над надо нам нас наш нашёл не неделю неделя нельзя нет ни никогда никто ничего "
     "но ночи ночь ну нужно о об обед обеда он она они оно опоздал опоздала опять от отец откуда "
     "отлично очень папа перед пиво пить плохо по погода под подожди подруга поезд поесть пожалуйста "
     "позвони позвонить позвоню поздно пока понедельник потерял потом почему при привет приду "
     "придёшь приеду приехать принеси про проблем проблема проблемы прости просто пятница пятницу "
     "работа работе рад рада ребёнок рождения с сделал сделать сегодня сейчас сестра сколько скоро "
     "снова со сообщение спал спасибо спать сплю среда среду суббота субботу супер счастлив та также "
     "там твой твоя те тебе тебя телефон то тоже только тот тут ты у увидеть увидимся уже ужин уснул "
     "уснула устал устала утра утро утром фильм фото хлеб хлеба хорошо хочет хочешь хочу хуже чай "
     "часа часов четверг что что-то чтобы школа эта эти это этот я"},
    {"it", "àèéìíîòóù",
     "abbiamo addormentata addormentato adesso al alla allora amica amico amore anche ancora andiamo "
     "anno appena arrivata arrivato arrivo aspetta aspettami auguri autobus bambino bella bellissimo "
     "bello bene bere birra brava bravo buon buona buonanotte buonasera buongiorno bus c'è caduto "
     "caffè cara caro casa cellulare cena certo che chi chiamami chiamare chiamo ci ciao cinema "
     "colazione come compleanno comprare comunque con cosa credo da dai dal davvero dei del della "
     "delle detto di dispiace divano domani domenica dopo dormire dormito dormo dottore dove e ecco "
     "era faccio fai fare fatto felice figlio film fine fino forse foto giorni giorno giovedì già "
     "gli grande grazie ha hai hanno ho i ieri il in insieme io la lavoro le lei lo loro lui lunedì "
     "là ma macchina madre magari mai malata malato male mamma mangiare martedì medico meno "
     "mercoledì mese messaggio mi mia minuti mio molta molto negozio nel nella nessuno niente no noi "
     "non notte nuovo o oggi ok ora ore padre papà penso per perché perso pioggia piove più posso "
     "pranzo prego preso presto problema prossima puoi può qua qualcosa qualcuno quando quello "
     "questa questo qui ragazzi sabato scuola scusa scusami sei sempre sento senza sera settimana si "
     "siamo siete so soldi sono sta stai stamattina stanca stanco stanno stanotte stasera sto su sua "
     "subito sul suo sì tanti tardi telefono tempo tesoro ti treno triste trovato tu tua tuo tutti "
     "tutto tè un una uno va vado vai vediamo venerdì vengo vi viene vieni visto voglio voi vuoi "
     "vuole è"},
    {"nl", "áéèëïíóöüĳ",
     "al alles als alsjeblieft altijd auto avond avondeten bedankt bel bellen belt ben bent bericht "
     "bier bij bijna bioscoop blij brood bus daar dag dan dank dat de denk deze die dinsdag dit doe "
     "doei doen doet dokter donderdag drinken dus echt een en er ergens eten even film foto fotos ga "
     "gaan gaat geen gefeliciteerd geld gemist geslapen gevallen gevonden geweest gewoon gezellig "
     "ging gisteren goed goede goedemiddag goedemorgen goedenavond groetjes haar hallo heb hebben "
     "hebt heeft heel hem het hier hij hoe hoi huis iemand iets ik in is ja jaar je jij jou jouw "
     "jullie kan kind kinderen klaar koffie kom komen komt kopen kun kunt laat laten later lekker "
     "leuk leuke liefs lunch maandag maar mag mama me meer melk met mij mijn minder minuten "
     "misschien moe moeder moet moeten mogen mooi mooie morgen na naar nacht natuurlijk nee neem "
     "nemen net niet niets nog nooit nu of omdat onder ons ontbijt ook op over papa prima probleem "
     "regen samen schat school slaap slapen snel sorry sterkte straks succes super tegen telefoon "
     "thee thuis tijd toch toen top tot trein uit uur vader van vanavond vandaag vanmiddag vanmorgen "
     "vannacht veel verdrietig vergeet vergeten verjaardag verloren voor vriend vriendin vrijdag "
     "waar waarom wanneer want waren was wat we week weekend weer weet wel welterusten werk wie wij "
     "wil wilt winkel woensdag zal zaterdag ze zeker zie ziek zien ziet zij zijn zin zondag zonder "
     "zou"},
    {"pl", "ąćęłńóśźż",
     "ale autobus autobusu bardzo bez bo był była byłam byłem będzie będziesz będę cały chcesz chcę "
     "chleb chodź chora chory ci ciebie cię co coś czas cześć czwartek deszcz dla dlaczego dni do "
     "dobra dobranoc dobry dobrze dom domu dużo dzieci dziecko dzień dzisiaj dzięki dziękuję dziś "
     "dzwonić fajnie film gdzie godzina godzinie gotowy hej herbata i idziesz idę iść ja jadę jak "
     "jaka jaki jakie jedzenie jej jest jestem jesteś jestś jeszcze jutro już kanapie kawa kawę "
     "kiedy kina kino kocham kochanie kolacja kolację kto ktoś kup kupić lekarz lub ma mam mama mamy "
     "masz matka mi minut mleko mnie mogę moja może możesz mu my myślę mój na nam nas nic nie "
     "niedziela niedzielę nigdy nikt noc o obiad od ojciec on ona oni pa pada pan pani pieniądze "
     "piwo piątek pić po pociąg poniedziałek praca pracy problem problemu proszę przed przepraszam "
     "przez przyjaciel później późno rano razem robisz robić rok samochód się sklep smutny sobota "
     "sobotę sorry spać spałem spoko sprawy super szczęśliwy szkoła są ta tak tam tata telefon ten "
     "teraz też to tu tutaj twój ty tydzień tylko u uciekł urodziny w wam was wczoraj we weekend "
     "wiadomość widzimy wie wieczorem wieczór wiem wiesz więcej wkrótce wszystko wtorek wy właśnie z "
     "za zadzwonię zadzwoń zapomnij zaraz zasnąłem zasnęłam zawsze zdjęcia zdjęcie ze zgubiłem zjeść "
     "zmęczona zmęczony znalazłem zobaczymy zrobić śniadanie śpię środa środę świetnie żeby"},
    {"sv", "åäöé",
     "affären aldrig allt alltid att av bara barn barnen behöver bil bilder bilen bio blev bli blir "
     "bra bröd buss bussen bättre dagar de den det detta dig din dricka du där efter eller en er era "
     "ett far film fin fina fint foto fredag frukost från födelsedag födelsedagen föll för förlåt "
     "gick gjort glad glöm glömma god godnatt gott grattis gå går gör göra hade han har hej hejdå "
     "hem hemma henne hinner hittade hon honom hos hur här hörs i idag igår ikväll imorgon inga "
     "inget innan inte ja jag jobb jobbet jättebra jättefin kaffe kan kanske klar kom komma kommer "
     "kul kväll köp köpa ledsen lunch läkare lördag mamma mat med meddelande men mer middag mig min "
     "minuter missade mjölk mobil mor morgon mycket måndag måste natt nej ni nu när någon något och "
     "också okej om onsdag oss pappa pengar precis problem på raring redan regn regnar ring ringa "
     "ringer roligt sen senare ses sjuk ska skola skulle snart snälla som somnade sova sover sovit "
     "super så söndag tack tappade te telefon tid till tillsammans timmar tisdag toppen torsdag tror "
     "trött tåg tåget under utan vad var vara varför varit vecka vem vet veta vi vilka vilken vilket "
     "vill väder vän vänner vänta väntar vår våra älskar älskling är äta åka åker år öl"},
    {"nb", "æøåéòôó",
     "akkurat aldri allerede alltid alt at av bare barn barna bedre beklager bil bilder bilen ble "
     "bli blir bra brød bursdag bursdagen buss bussen butikk dag dagen dager de deg den der dere "
     "deres det dette din drikke du eller ellers elsker en er et etter fant far film fint for foto "
     "fra fredag frokost gikk gjerne gjort gjør gjøre glad glem glemme god godt gratulerer greit gå "
     "går gøy ha hadde ham han har hei henne her herlig hjem hjemme hos hun hva hvem hvilke hvilken "
     "hvilket hvor hvordan hvorfor høres igår ikke imorgen ingen ingenting innen ja jeg jobb jobben "
     "kaffe kan kanskje kino kjære kjøp kjøpe klar kom komme kommer kos koselig kveld kvelden lege "
     "lei litt lunsj lørdag mamma mandag mat med meg melding melk men mer middag min minutter mistet "
     "mobil mor morgen mye må natt nei nettopp noe noen nå når og også okei om onsdag opp oss pappa "
     "penger problem på rakk regn regner rekker ring ringe ringer sammen sees selv senere sent ses "
     "skal skole skulle sliten snart sofaen som sov sove sover sovnet spise supert syk så sånn "
     "søndag ta takk tar te telefon tid til timer tirsdag tog toget torsdag trenger tror trøtt uke "
     "under unnskyld ut uten var venn venner vent venter vet vi vil vite vår våre vær være været "
     "vært ålreit år øl"},
    {"da", "æøåé",
     "af aften aftensmad aldrig allerede alt altid arbejde arbejdet at bare barn bedre behøver "
     "besked bil bilen billeder biografen blev blive bliver brød bus bussen butik børn børnene dag "
     "dage dagen de den der det dette dig din drikke du efter eller ellers elsker en er et faldt "
     "fandt far farvel fedt film fint flot for foto fra fredag frokost fødselsdag fødselsdagen gik "
     "gjort glad glem glemme god godnat godt gå går gør gøre ham han har havde hej hende her hjem "
     "hjemme hos hun hvad hvem hvilke hvilken hvilket hvor hvordan hvorfor hvorhenne hvornår hygge "
     "hyggelig hyggeligt høres i igår ikke imorgen inden ingen intet ja jeg jer jeres kaffe kan ked "
     "klar kom komme kommer køb købe lige læge lørdag mad mandag med meget men mere mig min minutter "
     "missede mobil mor morgen morgenmad må måske mælk nat nej nemlig nogen noget nogle nu når og "
     "også okay om onsdag os penge problem på regn regner ring ringe ringer sammen senere sent ses "
     "sjovt skal skat skole skulle snart sofaen som sov sove sover spise super syg så sådan søde "
     "søndag søvn tabte tage tager tak te telefon tid til tillykke timer tirsdag tog toget torsdag "
     "tror træt uden uge under undskyld var ved vejr vejret ven venner vent venter vi vide vil vores "
     "være været år øl"},
    {"cs", "áčďéěíňóřšťúůýž",
     "a aby ahoj ale ano auto autobus bez brzy bude budeš budu byl byla celý chceš chci chleba co "
     "den dnes dneska dní do dobrou dobrá dobrý dobře doktor doma domů déšť díky dítě děkuji děkuju "
     "dělám děláš děti dům fakt film fotka fotky gauči hezké hezký hned hodin hodina hotovo jak jaká "
     "jaké jaký jasně jdeš jdu je jedu jen ještě jo jsem jsi jsou já jí jídlo jít kamarád kde kdo "
     "kdy když kina kino kolik koupit krásné krásný kup káva kávu lásko lékař matka mi miluji miluju "
     "minut mléko mobil moc moje možná mu my myslím má mám máme máš mě můj může můžeš můžu na "
     "narozeninám našel ne nebo neděle neděli nejlepší nejsem nemocná nemocný není nevím než nic "
     "nikdo nikdy noc nás něco někdo o obchod oběd obědě od odpoledne on ona oni otec pan paní "
     "peníze pivo po pondělí pozdě později počkej pro problém promiň prosím proto protože proč práce "
     "práci prší pátek pít před přijdu přijedu přijď přítel rok ráno se sejdeme si smutný snídaně "
     "sobota sobotu spal spolu spát spím středa středu super ta tady taky tam telefon ten teď ti to "
     "tvůj ty týden tě u udělat ujel unavená unavený usnul usnula uvidíme už v ve velmi večer večeře "
     "večeři vlak volat vy vás ví víc vím víš včera všechno vůbec vždy z za zapomeň zavolej zavolám "
     "ze zpráva ztratil zítra úterý čaj čas čau čekám čtvrtek škola šťastný"},
    {"ro", "ăâîșțşţ",
     "a acasă acolo acum adormit ai aici ajung ajungi ajuns am an are asta astăzi autobuz autobuzul "
     "avem azi aș așteaptă aștept ați bani beau bere bine bolnav bolnavă bravo bucur bun buna bună "
     "cafea canapea care casă ce ceai ceva cine cinema cineva cină copii copiii copil cred cu cum "
     "cumpăr cumpăra cumpără curând când cât câte că căzut da dar de deja desigur despre dimineața "
     "dimineață din diseară doar doctor dorm dormi dormit draga dragă duminică după e ea ei el ele "
     "era este eu ești fac face faci fericit fericită film filmul foarte fost foto frumos fără gata "
     "găsit iartă ieri iubesc iubita iubitule joi la lapte luni magazin mai mamă marți mașina mașină "
     "mea medic mereu merg mergem mergi mersi mesaj meu miercuri minute mult mulțumesc muncă mâine "
     "mânca mâncare mă mănânc ne nicio niciodată nimeni nimic noapte noi nu o obosit obosită ora ore "
     "pa pe pentru perfect pierdut plec pleci ploaie plouă poate pot poze poză poți prieten prietenă "
     "problemă prânz putea puțin pâine până rog salut sau scuze se seara seară serviciu sigur sun "
     "sunt suntem sună super sâmbătă să săptămâna săptămână ta tată te telefon timp toate tot "
     "trebuie tren trenul trist tu târziu tău uit uita un unde vedem veni venim vezi vii vin vine "
     "vineri voi vrea vreau vrei vreme vremea vă văd zile îmi împreună în înainte încă îți școală și "
     "știe știi știu"},
    {"ca", "àçèéíïòóúü",
     "a abans adormida adormit adéu ahir això al alguna algú allà amb amic amiga anar anem "
     "aniversari any aquest aquesta aquí ara arriba arribat arribo autobús aviat avui beure bon bona "
     "bonic bonica botiga bus bé cafè caigut cal cansada cansat cap casa cervesa cinema com compra "
     "comprar cotxe crec d'acord de del dels demà des després dies dijous dilluns dimarts dimecres "
     "dinar diners dissabte diumenge divendres doncs dormir dormit dormo el ell ella ells els em en "
     "ens era es escola esmorzar espera espero estic estimada estimo està estàs et ets fa faig fas "
     "feina felicitats feliç fer fins foto fotos gaire genial gens gràcies guai ha han has hauria he "
     "hem hola hora hores i ja jo junts l'any la les llest llet m'agrada m'he maca maco mai malalt "
     "malalta mare marxo massa matins matí menjar menys metge meu meva millor minuts missatge molt "
     "molta més mòbil nen nenes nens ningú nit no només nosaltres nostra nostre o oblidat oblidis on "
     "pa pare pel·lícula per perdut perdó perquè però plau plou pluja podem podeu pot pots potser "
     "problema puc pugui qualsevol quan quant quants que qui quina quins què res sap saps sempre "
     "sense sento setmana sobre soc sofà som sopar sopem surto sí sóc són t'estimo t'has t'he també "
     "tard tarda te temps tens teu teva tinc tot tothom tots tren trist trobat truca trucar truco tu "
     "té un una us va vaig vas ve veiem venir vens vespre veure vinc vindre voldria vols vostra "
     "vostre vull és"},
    {"tr", "âçğıîöşüû",
     "abi abla akşam akşamlar al almak alır ama anne ara araba aramak arar ararım arkadaş arkadaşım "
     "artık asla az aşkım baba bana bekle bekliyorum belki ben beni benim bile biliyor biliyorum "
     "bilmiyorum bir bira biraz birlikte biz bu bugün buldum burada bütün canım cuma cumartesi da "
     "daha dakika de değil doktor doğum dükkan dün düştüm ekmek ev evde evet film fotoğraf gece "
     "geceler gel geldim geldin gelir geliyor geliyorsun geliyorum geç gibi gidelim gidiyor "
     "gidiyorum git görüşelim görüşürüz gün günaydın güzel hafta hangi harika hasta hastayım hava "
     "hayır hazır hemen her hiç ile ister istiyorum iyi için içmek iş işte kadar kahvaltı kahve "
     "kaldım kaldın kanepede kaybettim kaç kaçırdım kim kutlu kötü lazım lütfen market merhaba mesaj "
     "mi misin mu musun mutlu mı mısın nasıl ne neden nerede niye o okul olacak oldu olsun olur "
     "onlar orada otobüs otobüsü para pazar pazartesi perşembe saat sabah sadece salı sana sağol "
     "selam sen seni senin seviyorum sinema sinemaya siz sonra sorun süper süt tabii tamam telefon "
     "teşekkür teşekkürler tren unut unutma uyudum uyumak uyuyorum var ve veya yakında yapmak yaptım "
     "yapıyorsun yarın yağmur yemek yemeği yemeğinden yok yorgun yorgunum yıl zaman çarşamba çay "
     "çocuk çocuklar çok çünkü önce özür öğle üzgün şey şimdi şu"},
    {"fi", "äöåšž",
     "aamiainen aamu aamulla aika aina anteeksi auto autolla bussi bussin bussista ehdin ehkä ei "
     "eilen elokuva elokuviin emme en enemmän ennen et että haluan haluat haluatko he hei hieno "
     "hienoa hukkasin huomenna huomenta hyvin hyvä hyvää hän illalla illallinen ilman ilta iltaa isä "
     "ja jo joku joo jos jotain juna junan juoda juuri kaaduin kahvi kahvia kaikki kanssa kauppa "
     "kauppaan kaveri keskiviikkona kiitos kiitti koko koska koskaan koti kotiin kotona koulu "
     "koulussa kuinka kuka kulta kun kuva kuvia kyllä lapset lapsi lauantaina leffaan leipää lounas "
     "luulen lähden lääkäri löysin maanantai maanantaina maitoa me mene menen menet mennään miksi "
     "mikä milloin minulla minun minuuttia minä missä miten mitä moi moikka mun mutta myöhemmin "
     "myöhästyin myöhään myös mä niin nukahdin nukkua nukuin nukun nyt nähdään odota odotan okei ole "
     "olemme olen olet oletko olette oli olisi olut on ongelmaa onko onnellinen osta ostaa ovat "
     "paljon parempi perillä perjantaina pian pitää puhelin päivän päivää rahaa rakastan ruoka sade "
     "sairas sataa se siellä sinulla sinun sinä sohvalle soita soitan soittaa sun sunnuntaina super "
     "surullinen syödä syömään sä sää tai tavataan te tee teen teet tehdä tiedän tiedät tiistaina "
     "torstaina tosi totta tule tulee tulen tulet tuletko tuntia tämä tänään täytyy täällä töihin "
     "töissä unohda vain valmis varmaan vielä viesti viikko viikolla voi voin voit voitko vuosi "
     "väsynyt yhdessä ystävä yö yötä äiti"},
    {"hu", "áéíóöőúüű",
     "a akarod akarok akarsz alszom aludni aludtam anya apa autó az azt barát barátnő beteg bocs "
     "bocsánat boldog bolt boltba busz buszt csak csinálni csinálsz csütörtökön de drágám délután "
     "ebéd egy együtt egész elaludtam elvesztettem előtt engem enni esik este estét eső ez ezt "
     "felejtsd film fotó fáradt gond gondolom gyere gyerek gyerekek ha hamarosan haza hogy hogyan "
     "hol holnap honnan hány hét hétfő hétfőn hétvégén hívd hívj hívlak hívni idő igen inni is "
     "iskola itt jobb jó jóéjszakát jön jössz jövök kanapén kedden kell kellene kenyeret ki kávé "
     "kávét kép képek kérlek kész később későn köszi köszönöm lekéstem lesz leszek leszel ma meg "
     "megtaláltam megy megyek megyünk melyik menni mennyi mert mi miatt mikor milyen minden mindig "
     "mindjárt mit miért most mozi moziba munka munkában már még mész nagyon nap napot neked nekem "
     "neki nem nincs nélkül oké orvos ott otthon perc persze probléma pénteken pénz reggel reggeli "
     "reggelt rendben sajnos semmi senki soha sok szerdán szeretlek szeretnék szia sziasztok "
     "szombaton szomorú szuper szép születésnapot sör találkozunk talán te tea tegnap tejet telefon "
     "ti tudja tudod tudok tudom tudsz téged több vacsora vagy vagyok vagyunk valaki valami van "
     "vannak vasárnap vegyél vele venni volt voltam voltál vonat várj várok éjszaka éjszakát én "
     "éppen és év óra órakor örülök üzenet ő ők"},
    {"id", "é",
     "ada adalah adik aja akan aku anak anda apa atau ayah ayo bagaimana bagus baik banget banyak "
     "bapak bareng beli belum berapa bersama bertemu besok bikin bioskop bir bisa buat bukan bus "
     "capek cinta cuaca cuma dan dari datang deh dengan di dia dimana dokter dong duit dulu film "
     "foto gak gimana gue habis hai halo hari harus hilang hp hujan ibu ikut ingin ini itu jalan "
     "jalanan jam jangan jatuh juga jumat jumpa kakak kalau kalo kami kamis kamu kan kantor kapan "
     "karena kasih kayak ke kemarin kenapa keren kereta kerja ketemu ketiduran ketinggalan kita kok "
     "kopi lagi lebih lelah lo lupa maaf macet makan makasih malam mama mana masalah masih mau "
     "membeli menit mereka minggu minum mobil mungkin nanti nggak nih nonton nunggu pada pagi papa "
     "pengen pergi perlu pernah pesan pikir pulang punya rabu roti rumah sabtu saja sakit sampai "
     "sana sangat sarapan saya sayang sebelum sedang sedih segera seharian sekarang sekolah selalu "
     "selamat selasa semoga semua senang senin seperti seseorang sesuatu setelah siang siap siapa "
     "sih sini sofa sore sudah susu tahu tahun tak tanpa tapi tau teh telat telepon telpon teman "
     "terima terlambat terus tidak tidur toko tolong tunggu uang udah ulang untuk waktu warung ya "
     "yang yuk"},
    {"uk", "абвгґдеєжзиіїйклмнопрстуфхцчшщьюя",
     "або автобус але багато батько без брат був бувай буде будеш буду будь була були було більше в "
     "вам вас ввечері вдома весь вечерю вечеря вечора вечір вже ви вибач вона вони все всі втомився "
     "втомилася вчора вівторок від він година годині готово гроші давай де день дзвонити дивані "
     "дитина для днів до добраніч добре додому дома дощ друг друже дуже думаю дякую дім діти з за "
     "забудь завжди завтра загубив запізнився зараз заснув заснула зателефоную звичайно звідки "
     "знайшов знаю знає знаєш знову зробити зустрінемося й йду його йому кава каву коли кохаю куди "
     "купи купити кіно ласка лише люблю лікар мабуть магазин мало мамо мати машина мене мені ми може "
     "можеш можна можу молоко моя мій на навіщо надобраніч нам нас не неділю неділя нема немає ні "
     "ніколи ніхто ніч нічого обід обіду п'ятницю п'ятниця пан пані перед пиво пити побачимось "
     "побачимося повідомлення погано погода подзвони подзвоню подруга понеділок потрібно потяг потім "
     "привіт прийду приїду про проблем проблема просто пятниця пізно рада радий разом ранку ранок "
     "робити робиш робота роботі рік середа середу сестра скоро скільки сніданок спав спати сплю "
     "спізнився субота суботу сумно супер сьогодні та так також там тату твій тебе телефон ти "
     "тиждень тобі треба тут тільки у увесь фото фільм хвилин хвора хворий хліб хліба хочеш хочу хто "
     "це цей ця цілий чай час чекай чекаю четвер чому чудово школа щасливий ще що щоб щойно я як яка "
     "яке який якщо які є і іду із їду їй їсти їх їхати її"},
    {"vi", "àáâãèéêìíòóôõùúýăđĩũơưạảấầẩẫậắằẳẵặẹẻẽếềểễệỉịọỏốồổỗộớờởỡợụủứừửữựỳỵỷỹ",
     "ai anh ba bao bia biết buýt buồn buổi bà bác bán bánh bây bạn bảy bệnh bị bố chiều cho chuyện "
     "chào cháu chú chúc chúng chưa chắc chị chồng chờ chủ con cà cái có cô cùng cũng cơm cưng cả "
     "cảm cần của cứ cửa dc do dậy em ghé ghế giờ gì gặp gọi hai hay hàng hôm hông hơn hả hẹn khi "
     "không khỏe ko là làm lát lâu lên lúc lại lắm lỡ mai mua muốn muộn mà mì mình mưa mất mấy mẹ "
     "mệt mọi một mới nay ngay nghe ngon ngoài ngày ngã người ngủ nha nhiều nhà nhé như nhưng nhật "
     "nhắn nhỉ nhớ no nào này nói năm nắng nếu nữa phim phê phải qua quên ra rảnh rất rồi sao sau "
     "sinh sofa sáng sáu sĩ sẽ sớm thoại thì thích thôi thương thấy thật thế thứ tin tiền trong trà "
     "trưa trước trường trễ trời tuyệt tuần tàu tìm tôi tư tối tốt từ uống việc vui và vào vâng vé "
     "vì vẫn vậy về với vợ xe xem xin xong xíu yêu ăn đang đi điện đâu đã đêm đó đói được đến đợi đủ "
     "đừng ơi ơn ạ ảnh ấy ốm ổn ở ừ"},
    {"ar", "ابتثجحخدذرزسشصضطظعغفقكلمنهويءئؤةى",
     "ابي اتصل اتمنى احبك اخوي اخي اذا اريد اسبوع اسف اشتري اشرب اشوفك اعرف اعمل اكل الاثنين الاحد "
     "الاربعاء الان الاولاد الباص البيت التي الثلاثاء الجمعة الجو الحمد الخميس الخير الذي السبت "
     "السلام السيارة السينما الشغل العشاء العمل الغداء القادم القطار الكنبة اللقاء الله الليل الليلة "
     "المحل المدرسة المساء النهاردة الى اليوم ام امبارح امس امي ان انا انام انت انتظر انتظرني انتي "
     "انشاء اهلا اي ايام ايش ايضا اين ايه بابا باص بالتاكيد بتصل بخير بدون بدي بس بعد بكرا بكرة تصبح "
     "تعال تعبان تعبانة تعمل تلفون تمطر تنس تنسى جاهز جاي جدا جميل جيد حبيب حبيبتي حبيبي حزين حسنا "
     "حليب حيث خبز خلاص خير دايما دقائق دكتور دلوقتي ذلك رائع رايح ربما رجاء رسالة ساعات ساعة سعيد "
     "سنة سوا سيارة سينما شاء شاي شكرا شو شيء صباح صح صديق صديقي صور صورة ضاع طفل طول طيب طيبة عاجل "
     "عارف عايز عشاء عفوا على عليكم عن عند عندي عيد غدا غداء فاتني فطور فقط فكرة فلوس في فيلم فين "
     "قبل قريبا قطار قليلا قهوة كان كثيرا كده كل كم كمان كنت كيف كيفك لا لاحقا لازم لان لدي لطيف لقد "
     "لقيت لك لكن لله لم لماذا لن له لو ليس ليش ليلة ليه ما ماذا مافي ماما مباركة متاخر متى محتاج "
     "مدرسة مرحبا مريض مريضة مساء مش مشكلة مطر مع معا ممتاز ممكن من مو موبايل ميلاد مين نحن نشوفك "
     "نعم نلتقي نمت نوم هذا هذه هل هلا هم هنا هناك هو هون هي هيك و واصل والله وانا وانت وصلت وقعت "
     "وين يا يعني يلا يمكن يوم"},
    {"hi", "",
     "अंदर अगर अच्छा अच्छी अब अभी अरे आ आऊँगा आऊंगा आओ आज आना आप आपका आपके आपको आया इंतज़ार इंतजार "
     "इस उदास उस एक और कब कभी कर करता करती करते करना करने करो कल कहा कहाँ कहां का काम कि कितना कितनी "
     "कितने की कुछ के कैसा कैसी कैसे कॉफी को कोई कौन क्या क्यों खरीदना खा खाना खाने खाया खुश खो गई "
     "गए गया गाड़ी गिर गुरुवार घंटे घर चलो चाय चाहता चाहती चाहिए छूट जन्मदिन जब जरूरत जल्दी ज़रूरत "
     "जा जाऊंगा जाओ जानता जाना जी जो ट्रेन ठीक डॉक्टर तक तुम तुम्हारा तुम्हारी तुम्हारे तुम्हें तू "
     "तैयार तो थक थका थकी था थी थे दिन दीदी दुकान दूध दे देना देर दो दोस्त धन्यवाद न नमस्ते नहीं ना "
     "नाश्ता नींद ने पता पर पहले पहुँच पहुंच पापा पास पिता पीना पूरे पैसा पैसे प्यार फ़िल्म फ़ोन फिर "
     "फिल्म फोटो फोन बच्चा बच्चे बजे बढ़िया बता बताओ बस बहुत बात बाद बारिश बाहर बिना बीमार बुधवार "
     "बेटा भाई भी भूल भूलना भैया मंगलवार मत मम्मी मस्त माँ माफ मिनट मिलते मिलना मिला मिलेंगे मुझे "
     "मुबारक में मेरा मेरी मेरे मैं मौसम यह यहाँ या यार ये रविवार रह रहा रही रहे रात रात्रि रोटी लाओ "
     "लाना ले लेकिन वह वहाँ वाला वाले वो शनिवार शाम शुक्रवार शुक्रिया शुभ संदेश सकते सच सब समझ समय "
     "साथ साल सिनेमा सिर्फ सुनो सुप्रभात सुबह से सो सोच सोना सोफ़े सोमवार स्कूल हफ्ता हफ्ते हम हमारा "
     "हमें हाँ हां ही हुआ हुई हूँ हूं है हैं हो होगा", 0x900, 0x97F},
    // The only one here in its script, which says enough.
    {"el", "", "", 0x370, 0x3FF},
    {"he", "", "", 0x5D0, 0x5EA},
    {"ko", "", "", 0xAC00, 0xD7A3},
    {"th", "", "", 0xE01, 0xE4E},
    // Without models.
    {"bg", "абвгдежзийклмнопрстуфхцчшщъьюя",
     "автобус автобуса аз баща без беше би билетите бира благодаря болен болна бях в вали вас вече "
     "вечер ви вие винаги вкъщи влак влакът време всичко вчера във ги го година да ден дете дивана "
     "днес до добре добро добър довечера дом дъжд е за забравяй загубих заспах защо защото здравей "
     "здрасти и извинявай изпуснах или им има имам имаш искам искаш й как какво кафе кино кога кой "
     "кола купи купя къде късно лека лекар ли лошо магазин майка малко ме мен мене мерси ми много "
     "мога може можеш мой моля моя му на намерих нас не него нещо нея ни ние никога никой нищо но "
     "нощ някой няма нямам обади от отивам още пари пия по повече после преди при приятел работа "
     "работата разбира с са се сега седмица си скоро след сме снимка снимки спах спя сте съжалявам "
     "съм съобщение със тази там твой те теб тези телефон ти то това този той трябва тук тъжно тя "
     "тях уморен уморена утре училище филм чай чао че щастлив ще я", 1, 0, true},
    {"sr", "абвгдђежзијклљмнњопрстћуфхцчџш",
     "али аутобус без била био биоскоп болесна болестан вас веома вече вечерас већ ви више воз време "
     "га где година да дан данас дете до добар добро доктор жао желим за заборави заспала заспао "
     "зато зашто звати здраво и идем идеш извини изгубио или има имам имаш кад када како карте "
     "касније касно каучу кафа кафу киша ко код кола купити кућа кући лаку лекар лоше мало мајка ме "
     "мене мени ми много могу можда може можеш молим мој моја му на наравно нас нашао не недеља неко "
     "нема немам нешто никад нико ништа новац ноћ ова овај овде ово од он она они отац пада пиво "
     "пити по порука посао после послу пре пријатељ продавница са сада сам све се си слика слике смо "
     "спавам спавао спавати срећан сте су сутра тамо твој те тебе теби телефон ти то треба ту тужан "
     "у увек уморан уморна ускоро филм хвала хоћу цео чај школа шта ја је још јој јуче њега ћао ће "
     "ћеш ћу", 1, 0, true},
    {"mk", "абвгдѓежзѕијклљмнњопрстќуфхцчџшѐѝ",
     "автобус автобусот ако ама ајде беше би бидам биде билетите благодарам болен болна ве вечер "
     "вечера вечерва веќе во воз возот време врне вчера го година да дали дека ден денес дете до "
     "добар добра добро добровечер дожд доктор дома доцна дојдам дојди е еден ел за заборавај заспав "
     "здраво зошто и иде изгубив или им има имам имаш исто каде како каучот кафе кај кино кога кола "
     "колку кој купам купи лекар ли мајка ме мене ми мило многу може можеби можеш мора мојата мојот "
     "му нè на навечер нас наскоро најдов не неа него недела нека некој нема немам нешто ни ние "
     "никогаш никој ништо но ноќ ова оваа овде од одам оди одиш пак пари пиво пијам по повеќе "
     "подоцна порака пред при пријател пријатно продавница работа роденден сè сакам сакаш само се "
     "сега секогаш си слика слики сме со спиев спијам среќен сте стигнав сум таа тажен така таму "
     "татко твојот те тебе телефон ти тие тоа тој треба тука уморен уморна утре утро училиште фала "
     "филм цел чај честит што ја јавам јави јас ќе ќерка ѝ", 1, 0, true},
    {"be", "абвгдеёжзійклмнопрстуўфхцчшыьэюя",
     "а абед абеду або але аўтобус бацька без будзе будзеш буду было быць быў білеты вас вельмі "
     "вечар вось вы вячэра вітаю год грошы гэта гэты да дабра дабранач дадому дзе дзень дзякуй дзіця "
     "для добра добры дождж дома думаю з за забудзь зараз заснула заснуў заўсёды заўтра згубіў "
     "знайшоў зноў каб кава каву каля калі каму канапе кахаю крама куды купіць кіно лекар лепш люблю "
     "мабыць магу мама маці машына мая мне можа можаш мой мы мяне на нам нас наш не ноч ночы нядзеля "
     "няма ні ніхто нічога о па паведамленне пазваню пакуль панядзелак пасля патэлефаную позна "
     "прабач праблем праблема праца працы прывітанне прыеду прыйду піва піць разам раніцы скора "
     "сняданак спазніўся спаць сплю стаміўся субота суботу сумна сустрэнемся сябар сябе сяброўка "
     "сябры сёння табе табой так таксама там твой тое толькі тут ты тыдзень тэлефанаваць тэлефон у "
     "ужо учора фота фільм хачу хворы хлеба хочаш хто хутка цябе цягнік чай чаканне чакаю чаму час "
     "школа што штосьці шчаслівы э эта я яго яе як якая яна яны яшчэ ён ёсць і ідзеш іду іх ўвесь "
     "ўчора", 1, 0, true},
    {"sk", "áäčďéíĺľňóôŕšťúýž",
     "a aby ahoj ako aká aké aký ale ani asi auto autobus bez bol bola bude budem by celý chcem "
     "chceš chlieb chorá chorý dakujem deti deň dieťa dnes dní do dobre dobrá dobrú dobrý doktor dom "
     "doma domov dážď ešte film fotka fotky gauči hneď ho hodina hodín hotovo i ich idem ideš ja "
     "jasne jasné je jedlo jeho jej ju kamarát každý kde kedy keď kina kino koľko krásne kto ktorý "
     "káva kávu kúp kúpiť lebo lekár len láska ma mal mala mama matka mešká mi milujem minút mlieko "
     "mne mobil moja mu my myslím mám máme máš môj môže môžem môžeš na naozaj našiel nedeľa nedeľu "
     "neskoro neskôr neviem nezabudni nie niekto niečo nikdy nikto nič no noc nás o obchod obed "
     "obede od on ona oni otec pani pekné pekný peniaze piatok pivo piť po pokiaľ pondelok poobede "
     "potom počasie počkaj pred prepáč prečo pri priateľ problém prosím práca práci prídem príď prší "
     "pán páči raňajky robím robíš rok rád ráno sa si skoro sme smutný sobota sobotu som spal spať "
     "spolu správa spím ste stratil streda stretneme super sú ta tak takže tam telefón ten teraz "
     "tiež to toto toľko tu ty týždeň unavená unavený urobiť utorok uvidíme ušiel už v večer večera "
     "veľmi viac vie viem vieš vlak vo volať vy vás včera všetci všetko vždy z za zabudni zajtra "
     "zaspal zaspala zavolaj zavolám zo ísť čaj čakám čas čau čo ďakujem ľúbim škola štvrtok šťastný "
     "že", 1, 0, true},
    {"hr", "čćđšž",
     "a ako ali auto autobus bez bih bila bilo bio bit bok bolesna bolestan bus cijeli da dan dana "
     "danas dijete djeca dobar dobra dobro doktor dolazim doma doručak dođem dođi drago dućan evo "
     "film ga gde gdje godina gotovo hajde hoćeš hoću hvala i idem ideš ili ima imam imaš iz izgubio "
     "ja je jesam jesi jesti još jutro juče jučer kad kada kakav kako kakvo karte kasni kasnije "
     "kasno kauču kava kavu kino kiša ko kod koji koliko kruh kruha kupi kupiti kuća kući laku li "
     "lijepo liječnik ljubavi majka malo me mene meni mi minuta mislim mlijeko mobitel mogu moj moja "
     "možda može možeš mu na nam nas navečer nazovi nazvat našao ne nedjelja nedjelje nedjelju nego "
     "nema neću nešto nije nikad nisam nisi ništa novac noć o od on ona onda oni oprosti otac ovo pa "
     "pada petak piti pivo po ponedjeljak popodne poruka posao posla posle poslije pozdrav prijatelj "
     "prije problem problema puno radim radiš rođendan ručak ručka s sa sad sada sam samo sati se si "
     "slika slike smo spavam spavao spavati sretan srijeda ste stvarno su subota subotu super sutra "
     "ta tamo te tebe telefon ti tjedan to treba tu tužan tvoj u ujutro umoran umorna uskoro utorak "
     "uvek uvijek vam vas već večer večera večeras vidimo vidjet vlak volim vrlo za zaboravi "
     "zaboraviti zajedno zaspala zaspao zato zašto zna znam znaš zovem zvati će ćeš ću čaj čekaj "
     "čekam četvrtak škola šta što žao želim", 1, 0, true},
    {"sl", "čšž",
     "a ali ampak avto avtobus bi bil bila bo bolan bolna bom boš cel da dan danes dela delo denar "
     "dež dežuje dober dobra dobro dobrodošli dolgo doma domov druga en film ga grejo grem greš "
     "hvala ima imam imaš in iz izgubil jaz je jih jo jutri kaj kako kasneje kava kavo kavču kdaj "
     "kdo ker kino kje klicati kmalu ko koliko konec kupiti lahko lep lepa lepo leto mama mati me mi "
     "midva mogoče moj moja moram moraš na nam nas našel ne nekaj ni nikoli nisem nič noč od on ona "
     "oprosti otrok oče pa piti pivo po pojdi potem pozdravljen pozno počakaj prav prej pri pridem "
     "prideš prijatelj prosim rad rada res rečeš s sam se sem si sicer skupaj slika slike službi smo "
     "so spal spati spet spim sporočilo srečen srečno sta ste super ta takoj te tebe teden telefon "
     "ti tja to toda trgovina tudi tukaj tvoj ura utrujen utrujena v ve vedno vem ves večer večerjo "
     "veš vidimo vlak vse vsi včeraj z zakaj zamudil zaspal zaspala zato zdaj zdravnik zelo čaj "
     "čakam čas še šola žal žalosten živjo", 1, 0, true},
    {"et", "äõöüšž",
     "aasta aga ainult aitäh alati armastan arst auto buss bussi diivanil ei eile ema emme et film "
     "haige hea head helistada helistan hilineb hilja homme hommikul hommikust hästi isa ja jah juba "
     "juua jälle järgmine kaotasin kas keegi kell kes kinno kino kodus kohv kohvi koju kool koos kui "
     "kuidas kunagi kurb kus käes kõik laps leidsin läheb lähen lõunat ma magada magama magan "
     "magasin me meie meil mida midagi miks millal mina minu mis mitte mul mulle mõtlen nad natuke "
     "nii nädal nüüd oled oleme olen oli oma on ootan osta palju palun parem pean pildid pilt pole "
     "pood poodi päev päeva raha rong sa saad saan sajab seal see sellest siin siis sina sind sinu "
     "sul sulle super suur sõber sõnum sünnipäevaks ta tahad tahan te tee teed teen telefon tere "
     "tervist tore tuleb tuled tulen tulla täna tänan töö tööl unusta vabandust vaja varsti veel "
     "vihma vist väga väsinud või võid võin ära õhtu õhtul õhtust õlu õnne õnnelik öö ööd öösel üks", 1, 0, true},
    {"lt", "ąčęėįšųūž",
     "alus ar arbata atsiprašau autobusas autobusą ačiū aš bet bus būsiu dabar dar darbas darbe daug "
     "diena dieną draugas eik esi esu filmas gal gali galiu gerai geras gerti gerą gimtadieniu "
     "greitai gydytojas iki ir iš jau ji jie jis kada kaip kartu kas kava kavos kiek kinas kiną "
     "kodėl kur laba labai labanakt labas laimingas laukiu lietus liūdna lyja mama man mane mano "
     "mašina mes metai miegoti miegu mokykla myliu nakties naktis namie namo ne nebe nepamiršk "
     "niekada niekas nieko nori noriu nuo nuotrauka nėra o oi pamiršau parduotuvė pas paskui "
     "pavargau pinigai pirkti po prašau radau rytas ryte rytoj sakau savaitgalį savaitė serga "
     "skambinti sofos su sveikas sveiki sveikinu ta tai taip tau tave tavo telefonas ten tik tikrai "
     "to traukinys tu turi turiu tėtis už užmigau va vaikas vakar vakaras vakare vakarienė valgei "
     "valgyti visada visi viskas visą vėlai vėluoja yra į šiandien žinai žinau žinutė", 1, 0, true},
    {"lv", "āčēģīķļņšūž",
     "aizmigu aizmirsti alus ar arī atradu atvaino autobuss autobusu bet bija bilde bērns būs būšu "
     "darbs darbā daudz diena dienu dienā draugs drīz dzert dzimšanas dīvāna es esi esmu filma gads "
     "gribi gribu gulēt guļu iet ir ja jau jums jā jūs ka kad kafija kafiju kas kavējas kino kopā "
     "kur kā kāpēc labdien labi labrīt labs labvakar laimīgs lietus līst lūdzu mamma man mani mans "
     "manu mašīna mums mājās mēs mīlu nakti nakts nauda nav neaizmirsti nedēļa nekad nekas nezinu no "
     "noguris nu nāc nāk nē paldies par pazaudēju paēdi pie piedod pirkt pēc rīt skola skumji slims "
     "strādāju sveika sveiki sveiks tagad tas tavs te telefons tev tevi tiešām tikai tiksimies tu "
     "tur tā tēja tētis un uz vai vakar vakariņas vakars vakarā var varbūt vari varu veikals vienmēr "
     "vilciens visi viss visu viņa viņš vēl vēlu vēlāk zinu ziņa zvanīt ārsts čau ļoti šodien "
     "šovakar", 1, 0, true},
    {"az", "çğıöşüə",
     "ad al almaq amma ana artıq ata avtobus avtobusu axşam belə bir biraz biz bu bugün burada bütün "
     "bəli bəlkə da deyil divanda dost dostum dünən də evdə evə film gec gecikir gecə gecən "
     "görüşərik gözəl gün günün gəl gəlirsən gəlirəm gələn hara harada haradasan heç hə həftə həkim "
     "həmişə hər il ilə indi istəyirəm itirdim içmək iş işdə ki kim kino kinoya kədərli lazım mağaza "
     "maşın mesaj məktəb mən məni mənim mənə necə necəsən niyə nə o olar onlar pivə pul qalsın qatar "
     "qədər qəhvə sabah sabahın salam sağ sağol siz sonra səhər sən səni sənin sənə tapdım telefon "
     "tezliklə təbrik təşəkkür uşaq var və xahiş xeyir xeyr xeyrə xoşbəxt xəstə yatdım yatmaq "
     "yatıram yaxşı yaxşıyam yağır yağış yemisən yemək yorğun yox zəng çay çox çörək öz üçün şəkil "
     "əla əlbəttə", 1, 0, true},
    {"fa", "ابتثجحخدذرزسشصضطظعغفقلمنهوءئپچژگکی",
     "آره اتوبوس از است الان اما امروز امشب اگر این با بابا باران بارون باشه باید بخرم بخوابم بخیر "
     "برای بعد بله بلیط به بود بچه بیا تا تلفن تو تولدت توی جان جون حالت حتما خسته خواب خوابم "
     "خوابیدم خوب خوبم خوبی خوردی خوشحال خونه خیلی دارم داری در دوست دوستت دکتر دیر دیروز دیگه را رو "
     "روز زنگ زود سال سلام سینما شب شد شده شما صبح عزیزم عصر عکس غذا فردا فقط فیلم قطار قهوه لطفا ما "
     "مادر ماشین مامان مبل مدرسه مرسی مریض مغازه ممنون من می میام میشه میکنم میکنی ناراحت نه نوشیدن "
     "نیست نیستم هست هستم هستی هفته هم همه و وقت ولی پدر پول پیام پیدا چای چرا چطور چطوری چه چی چیزی "
     "کار کجا کجایی کردم کن که کی گم گوشی یا یه", 1, 0, true},
    {"ur", "ابتثجحخدذرزسشصضطظعغفقلمنوءئؤپچژگکیٹڈڑںےہھۓۂ",
     "آج آپ اب ابو ابھی اج اداس اسلام اسکول امی اور ایک بات بارش باپ بس بعد بچہ بھولنا بھی بہت بیمار "
     "تصویر تم تو تک تھا تھک تھی تھے جب جلدی جی حافظ خدا خریدنا خوش خیال خیریت دن دوست دکان دیر رات "
     "رہا رہی رہے سال سب سو سونا سینما سے شام شکریہ صبح صوفے ضرور علیکم فلم فون لیا ماں مت مجھے ملا "
     "میرا میری میرے میں نہیں نیند نے وقت ٹرین ٹکٹ ٹھیک پر پھر پیسے پیغام پینا چائے چاہیے چھوٹ ڈاکٹر "
     "کا کافی کام کب کر کرو کریں کل کو کوئی کھا کھانا کھو کہ کہاں کی کیا کیسے کیوں کے گا گاڑی گر گھر "
     "گی گے ہاں ہفتہ ہم ہو ہوں ہیں ہے یا یار یہ", 1, 0, true},
    {"mr", "ळ",
     "आई आज आजारी आठवडा आणि आता आनंदी आपण आपल्या आम्ही आला आली आले आहे आहेत आहेस आहोत इथे उद्या "
     "उशिरा उशीर एक कधी कर करत करते करतो करा कशी कसा कसे का काम काय काल काही की कुठे कॉफी कोण खूप "
     "गाडी गेला घरी चल चला चहा चित्रपट छान जा जेवण जेवलास जेवलीस झाला झाली झाले झोप झोपले झोपलो "
     "ट्रेन डॉक्टर तर तिकडे तिथे ती तुझा तुझी तुझे तुझ्या तुम्ही तुला तू ते तो दमलो दुःखी दुकान दे "
     "धन्यवाद नको नकोस नमस्कार नाही नाहीये पण पाऊस पाहिजे पैसे फक्त फोटो फोन बघ बरं बस बाबा बोल भेटू "
     "मग मला माझा माझी माझे माझ्या मित्र मी मूल म्हणून या ये येणार येते येतो रात्र रात्री लवकर वर्ष "
     "वाजता वाट विसरू वेळ शाळा शुभ संदेश संध्याकाळ संध्याकाळी सकाळ सगळे सांग सापडले सिनेमा हरवले हा "
     "ही हे हो होता होती होते", 0x900, 0x97F, true},
};

bool IsArabicVowelOrDigit(char32_t c) { return (c >= 0x64B && c <= 0x670); }

// An Arabic alef, with or without the sign a chat leaves out.
char32_t PlainAlef(char32_t c) { return c == 0x622 || c == 0x623 || c == 0x625 ? U'\u0627' : c; }

// A letter of one of the scripts above.
bool IsKnownLetter(char32_t c) {
    return (c >= 'a' && c <= 'z') || (c >= 0xDF && c <= 0x24F && c != 0xF7) || (c >= 0x1E00 && c <= 0x1EFF) ||
           (c >= 0x370 && c <= 0x3FF && c != 0x37E && c != 0x387) || (c >= 0x430 && c <= 0x52F) ||
           (c >= 0x5D0 && c <= 0x5EA) || (c >= 0x620 && c <= 0x6D3 && c != 0x640 && !IsArabicVowelOrDigit(c)) ||
           (c >= 0x900 && c <= 0x97F && c != 0x964 && c != 0x965 && (c < 0x966 || c > 0x96F)) ||
           (c >= 0xE01 && c <= 0xE4E && c != 0xE3F) || (c >= 0xAC00 && c <= 0xD7A3);
}

// A letter of any other script: Georgian, Amharic. Punctuation, arrows and
// emoji lie between.
bool IsOtherScript(char32_t c) {
    return (c >= 0x530 && c <= 0x58F) || (c >= 0x700 && c <= 0x8FF) || (c >= 0x980 && c <= 0xDFF) ||
           (c >= 0xE80 && c <= 0x1DFF && !(c >= 0x1100 && c <= 0x11FF)) ;
}

using Word = std::u32string;

Word FromUtf8(std::string_view text) {
    Word letters;
    for (size_t at = 0, used = 0; at < text.size(); at += used) letters += DecodeUtf8(text, at, used);
    return letters;
}

// "haha", "kkkkk", "jajaja" are laughter in many languages, and "ok" and
// "super" are said in all of them.
bool IsSaidEverywhere(const Word& word) {
    for (const char32_t* known : {U"lol", U"xd", U"ok", U"okay", U"super", U"bravo"}) if (word == known) return true;
    return word.size() >= 4 && std::set<char32_t>(word.begin(), word.end()).size() <= 2;
}

struct Message {
    std::vector<Word> words;            // in small letters, an apostrophe being part of its word
    bool spanishMarks = false;
    Word eastAsian;                     // a text in Japanese or Chinese, without what else is in it
};

Message WordsOf(std::string_view text) {
    Message message;
    size_t otherScript = 0, letters = 0;
    for (const MessagePart& part : SplitProtected(text)) {
        if (!part.translate) continue;
        Word word;
        const auto finish = [&]() {
            if (!word.empty() && !IsSaidEverywhere(word)) message.words.push_back(word);
            word.clear();
        };
        for (size_t at = 0, used = 0; at < part.text.size(); at += used) {
            char32_t c = PlainAlef(SmallLetter(DecodeUtf8(part.text, at, used)));
            if ((c >= 0x300 && c <= 0x36F) || (c >= 0x64B && c <= 0x65F) || (c >= 0x591 && c <= 0x5C7)) continue;    // an accent, a vowel sign
            if (c == 0x2019) c = '\'';
            if (IsKnownLetter(c)) {
                word += c;
                ++letters;
            } else if (c == '\'' && !word.empty() && word.back() != '\'') {
                word += c;
            } else {
                finish();
                if (c != kInvalidCharacter && IsEastAsian(c)) message.eastAsian += c;
                if (IsOtherScript(c)) ++otherScript;
                if (c == 0xBF || c == 0xA1) message.spanishMarks = true;
            }
        }
        finish();
    }
    if (otherScript > letters) message.words.clear();
    // Such a character is about two letters' worth: "明天去KTV吗" is Chinese,
    // "Let's try the 寿司 place" is not.
    if (message.eastAsian.size() * 2 >= letters) message.words.clear();
    else message.eastAsian.clear();
    return message;
}

// Three letters in one number: none is above U+10FFFF.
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
    char32_t first = 1, last = 0;
    bool neighbour = false;

    bool Has(char32_t c) const { return (c >= first && c <= last) || letters.count(c) != 0; }

    // `rank` 0 is the most frequent triple.
    void AddTriple(uint64_t triple, size_t rank) {
        const double value = std::max(kUnknownTriple, -2.2 - std::log(static_cast<double>(rank) + 9.0));
        const auto known = triples.emplace(triple, value);
        if (!known.second) known.first->second = std::max(known.first->second, value);
    }
};

std::vector<Language> ReadLanguages() {
    std::vector<Language> languages;
    for (const EverydayLanguage& everyday : kEveryday) {
        Language language;
        language.code = everyday.language;
        for (const char32_t c : FromUtf8(everyday.letters)) language.letters.insert(c);
        language.first = everyday.first;
        language.last = everyday.last;
        language.neighbour = everyday.neighbour;
        std::vector<Word> words;
        Word word;
        for (const char32_t c : FromUtf8(everyday.words) + U' ') {
            if (c != U' ') {
                word += PlainAlef(c);
                continue;
            }
            if (word.empty()) continue;
            words.push_back(word);
            language.words.insert(word);
            word.clear();
        }

        const auto profile = std::find_if(std::begin(kLanguageProfiles), std::end(kLanguageProfiles),
                                          [&](const LanguageProfile& p) { return language.code == p.language; });
        if (profile != std::end(kLanguageProfiles)) {
            size_t rank = 0;
            const Word triples = FromUtf8(profile->triples);
            for (size_t i = 0; i + 3 <= triples.size(); i += 4)
                language.AddTriple(Triple(PlainAlef(triples[i]), PlainAlef(triples[i + 1]), PlainAlef(triples[i + 2])), rank++);
        }
        // The everyday words' own triples too: the translations are a
        // program's, which hardly says "evening", and for a neighbour there
        // are none.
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
        size_t rank = 0;
        for (const auto& count : counts) language.AddTriple(count.first, rank++);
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

// The languages that write with a Chinese character, as bits of
// kEastAsianLanguages; all of them where kHanCharacters does not say.
constexpr const char* kEastAsianLanguages[] = {"ja", "zh-Hans", "zh-Hant"};

unsigned WritersOf(char32_t c) {
    static const std::unordered_map<char32_t, unsigned> known = []() {
        std::unordered_map<char32_t, unsigned> read;
        for (const HanCharacters& group : kHanCharacters) {
            unsigned writers = 0;
            for (unsigned i = 0; i < 3; ++i)
                if (std::string_view(group.languages).find(kEastAsianLanguages[i]) != std::string_view::npos) writers |= 1u << i;
            for (const char32_t character : FromUtf8(group.characters)) read.emplace(character, writers);
        }
        return read;
    }();
    const auto found = known.find(c);
    return found == known.end() ? 7u : found->second;
}

// What Japanese says in Chinese characters alone.
bool IsJapaneseAnswer(const Word& text) {
    for (const char32_t* known : {U"了解", U"承知", U"大丈夫", U"最高", U"無理", U"残念", U"乾杯", U"元気", U"本当", U"勿論", U"是非",
                                  U"御免", U"一緒", U"電話", U"帰宅", U"到着", U"遅刻", U"仕事", U"電車", U"駅", U"何時", U"何処",
                                  U"多分", U"同感", U"感謝", U"賛成", U"反対", U"結構", U"今晩"})
        if (text.find(known) != Word::npos) return true;
    return false;
}

std::vector<LanguageScore> ScoreEastAsian(const Word& text) {
    double score[3] = {0.0, kSimplified, 0.0};
    bool kana = false;
    for (size_t at = 0; at < text.size(); ++at) {
        const char32_t c = text[at];
        // Simplified Chinese has 着 for this one, but in "著名" and "著作"; and
        // Cantonese is hardly ever written in it.
        const bool traditional = c == U'\u8457' ? at + 1 == text.size() || (text[at + 1] != U'\u540D' && text[at + 1] != U'\u4F5C')
                                                : std::u32string_view(U"唔喺嘅咁佢哋冇喎啲嘢").find(c) != std::u32string_view::npos;
        if (traditional) {
            score[1] += kForeignHan;
            continue;
        }
        if (IsKana(c)) {
            kana = true;
            for (int i : {1, 2}) score[i] += c == U'\u306E' ? kNoInChinese : kKanaInChinese;
            continue;
        }
        const unsigned writers = WritersOf(c);
        for (unsigned i = 0; i < 3; ++i) if (!(writers & (1u << i))) score[i] += kForeignHan;
    }
    if (!kana) score[0] += IsJapaneseAnswer(text) ? kJapaneseAnswer : kJapaneseWithoutKana;
    std::vector<LanguageScore> scores;
    for (int i = 0; i < 3; ++i) scores.push_back({kEastAsianLanguages[i], score[i]});
    return scores;
}

} // namespace

static std::vector<LanguageScore> Score(const Message& message) {
    std::vector<LanguageScore> scores = message.eastAsian.empty() ? std::vector<LanguageScore>{} : ScoreEastAsian(message.eastAsian);
    for (const Language& language : Languages()) {
        if (message.words.empty()) break;
        double score = message.spanishMarks && language.code == "es" ? kSpanishMarks : 0.0;
        if (language.neighbour) score += kNeighbour;
        for (const Word& word : message.words) {
            ForEachTriple(word, [&](uint64_t triple) {
                const auto known = language.triples.find(triple);
                score += known == language.triples.end() ? kUnknownTriple : known->second;
            });
            if (language.words.count(word)) score += kEverydayWord;
            for (size_t i = 0; i < word.size(); ++i) {
                if (word[i] < 0x80) continue;
                // Bulgarian has the soft sign too, but only before an o.
                bool strange = !language.Has(word[i]);
                if (word[i] == U'\u044C' && language.code == "bg") strange = i + 1 == word.size() || word[i + 1] != U'\u043E';
                // Marathi's own l, in the block Hindi is written in too.
                if (word[i] == U'\u0933' && language.code == "hi") strange = true;
                if (strange) score += kForeignLetter;
            }
        }
        scores.push_back({language.code, score});
    }
    std::stable_sort(scores.begin(), scores.end(),
                     [](const LanguageScore& a, const LanguageScore& b) { return a.score > b.score; });
    return scores;
}

std::vector<LanguageScore> ScoreLanguages(std::string_view text) { return Score(WordsOf(text)); }

std::string GuessLanguage(std::string_view text, const std::vector<std::string>& sameWriter) {
    const Message message = WordsOf(text);
    const std::vector<LanguageScore> scores = Score(message);
    if (scores.empty()) return {};
    // Their language, unless this message speaks against it.
    if (!sameWriter.empty()) {
        std::string others;
        for (const std::string& other : sameWriter) others += other + "\n";
        const std::string language = Clearly(ScoreLanguages(others), kSureOfTheOthers);
        const auto here = std::find_if(scores.begin(), scores.end(),
                                       [&](const LanguageScore& s) { return s.language == language; });
        if (here != scores.end() && scores[0].score - here->score <= kNotAgainst) return language;
    }
    return Clearly(scores, message.words.size() == 1 ? kSureOfOneWord : kSure);
}

} // namespace UltraAI::Marian
