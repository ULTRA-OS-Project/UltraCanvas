# Offline translation: the `marian` provider

**Status: prototype (2026-12-25), off by default.** It translates between
German, English and Russian on the device, with small models made for nothing
but translation: no chat model, no server, no account, and no text leaves the
computer. It was built to find out whether that is good enough for ChatCube.
[What it does well and what not](#what-it-does-well-and-what-not) has the
answer so far; ChatCube does not use it yet.

It is still a neural network, so it is AI in the technical sense. It cannot
chat, answer or follow instructions.

---

## Contents

- [Trying it](#trying-it)
- [Only on request](#only-on-request)
- [Using it from code](#using-it-from-code)
- [The models](#the-models)
- [Speed and size](#speed-and-size)
- [What it does well and what not](#what-it-does-well-and-what-not)
- [Clock times](#clock-times)
- [How a message is translated](#how-a-message-is-translated)
- [How it was checked](#how-it-was-checked)
- [Another language](#another-language)
- [Not there yet](#not-there-yet)

## Trying it

```bash
python3 scripts/fetch_translation_models.py ~/translation-models
cmake -S UltraAI -B build-ultraai -DCMAKE_BUILD_TYPE=Release -DULTRAAI_BUILD_TESTS=ON
cmake --build build-ultraai --target ultraai_marian_translate
echo "Kommst du heute Abend?" | build-ultraai/tests/ultraai_marian_translate ~/translation-models de ru --details
```

The tool reads one message a line. `--details` adds the time each took and
how sure the model was.

## Only on request

Translation is something a person turns on, never something that comes along.
For every application that offers it:

- **It is off until the user turns it on.** No setting, update or arriving
  message turns it on for them.
- **A model is downloaded only when the user asks for that language**, and the
  application says before that how large it is (65 MB for German and English).
  Nothing is fetched at the start, in the background or "to be ready".
- **What was downloaded can be deleted again** in the same place.

The provider keeps its side of this: it is not in a build that does not ask
for it, is never chosen by default, downloads nothing by itself, and reads a
model from the disk only at the first translation that needs it. A model that
is not there is an error (`ErrorCode::ModelNotFound`), which is the moment to
ask the user.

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
request.sourceLanguage = "de";          // has to be set: nothing detects it yet
request.targetLanguage = "ru";
request.texts = {"Kommst du heute Abend? 🎉"};
UltraAI::TranslateResponse response = translator->Translate(request);
```

| Option | Meaning |
|---|---|
| `modelRoot` | The folder with the model folders. Without it, the environment variable `ULTRAAI_MARIAN_MODELS`. |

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
languages; only the four directions below were tried.
[Another language](#another-language) says what a further one takes.

| Direction | Files | Firefox's record version |
|---|---|---|
| de-en | 32.4 MB | 2.0 |
| en-de | 32.4 MB | 2.1 |
| en-ru | 43.9 MB | 2.0 |
| ru-en | 32.5 MB | 2.1 |

German and English both ways is 65 MB, all four 141 MB.
`scripts/fetch_translation_models.py` reads them from a mirror on Hugging Face
and checks each file against the SHA-256 of the one Mozilla publishes.
Mozilla's own host serves Firefox and is not meant for other programs, so **an
application that ships this needs a mirror of its own**, as FontFinder has for
fonts.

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

76 chat messages written for the purpose - slang, no punctuation, emoji,
links, clock times - the German ones translated into both languages. The AI
assistant that built this read the 108 translations; no native speaker has
yet. *Wrong* means that the meaning is lost or changed; clumsy but clear counts
as usable.

| Direction | Messages | Usable | Wrong |
|---|---|---|---|
| German to English | 32 | 27 | 5 |
| English to German | 24 | 22 | 2 |
| Russian to German | 20 | 18 | 2 |
| German to Russian | 32 | 22 | 10 |

Ordinary sentences come out well: "Kannst du auf dem Rückweg noch Milch und
Brot mitbringen?" is "Can you bring some milk and bread on the way back?".
Links, addresses, mentions and emoji always arrive unchanged, and
[clock times](#clock-times) come out right. What goes wrong:

| Kind | Example |
|---|---|
| **Rude by mistake** | "Willst du mich verarschen?" (are you kidding me?) becomes a sexual question in Russian |
| **Who does it** | "Ich stehe im Stau, komme ca. 15 Minuten später" becomes "come in 15 minutes" in Russian |
| **Slang and set phrases** | "Hast du Bock auf Kino" becomes "Do you have a rush for cinema"; "Gute Besserung" becomes "Good improvement" |
| **du and Sie** | English has one "you", so German comes out as "Sie" where friends say "du", and a German "du" often reaches Russian as "вы" |

The confidence does not tell these apart: the wrong "come in 15 minutes" has
0.83. Only garbled text is low ("bin gleich da" 0.37).

So for a chat it can say what a message is about, and it must never replace
the original: show the translation under it, marked as one.

## Clock times

The models get times wrong as soon as they are not plain digits: "halb drei"
(2:30) came out as "half past three", "heute Abend um 8 Uhr" as "tonight at
8 a.m.", "2:30 pm" as "2:30 Uhr", which is at night. Written `2:30` or `14:30`
every time tried came out right, so `WriteClockTimes` (`MarianClockTimes`)
writes them that way before a model reads the sentence:

| Language | Read as a time |
|---|---|
| German | halb acht, viertel vor / nach acht, viertel acht, dreiviertel acht, zehn vor acht, fünf nach halb sieben, um eins, 8 Uhr, acht Uhr dreißig, von 8 bis 10 Uhr |
| English | half past seven, (at) half seven, quarter to eight, ten past eight, 5 minutes to nine, 2:30 pm, 7pm, 2-4 pm, from 10 to 2 pm |
| Russian | полвосьмого, в половине восьмого, четверть восьмого, десять минут девятого, без четверти восемь, без двадцати шесть, в 7, завтра в час, в половине второго дня (13:30) |

- A time that does not say which half of the day it means does not say so in
  the translation either: "halb acht" is 7:30, not 19:30.
- For German and Russian readers "7 pm" is 19:00. English keeps what the
  message had: "14:30 Uhr" is 14:30 there, not 2:30 p.m.
- What only looks like a time stays: "fünf nach zehn Tagen", "five to six
  people", "пол второго этажа" (the floor of the second storey), "100 км в час".
- Not read: hours in words by themselves ("um acht", "at seven"), which the
  models translate correctly, and times of day such as "noon".

## How a message is translated

1. It is cut into sentences (`MarianMessageText`), as the models translate one
   at a time and drop a second. Abbreviations ("z.B.", "Mr.", "ул.") and dates
   ("3. Mai") do not end one; line breaks stay where they are.
2. Links, e-mail addresses, @mentions, #hashtags, `` `code` `` and emoji are
   kept out of it. One in the middle of a sentence is shown to the model; when
   the translation does not repeat it exactly, the text on either side is
   translated by itself.
3. Clock times are written in digits (`MarianClockTimes`) - before the first
   step, and in the English that the second model of German to Russian reads.
4. The sentence becomes numbers with the model's own vocabulary
   (`MarianVocabulary`, the SentencePiece format).
5. The network (`MarianNetwork`) reads the sentence and writes the translation
   piece by piece: a transformer with 8-bit integer weights and a small
   recurrent decoder. `MarianInt8Kernel` has the integer product for AVX2, for
   ARM and in plain C++.

The engine is about 2600 lines of C++ in `UltraAI/adapters/marian/` and links
no library. It was written for this module because Mozilla archived the
original (bergamot-translator) in November 2026, and it brings all of the
Marian training toolkit along. It reads the shape these models have and
refuses any other by name.

## How it was checked

- **The vocabulary** against the SentencePiece library: 6225 lines of German,
  Russian, English and Japanese with each of the four vocabularies, 24900
  encodings, no difference.
- **The network** against a second version written in Python with ordinary
  floating-point numbers: 51 of 60 sentences the same to the letter, the other
  9 with another word of the same meaning ("bill", "invoice"), as rounding the
  weights to 8 bits does. The wrong clock times were in both: they are the
  models', not the engine's. It was not compared with Mozilla's own engine.
- **The clock times** on 60 chat sentences written, with the time each one
  means, after the rules were: right in all 120 translations into the other two
  languages. Of 30 more that only look like times, two were taken for one; both
  rules were corrected. Of the 327000 lines of this repository's documentation
  and German, Russian and English interface texts six are changed besides this
  page's own: five real times, and "bei 2 Uhr" for a place on a circle.
- **`ultraai_test_marian_adapter`**, which needs no download: the parts, and a
  made-up model with every length of truncated file and thousands of damaged
  ones. It ran clean under the address and undefined-behaviour checkers. With
  `ULTRAAI_TEST_MARIAN_MODELS` naming the models' folder it translates with
  the real ones too.

## Another language

A language is two models, to and from English; every pair of languages goes
through English. The format is the same, so the engine should read them as they
are. Spanish, Portuguese and French are 65 MB each for both directions (record
versions 2.0 and 2.1) and were not tried. Each needs:

1. its files and their SHA-256 in `scripts/fetch_translation_models.py`;
2. its abbreviations in `MarianMessageText`, for where a sentence ends;
3. its clock times, one function in `MarianClockTimes`: "las siete y media",
   "sete e meia", "sept heures et demie";
4. the test of this page: chat messages read by somebody who speaks it, and
   times with the answer written down first.

## Not there yet

- Finding out a message's language. `DetectLanguage` answers an error.
- "du" or "Sie": `TranslateRequest::formality` is not looked at.
- Fetching the models from the application when the user asks for them
  ([Only on request](#only-on-request)), and a mirror to fetch from.
- A reading of the table above by native speakers of German and Russian.
