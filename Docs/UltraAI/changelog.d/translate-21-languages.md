- **Offline translation (`marian`) has 21 more languages**, 27 with English: ar,
  ca, cs, da, el, fi, he, hi, hu, id, it, ko, nb, nl, pl, ro, sv, th, tr, uk
  and vi, each to and from English and so between any two.
  - Their clock times are read (`MarianClockPhrases`): "half acht", "v půl osmé"
    and "साढ़े सात बजे" are 7:30. Without this about half came out wrong.
  - `GuessMarianLanguage` knows 41 languages, and counts the same person's other
    messages unless the message speaks against them.
  - The files are in a new release, `translation-models-r2`; applications
    already out go on reading `-r1`.
