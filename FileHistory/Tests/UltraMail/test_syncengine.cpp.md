# Tests/UltraMail/test_syncengine.cpp

- **0.8.0** the ~x escapes from the UCD's NFC quick check (Indic vowel signs, Hangul jamo; precomposed Greek no longer escaped)
- **0.7.0** trailing dot / space, Windows device names, the Unicode forms of a name (macOS); MigrateBodyCache from the third layout
- **0.6.0** letters outside ASCII in the case mask ("Über" / "über")
- **0.5.0** "a/b" and "a_b" get directories of their own; the escapes; MigrateBodyCache from both earlier layouts
- **0.4.0** case twins get body directories of their own (CacheDirectoryOf); MigrateBodyCache
- **0.3.0** a folder's bodies go without its case twin's
- **0.2.0** a server's inbox listed as "Inbox" is stored as INBOX
- **0.1.0**
