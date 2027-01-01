# UltraCanvas/Plugins/UltraNet/imap/ImapParse.h

- **0.8.0** CreateMailboxCommand, DeleteMailboxCommand
- **0.7.0** a quoted LIST name or delimiter is unescaped (\" and \\); ImapResponse::AsLine (a response with its literals as quoted strings, for the LIST / STATUS parsers); RFC822.SIZE in ParseFetchResponse
- **0.6.0** ImapResponseReader (responses with their literals, read as they arrive), ParseFetchResponse, UidSetString: what the batched header and body fetches read
- **0.5.0** DetectFolderRole: by the last level after the server's own separator, German names, a migrated "INBOX^" prefix; only INBOX itself is the inbox
- **0.4.0** numbers are read as unsigned 32-bit values on every platform (ParseImapNumber): strtol's `long` is 32 bits on Windows, so a UIDVALIDITY, UIDNEXT or UID above 2147483647 read there as 2147483647
- **0.3.0** UidExpungeCommand
- **0.2.0** RawHeaderValue, SearchByMessageIdCommand (APPEND's flags)
- **0.1.0**
