- **Logging a lost device out says when its e-mail could not be sent.** *Log out
  now* and *Ask to be let back in* (*Settings > Networks > Devices*) said that a
  link was e-mailed before the relay had tried: with a mail server that was down
  or refused it, the owner of a stolen device waited for a link that never came.
  The relay now waits for its mail server's answer (1.16.1: 503 `not_sent`), and
  ChatCube says that nothing was logged out - and, for a linked device, that the
  main device can remove it without an e-mail. In all languages.
  - An older ChatCube shows the relay's own words, in English. A mail server that
    takes longer than 20 seconds is not waited for, as with the links that
    confirm an address.
