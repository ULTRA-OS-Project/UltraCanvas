- **Nine texts no source uses any more leave the standard set.**
  `extract_ui_strings.py --unused` listed them as left over: no source has
  the text and the localisation proposal's vocabulary does not name it. Two
  were older wordings of texts the sources still show under a new key (*The
  sign-in was refused* without its full stop, the OAuth sign-in message with
  a hyphen for its dash), one a plural whose site became
  `TrF("{0} characters")`, and no source has the other six in any form any
  more (*Skipped: the name is already taken*, the font substitute's note, the
  FTP and SFTP hints, the browser sign-in hint). They are removed from
  `en/Standard.json` and every translation, `pt-BR`'s own entries included
  (274 entries in 31 files); `--unused` now finds none left over.
