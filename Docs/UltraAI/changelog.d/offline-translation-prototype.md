- **Offline translation with small models.** A new opt-in
  provider, `marian` (`ULTRAAI_ADAPTER_MARIAN`), translates between German,
  English, French, Portuguese, Russian and Spanish on the device with the
  models Firefox uses, 32 to 44 MB for one direction, about 20 ms a message: no
  chat model, no server, no account. The engine is UltraAI's own and links no
  library; two languages besides English go through it. Links, mentions and emoji in a message stay as they are.
  - Clock times are written in digits before a model reads them ("halb drei",
    "half past two", "las dos y media", "duas e meia", "deux heures et demie"
    and "в половине третьего" are 2:30, "2:30 pm" is 14:30), because the models get them wrong by an hour otherwise.
  - Ordinary sentences come out well; slang and set phrases often do not.
    `Docs/Modules/UltraAI/OfflineTranslation.md` has the measurements.
  - Nothing is turned on or downloaded without the user asking for it; the same
    page has the rule for applications.
  - `scripts/fetch_translation_models.py` fetches the models of the languages
    named, and
    `ultraai_marian_translate` translates standard input with them.
  - `GuessMarianLanguage` finds out which language a short message is in, or
    says that it is not clear; an empty `sourceLanguage` uses it.
  - `UltraAIMarianModels.h` lets an application fetch and remove a language:
    a cut-off download goes on where it stopped, and every file is checked.
    The models come from a release of the UltraCanvas repository, and from
    another copy when that cannot be reached; when a server says "too many
    requests", the download waits and asks again.
  - `scripts/fetch_translation_models.py --copy` makes the folder for a copy of
    the models on a server of your own.
  - ChatCube is the first application with it.
