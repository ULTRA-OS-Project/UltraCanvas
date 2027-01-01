# Apps/UltraMail/engine/UltraMailLocalStore.h

- **0.16.0** (2026-12-28) schema 14: which folders are downloaded unopened (SetAccountFolderDownload)
- **0.15.2** MessageSecurity::SameVerdict, for a list that shows a verdict and has to see that it changed
- **0.15.1** Open repairs an INBOX folder row without the inbox role (RepairInboxRole)
- **0.15.0** schema 13: the account's mail security defaults (SetAccountSecurity)
- **0.14.0** Open takes the key mail.db is encrypted with
- **0.13.0** schema 12: the protocol of the incoming server (IMAP or JMAP)
- **0.12.2** MarkSenderVerdictsStale (a sender trusted or blocked)
- **0.12.1** MarkVerdictsStale (the scam warnings changed)
- **0.12.0** schema 11: the codes of a verdict's findings (MessageSecurity::findings, HasFinding)
- **0.11.0** schema 10: the verified sender domain with each verdict (MessageSecurity::verifiedDomain / verifiedBy); ListStaleVerdicts (verdicts of older rules, to re-scan)
- **0.10.0** schema 9: the folder's hierarchy separator; RemoveFolder; UpsertFolder keeps the stored UIDVALIDITY / UIDNEXT
- **0.9.0** the written-to rule counts "Name <address>" recipients and is worked out once per change of the Sent mail (it was an EXISTS over every Sent message for each message counted: half a second per count on a large mailbox)
- **0.8.0** ListUids / ListBlankUids (the sync's repair of mail it missed), ClearAccountMail (another server's mail)
- **0.7.0** WeighSentRecipients: how often - and how lately - each address was written to
- **0.6.0** NeedsAnswerRules: which unanswered mail counts as waiting for a reply (its age, a sender written to), applied when counted
- **0.5.0** schema 8: the account's signature (SetAccountSignature)
- **0.4.0** schema 4: message_security, the per-message verdict of the content scan (its own table, so an envelope upsert cannot reset a scan that has already run)
