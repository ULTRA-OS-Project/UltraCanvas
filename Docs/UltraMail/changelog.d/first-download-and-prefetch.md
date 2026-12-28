- **An account just added can be used while its mail comes in.** The first
  download of a large mailbox took every message's text in one go, and until
  the last one was there the account counted as being checked:
  - the folder tree showed *Inbox* only; it now shows all folders as soon as
    the server has named them;
  - the status line stayed at "Receiving messages…", *Update* at "Updating…",
    and the counts on the account's tile at what they were at the start. The
    list of messages and the text of the newest 100 are now fetched first, and
    the account is up to date after that; the older messages follow in the
    background, newest first, with "Downloading older messages (11800 to go)"
    in the status line;
  - no new mail was looked for the whole time; checks now run beside the
    download;
  - clicking the account's tile, or its inbox, while the mail was coming in
    downloaded the whole mailbox a second time beside the first.
  - A download cut off (UltraMail closed, the connection lost) goes on after
    the next check instead of leaving the older messages without their text.
- **The next message is there when you open it.** While you read a message,
  the five below it in the list and the two above are fetched and made ready.
  They are not marked as read, no pictures on the web are loaded for them, and
  encrypted messages are left closed until you open them.
- **Messages with tables open three to four times faster** (newsletters,
  invoices, order lists): a table of 120 rows took a third of a second.
- **A folder opened before its account had a sign-in stored** was not fetched
  again when you opened it later in the same session.
- **The sender badge of a message listed while its account was syncing** stayed
  that of an unchecked message until the folder was opened anew; it now follows
  once the message's text is there.
- Two downloads of the same message at the same time can no longer leave a
  damaged file behind.
