- **The JMAP plug-in makes and deletes folders.** `CreateFolder` and
  `DeleteFolder` (`Mailbox/set`) reported "not implemented", the default of
  `IMailboxProtocolPlugin`. A path such as `Work/2026` makes the folder inside
  its parent; a folder deleted takes its mail with it, as over IMAP, and one
  with folders below it is refused by the server.
