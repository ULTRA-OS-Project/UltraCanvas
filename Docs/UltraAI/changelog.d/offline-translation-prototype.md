- **Offline translation with small models, a prototype.** A new opt-in
  provider, `marian` (`ULTRAAI_ADAPTER_MARIAN`), translates German, English
  and Russian on the device with the models Firefox uses, 32 to 44 MB for one
  direction, about 20 ms a message: no chat model, no server, no account. The
  engine is UltraAI's own and links no library; German to Russian goes through
  English. Links, mentions and emoji in a message stay as they are.
  - Ordinary sentences come out well; clock times in words ("halb drei"),
    slang and set phrases often do not.
    `Docs/Modules/UltraAI/OfflineTranslation.md` has the measurements.
  - `scripts/fetch_translation_models.py` fetches the models, and
    `ultraai_marian_translate` translates standard input with them. No
    application uses the provider yet.
