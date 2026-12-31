- **Offline translation (`marian`) has Japanese and Chinese**: ja, zh-Hans and
  zh-Hant, each to and from English and so to and from any other of the 30.
  - The engine reads models with one vocabulary for reading and another for
    writing.
  - `GuessMarianLanguage` tells them apart by their characters, sentences end
    at "。", and "19時" and "八点三刻" are read as times. An "am" or "p.m." that
    only the model says is taken away.
  - `MarianLanguageOf` gives the code of a language for a system's tag:
    "zh-Hant" for `zh_TW`, "de" for `de-AT`.
  - The files are in a new release, `translation-models-r3`.
