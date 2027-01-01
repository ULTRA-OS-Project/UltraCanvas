- **Auto-correct no longer changes the first words of a text in another
  language.** With the English dictionary in use, the first word of a German
  text, *Hallo*, became *Hello*: that a text is in another language was known
  only after three unknown words. Where languages are detected
  (`SpellLanguageDetectionOptions::enabled`), a word that another installed
  dictionary knows now stays as typed while the text has no more than
  `minimumWords` words.
