- **Auto-correct no longer changes the first words of a text in another
  language.** With the English dictionary in use, a German text that began with
  *danke* or *bitte* got *dance* or *bite*: that a text is in another language
  was known only after three unknown words. Where languages are detected
  (`SpellLanguageDetectionOptions::enabled`), a word that another installed
  dictionary knows now stays as typed while the text has no more than
  `minimumWords` words.
