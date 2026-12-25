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
- [Using it from code](#using-it-from-code)
- [The models](#the-models)
- [Speed and size](#speed-and-size)
- [What it does well and what not](#what-it-does-well-and-what-not)
- [How a message is translated](#how-a-message-is-translated)
- [How it was checked](#how-it-was-checked)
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
assistant that built this read the 108 translations; no native speaker has yet. *Wrong* means that the meaning is lost or changed; clumsy but
clear counts as usable.

| Direction | Messages | Usable | Wrong |
|---|---|---|---|
| German to English | 32 | 25 | 7 |
| English to German | 24 | 21 | 3 |
| Russian to German | 20 | 18 | 2 |
| German to Russian | 32 | 20 | 12 |

Ordinary sentences come out well: "Kannst du auf dem Rückweg noch Milch und
Brot mitbringen?" is "Can you bring some milk and bread on the way back?".
Links, addresses, mentions and emoji always arrive unchanged. What goes wrong:

| Kind | Example |
|---|---|
| **Clock times in words** | "halb drei" (2:30) becomes "half past three"; "viertel vor acht" (7:45) becomes "quarter past eight". In digits, "um 14:30 Uhr", they are right. |
| **am and pm into German** | "2:30 pm" becomes "2:30 Uhr", which is at night |
| **Rude by mistake** | "Willst du mich verarschen?" (are you kidding me?) becomes a sexual question in Russian |
| **Who does it** | "Ich stehe im Stau, komme ca. 15 Minuten später" becomes "come in 15 minutes" in Russian |
| **Slang and set phrases** | "Hast du Bock auf Kino" becomes "Do you have a rush for cinema"; "Gute Besserung" becomes "Good improvement" |
| **du and Sie** | English has one "you", so German comes out as "Sie" where friends say "du", and a German "du" often reaches Russian as "вы" |

The confidence does not tell these apart: the wrong clock times have 0.77 and
0.85. Only garbled text is low ("bin gleich da" 0.37).

So for a chat it can say what a message is about, and it must never replace
the original: show the translation under it, marked as one.

## How a message is translated

1. It is cut into sentences (`MarianMessageText`), as the models translate one
   at a time and drop a second. Abbreviations ("z.B.", "Mr.", "ул.") and dates
   ("3. Mai") do not end one; line breaks stay where they are.
2. Links, e-mail addresses, @mentions, #hashtags, `` `code` `` and emoji are
   kept out of it. One in the middle of a sentence is shown to the model; when
   the translation does not repeat it exactly, the text on either side is
   translated by itself.
3. The sentence becomes numbers with the model's own vocabulary
   (`MarianVocabulary`, the SentencePiece format).
4. The network (`MarianNetwork`) reads the sentence and writes the translation
   piece by piece: a transformer with 8-bit integer weights and a small
   recurrent decoder. `MarianInt8Kernel` has the integer product for AVX2, for
   ARM and in plain C++.

The engine is about 2000 lines of C++ in `UltraAI/adapters/marian/` and links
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
  weights to 8 bits does. The wrong clock times are in both: they are the
  models', not the engine's. It was not compared with Mozilla's own engine.
- **`ultraai_test_marian_adapter`**, which needs no download: the parts, and a
  made-up model with every length of truncated file and thousands of damaged
  ones. It ran clean under the address and undefined-behaviour checkers. With
  `ULTRAAI_TEST_MARIAN_MODELS` naming the models' folder it translates with
  the real ones too.

## Not there yet

- Clock times written as digits before the model sees them, and "pm" into
  the 24-hour clock.
- Finding out a message's language. `DetectLanguage` answers an error.
- "du" or "Sie": `TranslateRequest::formality` is not looked at.
- Fetching the models from the application, and a mirror to fetch from.
- A reading of the table above by native speakers of German and Russian.
