# Offline translation: the `marian` provider

**Status (2026-12-31): used by ChatCube and the demo app, off by default.** It translates between
[30 languages](#the-models) on the device, with
small models made for nothing but translation: no chat model, no server, no
account, and no text leaves the device. In ChatCube it is *Translate* in a
message's menu, which opens *Settings > Handling > Translation* until it is
turned on there. In the
demo app it is a page to try it on, *Tools > Translation*.
[What it does well and what not](#what-it-does-well-and-what-not) says how
good it is.

It is still a neural network, so it is AI in the technical sense. It cannot
chat, answer or follow instructions.

---

## Contents

- [Trying it](#trying-it)
- [Only on request](#only-on-request)
  - [Fetching a language](#fetching-a-language)
- [Which language a message is in](#which-language-a-message-is-in)
- [Using it from code](#using-it-from-code)
- [The models](#the-models)
  - [ULTRA OS's own copy](#ultra-oss-own-copy)
- [Speed and size](#speed-and-size)
- [What it does well and what not](#what-it-does-well-and-what-not)
  - [The first six languages](#the-first-six-languages)
  - [The other 21](#the-other-21)
  - [Japanese and Chinese](#japanese-and-chinese)
- [Clock times](#clock-times)
- [How a message is translated](#how-a-message-is-translated)
- [How it was checked](#how-it-was-checked)
- [Another language](#another-language)
- [Not there yet](#not-there-yet)

## Trying it

```bash
python3 scripts/fetch_translation_models.py ~/translation-models de ru
cmake -S UltraAI -B build-ultraai -DCMAKE_BUILD_TYPE=Release -DULTRAAI_BUILD_TESTS=ON
cmake --build build-ultraai --target ultraai_marian_translate
echo "Kommst du heute Abend?" | build-ultraai/tests/ultraai_marian_translate ~/translation-models de ru --details
```

The script fetches the languages named and no other, by the codes under
[The models](#the-models). The tool reads one message a line. `--details` adds the time each took and
how sure the model was.

## Only on request

Translation is something a person turns on, never something that comes along.
For every application that offers it:

- **It is off until the user turns it on.** No setting, update or arriving
  message turns it on for them.
- **A model is downloaded only when the user asks for that language**, and the
  application says before that how large it is (36 to 65 MB for most, up to
  122 MB for Chinese, Japanese and Korean).
  Nothing is fetched at the start, in the background or "to be ready".
- **What was downloaded can be deleted again** in the same place.

The provider keeps its side of this: it is not in a build that does not ask
for it, is never chosen by default, downloads nothing by itself, and reads a
model from the disk only at the first translation that needs it. A model that
is not there is an error (`ErrorCode::ModelNotFound`), which is the moment to
ask the user.

ChatCube does it this way: *Settings > Handling > Translation* has the switch,
off at first, and the languages with their sizes, each with Download or
Remove, and English as loaded. Download there turns the switch on; *Translate* in a message's menu opens that page
while the switch is off, and asks before it downloads a language. The
translation stands under the message, never in its place.

The demo app's page *Tools > Translation*
(`Apps/DemoApp/UltraCanvasTranslationExamples.cpp`) is the short version to
start from: a text on the left, its translation on the right while you type,
and a Download button where a language is missing. The browser build has no
such page.

### Fetching a language

`UltraAIMarianModels.h` has what such an application needs. The languages are
kept in one folder for all ULTRA OS applications of the user, so a second one
does not download them again:

```cpp
const std::string folder = UltraAI::MarianModelFolder();
if (!UltraAI::HasMarianLanguage(folder, "es")) {
    // Ask first: it is MarianLanguageBytes("es") from MarianDownloadHost().
    UltraAI::Error error = UltraAI::InstallMarianLanguage(folder, "es",
        [](uint64_t done, uint64_t total) { return true; });    // false cancels
}
UltraAI::RemoveMarianLanguage(folder, "es");
```

`InstallMarianLanguage` blocks, so call it off the UI thread. What had come of
a download that was cancelled or cut off is kept, and the next call goes on
from there. A file only gets its name once its SHA-256 is right.

The files can lie at several addresses. When one does not give a file - it
cannot be reached, does not have it, or answers "too many requests" - the next
one is asked and goes on where the one before stopped. When none gives it and
one asks to come back later, the download waits as long as that server says, a
minute in all (`MarianInstallOptions::patienceSeconds`), and asks them again;
only then it ends with `ErrorCode::RateLimited`. `Error::providerCode` is the
host an error is from.

It needs UltraNet and UltraCrypt in the build; without them
`CanInstallMarianLanguages()` is false. `ULTRAAI_MARIAN_MODELS` names another
folder and `ULTRAAI_MARIAN_MODEL_URL` other addresses, separated by semicolons.

## Which language a message is in

A chat does not say it, so `GuessMarianLanguage` finds out, from three things:
how frequent the message's letter triples are in a language, its everyday
words, and letters the language does not have. It knows 44 languages, not only
the 30 there are models for, so that Slovak is not taken for Czech.

```cpp
UltraAI::GuessMarianLanguage("Dónde estás?");           // "es"
UltraAI::GuessMarianLanguage("Tak");                    // "": Polish, Danish or Indonesian
UltraAI::GuessMarianLanguage("我睡著了");                // "zh-Hant"
UltraAI::GuessMarianLanguage("Tak", {"Gdzie jesteś?"}); // "pl": the same person's other messages
```

Tried on 153 messages of one to six words, about other things than the word
lists and written after them:

| | Right | Not clear | Taken for another language |
|---|---|---|---|
| 136 in 27 of the languages, each by itself | 118 | 10 | 8 |
| The same, with up to six more of the same person | 133 | 0 | 3 |
| 17 in the 14 languages without a model, each by itself | 6 | 3 | 8 |

How far the person's other messages count was set with these messages among
others, so the second line is a little too good. What is taken for another is
taken for a near one: Danish and Norwegian (Bokmål), Italian and Portuguese,
Czech and Slovak. So the reader must always be able to say which language it
is: ChatCube's menu lists them where it is not clear, and has *It is written
in* under a translation. Somebody who writes in two near languages is the
hardest: of 49 such messages 13 were taken for the language of the others.

Japanese and Chinese are told apart by the characters instead: kana, and the
Chinese characters that not all three write with (你 is Chinese, 吗 simplified,
嗎 traditional, 駅 Japanese), about 5500 of them. Of 32 messages written after
these rules 29 were right. The other three were traditional ones such as
"等我一下" (wait for me), which are the same in simplified Chinese and are
taken for it, unless the person's other messages say otherwise.
`MarianLanguageOf` gives the code used here for a system's `zh_TW` or `zh-CN`.

A guess takes less than 0.1 ms, the first 9 ms.

`Translate` with an empty `sourceLanguage` does the same for each text, and
`DetectLanguage` gives the likeliest languages with a confidence.

The letter triples (`MarianLanguageProfiles.h`) are counted in this
repository's own interface translations by
`scripts/build_language_profiles.py`, which takes the characters from the
national standards GB 2312, Big5 and JIS X 0208.

## Using it from code

The provider implements `ITranslator` (`UltraAITranslator.h`), the interface
UltraTexter's *Translate Selection* uses. Build with
`-DULTRAAI_ADAPTER_MARIAN=ON` and ask for it by name; it is never picked by
default.

```cpp
UltraAI::TranslatorConfig config;
config.providerId = "marian";
config.providerOptions["modelRoot"] = std::string("/home/anna/translation-models");
UltraAI::Error error;
auto translator = UltraAI::CreateTranslator(config, &error);

UltraAI::TranslateRequest request;
request.sourceLanguage = "de";          // "" finds it out
request.targetLanguage = "ru";
request.texts = {"Kommst du heute Abend? 🎉"};
UltraAI::TranslateResponse response = translator->Translate(request);
```

| Option | Meaning |
|---|---|
| `modelRoot` | The folder with the model folders. Without it, `MarianModelFolder()`: the environment variable `ULTRAAI_MARIAN_MODELS`, else `UltraAI/translation` in the user's local data folder. |

`ListMarianModels` (`UltraAIMarianTranslator.h`) says which
directions are there. A missing one answers `ErrorCode::ModelNotFound` with
the direction (`"ru-en"`) in `Error::providerCode`, so an application can
offer to fetch it. `TranslateResult::confidence` is that of the least certain
sentence, from 0 to 1. `Translate` blocks, so call it off the UI thread; one
translator serves several threads.

## The models

They are the ones Firefox translates web pages with: Mozilla's Firefox
Translations models, made by the Bergamot project's method, under the Mozilla
Public License 2.0. Every model goes to or from English, so German to Russian
is German to English to Russian. Mozilla has both directions for 55
languages; the 29 below are the ones offered, with English 30.
[Another language](#another-language) says what a further one takes.

| Language | Both directions | | Language | Both directions |
|---|---|---|---|---|
| Arabic `ar` | 65 MB | | Italian `it` | 65 MB |
| Catalan `ca` | 65 MB | | Japanese `ja` | 106 MB |
| Chinese, simplified `zh-Hans` | 106 MB | | Korean `ko` | 122 MB |
| Chinese, traditional `zh-Hant` | 91 MB | | Norwegian (Bokmål) `nb` | 36 MB |
| Czech `cs` | 65 MB | | Polish `pl` | 65 MB |
| Danish `da` | 36 MB | | Portuguese `pt` | 65 MB |
| Dutch `nl` | 65 MB | | Romanian `ro` | 36 MB |
| Finnish `fi` | 65 MB | | Russian `ru` | 76 MB |
| French `fr` | 65 MB | | Spanish `es` | 65 MB |
| German `de` | 65 MB | | Swedish `sv` | 36 MB |
| Greek `el` | 36 MB | | Thai `th` | 65 MB |
| Hebrew `he` | 36 MB | | Turkish `tr` | 36 MB |
| Hindi `hi` | 36 MB | | Ukrainian `uk` | 51 MB |
| Hungarian `hu` | 65 MB | | Vietnamese `vi` | 50 MB |
| Indonesian `id` | 36 MB | | | |

All of them are 120 files, 1768 MB. Two languages besides English need both of
theirs: German and Spanish is 130 MB.
`InstallMarianLanguage` and `scripts/fetch_translation_models.py` check each
file against the SHA-256 of the one Mozilla publishes; the one table of files,
and the addresses they are read from (`kMirrors`), are in `MarianModels.cpp`.

### ULTRA OS's own copy

Mozilla's own host serves Firefox and is not meant for other programs. The first
address is therefore a release of the UltraCanvas repository with the same files,
`translation-models-r3`. The second, for the day that one cannot be reached, is
somebody else's copy on Hugging Face, at a fixed revision; it limits how often it
answers.

`.github/workflows/translation-models.yml` makes the release. It takes its name
and the files from `MarianModels.cpp`, and publishes when `main` names a release
that is not there. A published one is never changed, since applications in use
read it: after a change in the list of files, name the next one (`-r4`) in
`kMirrors`, and the merge does the rest. The earlier ones have fewer languages,
and the applications of their time go on reading them.

An application outside ULTRA OS that ships this should have a copy of its own:

1. `python3 scripts/fetch_translation_models.py --copy <folder>` makes it: one
   flat folder with the 120 files (1768 MB) under the names the engine asks for,
   `SHA256SUMS`, and a `README.txt` with the licence. `--from <folder>` takes
   what the script has fetched before instead of downloading it.
2. Put its contents where they can be read over HTTPS at `<address>/<file>`: a
   folder of a web server, or the files of a release on GitHub. The server
   should answer range requests, so that a cut-off download goes on.
3. Try it: `ULTRAAI_MARIAN_MODEL_URL=<address>`, then download a language.
4. Name it in `MarianInstallOptions::mirrors`, with others behind it for the day
   it cannot be reached.

## Speed and size

One processor core of a server (Intel Xeon with AVX2), the chat messages below:

| | German to English | German to Russian (two models) |
|---|---|---|
| Loading the models | 27 ms | 62 ms |
| One message | about 20 ms | about 60 ms |
| Memory at the highest | 67 MB | 124 MB |

No phone was measured. The engine's code for ARM processors ran in an emulator
and gave the same text, but an emulator says nothing about speed.

## What it does well and what not

### The first six languages

148 chat messages written for the purpose - slang, no punctuation, emoji,
links, clock times - in 420 translations. The AI assistant that built this read
them; no native speaker has yet. *Wrong* means that the meaning is lost or
changed; clumsy but clear counts as usable.

| Direction | Messages | Usable | Wrong |
|---|---|---|---|
| German to English | 32 | 25 | 7 |
| German to Spanish | 32 | 23 | 9 |
| German to Portuguese | 32 | 23 | 9 |
| German to Russian | 32 | 22 | 10 |
| German to French | 32 | 21 | 11 |
| English to Portuguese | 24 | 23 | 1 |
| English to German, to Spanish, to French | 24 each | 22 each | 2 each |
| French to English, to German | 24 each | 21 each | 3 each |
| Spanish to English, to German | 24 each | 20 each | 4 each |
| Portuguese to English, to German | 24 each | 18 each | 6 each |
| Russian to German | 20 | 18 | 2 |

The German messages have the most slang, so more wrong ones from German do not
mean that its models are worse. Other pairs, such as Spanish to French,
use the same models but were tried with clock times only.

Ordinary sentences come out well: "Kannst du auf dem Rückweg noch Milch und
Brot mitbringen?" is "Can you bring some milk and bread on the way back?".
Links, addresses, mentions and emoji always arrive unchanged, and
[clock times](#clock-times) come out right. What goes wrong:

| Kind | Example |
|---|---|
| **Rude by mistake** | "Willst du mich verarschen?" (are you kidding me?) becomes a sexual question in French, Portuguese, Russian and Spanish |
| **Who does it** | "Ich stehe im Stau, komme ca. 15 Minuten später" becomes "come in 15 minutes" in Russian |
| **Slang and set phrases** | "Hast du Bock auf Kino" becomes "Do you have a rush for cinema"; "Gute Besserung" becomes "Good improvement", "¡Que te mejores!" "What better!", "Melhoras!" "Upgrades!" |
| **Chat short forms** | "omw" becomes "now" or nothing sensible, "mdr" becomes "my", "bora" stays "Bora" |
| **Words with two meanings** | "Quedamos a las 8" (let us meet at 8) becomes "We stayed at 8:00"; "Não é legal?" (isn't that cool?) becomes "Isn't that legal?" |
| **du and Sie** | English has one "you", so German comes out as "Sie" where friends say "du"; the same goes for "tú" and "usted", "tu" and "vous", "ты" and "вы" |
| **Portuguese of two countries** | One conversation mixes the Brazilian "você está" and the European "estás a fazer" |

The confidence does not tell these apart: the wrong "come in 15 minutes" has
0.83. Only garbled text is low ("bin gleich da" 0.37).

So for a chat it can say what a message is about, and it must never replace
the original: show the translation under it, marked as one.

### The other 21

They were tried with less: seven chat messages of each language into English
(two of Greek, Hebrew, Korean and Thai), eight English ones into each and
back, and the clock times. The same assistant read them; again no native speaker has.
Ordinary sentences are as good as in the table above, and the same things go
wrong:

| Kind | Example |
|---|---|
| **Set phrases** | Polish "Uciekł mi autobus" (I missed the bus) becomes "My bus escaped", Catalan "Per molts anys" (happy birthday) "For many years" |
| **Words with two meanings** | "Are you free tomorrow?" becomes "free of charge" in Indonesian and Korean |
| **Arabic as it is spoken** | "مين جاي السينما؟" (who is coming to the cinema?) becomes "Min Jae Cinema?"; the model knows the written language |

### Japanese and Chinese

14 chat messages of each into English and ten English ones into each, read by
the same assistant:

| Direction | Messages | Usable | Wrong |
|---|---|---|---|
| Japanese to English | 14 | 11 | 3 |
| Simplified Chinese to English | 14 | 9 | 5 |
| Traditional Chinese to English | 14 | 11 | 3 |
| English to Japanese | 10 | 8 | 2 |
| English to simplified Chinese | 10 | 9 | 1 |
| English to traditional Chinese | 10 | 10 | 0 |

| Kind | Example |
|---|---|
| **Set phrases** | "お大事に" (get well soon) becomes "you're important", "真的假的？" (really?) "Really fake?" |
| **Who does it** | Neither language has to say it: "回来的路上能带点牛奶和面包吗？" (can *you* bring) becomes "Can I bring" |
| **Laughter** | "ウケるwww" becomes "Ugly www"; "哈哈哈" is fine |
| **Words with two meanings** | "Are you free tomorrow evening?" becomes "at liberty" in Japanese and "free of charge" in simplified Chinese |

Two things about them are put right after the model has answered:

- It adds "am" or "p.m." to about one time in three, whatever the hour: "7:30に会おう"
  came out as "See you at 7:30am", 19:00 as "19:00am". What no word of the message
  says is taken away. The same goes for a "晚上" (in the evening) in
  traditional Chinese that the English did not say.
- It writes "?", "!" and "," between their characters; the translation has "？",
  "！" and "，" ("、" in Japanese).

## Clock times

The models get times wrong as soon as they are not plain digits: "halb drei"
(2:30) came out as "half past three", "heute Abend um 8 Uhr" as "tonight at
8 a.m.", "7:30 de la noche" as "7:30 a.m.", "sept heures et demie" as "half and
a half". Written `2:30` or `14:30`
every time tried came out right, so `WriteClockTimes` (`MarianClockTimes`)
writes them that way before a model reads the sentence:

| Language | Read as a time |
|---|---|
| German | halb acht, viertel vor / nach acht, viertel acht, dreiviertel acht, zehn vor acht, fünf nach halb sieben, um eins, 8 Uhr, acht Uhr dreißig, von 8 bis 10 Uhr |
| Spanish | a las siete y media, las ocho menos cuarto, (un) cuarto para las ocho, faltan diez para las ocho, a las 7:30 de la noche, 19.30 h, de 9 a 17 h, a la una |
| Portuguese | às sete e meia, às oito menos um quarto, quinze para as oito, ao meio-dia e meia, às 7h da noite, 7h45, à uma |
| French | à sept heures et demie, huit heures moins le quart, 7h30, à 19 h 30, ce soir à 8h, à dix-neuf heures trente, midi et demi, à 7h30 du soir |
| English | half past seven, (at) half seven, quarter to eight, ten past eight, 5 minutes to nine, 2:30 pm, 7pm, 2-4 pm, from 10 to 2 pm |
| Dutch, Swedish, Danish, Norwegian | half acht, kwart voor acht, vijf over half acht; halv åtta, kvart i åtta, kl. 19.30; fem over halv åtte |
| Italian, Catalan, Romanian | alle sette e mezza, le otto meno un quarto; dos quarts de vuit, un quart de nou; la opt fără un sfert, la șapte și jumătate |
| Polish, Czech, Ukrainian | wpół do ósmej, za kwadrans ósma; v půl osmé, ve čtvrt na osm; о пів на восьму, за чверть восьма |
| Finnish, Hungarian, Turkish | puoli kahdeksan, varttia vaille kahdeksan; fél nyolckor, háromnegyed nyolc; yedi buçukta, sekize çeyrek var |
| Greek, Arabic, Hebrew | στις επτάμισι, οκτώ παρά τέταρτο; الساعة السابعة والنصف; בשבע וחצי, רבע לשמונה |
| Hindi, Korean, Thai | साढ़े सात बजे, पौने आठ बजे; 저녁 일곱 시 반; ทุ่มครึ่ง, บ่ายสามโมง |
| Indonesian, Vietnamese | jam setengah delapan, jam delapan kurang seperempat; bảy giờ rưỡi, tám giờ kém mười lăm |
| Japanese | 19時, 7時45分, 20時半, 8時5分前, 七時四十五分 |
| Chinese, both ways | 七点半, 八点三刻, 差五分八点, 七点四十五分, 19点30分; 六點一刻 |
| Russian | полвосьмого, в половине восьмого, четверть восьмого, десять минут девятого, без четверти восемь, без двадцати шесть, в 7, завтра в час, в половине второго дня (13:30) |

- A time that does not say which half of the day it means does not say so in
  the translation either: "halb acht" is 7:30, not 19:30.
- What is a time and what a duration is told by the words around it: "à deux
  heures et demie" is 2:30, "dure deux heures et demie" and "ça prend 2h30" stay.
- For readers of the other languages "7 pm" is 19:00. English keeps what the
  message had: "14:30 Uhr" is 14:30 there, not 2:30 p.m.
- What only looks like a time stays: "fünf nach zehn Tagen", "five to six
  people", "пол второго этажа" (the floor of the second storey), "100 км в час".
- A bare "at 8" at the end of an English sentence is shown to the models as "at
  8:00": Finnish and Hebrew had made an age of it.
- "24 giờ qua", "the last 24 hours", is no time; Vietnamese has one word for both,
  so a bare hour there needs a word such as "lúc" before it.
- "这一点十分重要" (this point is very important) has the characters of 1:10 in it
  and stays; so do "3時間" (three hours) and "两点建议" (two suggestions).
- "7時半" is left to the Japanese model, which knows it.
- Not read in the first six languages: hours in words by themselves ("um acht",
  "at seven"), which the models translate correctly, and times of day such as
  "noon".

## How a message is translated

1. It is cut into sentences (`MarianMessageText`), as the models translate one
   at a time and drop a second. Abbreviations ("z.B.", "Mr.", "ул.") and dates
   ("3. Mai") do not end one; "؟", "।" and the Greek ";" do. "。", "！" and "？"
   need no space after them, and between Japanese or Chinese sentences there is
   none in the translation. Line breaks stay where they are.
2. Links, e-mail addresses, @mentions, #hashtags, `` `code` `` and emoji are
   kept out of it. One in the middle of a sentence is shown to the model; when
   the translation does not repeat it exactly, the text on either side is
   translated by itself.
3. Clock times are written in digits (`MarianClockTimes`) - before the first
   step, and in the English that the second model of German to Russian reads.
4. The sentence becomes numbers with the model's own vocabulary
   (`MarianVocabulary`, the SentencePiece format). Some of the Japanese and Chinese
   models have two, one for what they read and one for what they write.
5. The network (`MarianNetwork`) reads the sentence and writes the translation
   piece by piece: a transformer with 8-bit integer weights and a small
   recurrent decoder. `MarianInt8Kernel` has the integer product for AVX2, for
   ARM and in plain C++.

The engine is about 3000 lines of C++ in `UltraAI/adapters/marian/` and links
no library. It was written for this module because Mozilla archived the
original (bergamot-translator) in November 2026, and it brings all of the
Marian training toolkit along. It reads the shape these models have and
refuses any other by name.

## How it was checked

- **The vocabulary** against the SentencePiece library: 6225 lines of German,
  Russian, English and Japanese with each of the four vocabularies of German
  and Russian, 24900 encodings, no difference; and 3554 lines with each of the
  Spanish, Portuguese and French ones, no difference either. For the other 21
  languages, 1500 lines of each with its own vocabulary: no difference. The
  same for Japanese and Chinese, with the vocabularies of both directions.
- **The network** against a second version written in Python with ordinary
  floating-point numbers: 104 of 120 sentences the same to the letter, the other
  16 with a word or two of nearly the same meaning ("bill", "invoice"), as
  rounding the weights to 8 bits does. The wrong clock times were in both: they are the
  models', not the engine's. It was not compared with Mozilla's own engine.
- **The clock times** on 120 chat sentences, 20 a language, written with the
  time each one means after the rules were: right in all 400 translations, over
  20 of the 30 pairs. Of 60 more that only look like times, two were taken for
  one; both rules were corrected. Of the 389000 lines of this repository's
  documentation and interface texts in the six languages eight are changed
  besides this page's own: seven real times, and "bei 2 Uhr" for a place on a
  circle.
  In the other 21, 205 sentences with a time or something like one: all right.
  They were written while the rules were, so they are no blind test. Of 458000
  lines of the interface texts about 25 are changed, nearly all real times.
  In Japanese and Chinese, 54 sentences, all right; of 63000 lines of their
  interface texts none is changed.
- **`ultraai_test_marian_adapter`**, which needs no download: the parts, and a
  made-up model with every length of truncated file and thousands of damaged
  ones. It ran clean under the address and undefined-behaviour checkers. With
  `ULTRAAI_TEST_MARIAN_MODELS` naming the models' folder it translates with
  the real ones too.

## Another language

A language is two models, to and from English; every pair of languages goes
through English. The engine read those of all 29 languages here, in the
shapes Mozilla has made them in: two sizes of network, with one vocabulary for
both languages or one for each. Another one needs:

1. its files and their SHA-256 in `MarianModels.cpp`, and the next release name
   beside them;
2. its abbreviations in `MarianMessageText`, for where a sentence ends;
3. its clock times, a table of phrases in `MarianClockPhrases.cpp`, such as "alle
   sette e mezza" for Italian;
4. its everyday words in `MarianLanguageGuess.cpp`, when it is none of the 44
   there, or without the mark `neighbour` when it is;
5. the test of this page: chat messages read by somebody who speaks it, and
   times with the answer written down first.

Its name comes from `UltraLocalisation::LanguageName`. Without 2 and 3 it translates too, with times in words left to the model.

## Not there yet

- "du" or "Sie": `TranslateRequest::formality` is not looked at.
- iPhone and iPad, where ChatCube is built without UltraAI.
- A reading by native speakers, of any of the languages.
- Cantonese as it is written in a chat ("你喺邊度") is found to be traditional
  Chinese, but the model knows the standard language.
