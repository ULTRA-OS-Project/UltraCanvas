- **The interface goes through `Tr` (localisation phase L5).** Every text
  EmailCleaner shows - the account bar, the map and its legend, the
  timetable, the detail view, the actions panel and its confirmations, the
  accounts, rules and contacts dialogs, the status line, and the engine's
  summaries, advice and errors (the category names, "Busiest on Tuesday
  9:00 AM", "312 messages · 84% unwanted", the unsubscribe advice) - is in
  `media/locale/en/EmailCleaner.json` (237 texts; the mail vocabulary from
  the Communication base set), ready for a translation. Sentences built
  from pieces are whole `TrF` / `TrN` texts, so a language can order them
  its own way; counts are grouped (`1,204 messages`).
  - A block's reason is stored as the category's key (`product-spam`) and
    shown in the person's language; the English labels older databases
    stored are read too.
  - The timetable's weekdays are the standard set's (`Mo`, `Tuesday`), and
    its summary gives the hour in the person's clock.
