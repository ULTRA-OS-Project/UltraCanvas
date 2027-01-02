# Apps/UltraMail/engine/UltraMailOutbox.h

- **0.12.2** (2027-01-02) AddOwners: every account id something is filed under
- **0.12.1** (2027-01-02) RemoveAccount; a message that is gone when its turn comes is not sent
- **0.12.0** signed and encrypted mail (schema 5): made once at the send, and that is what goes to Drafts, out and to Sent - never the plain text
- **0.11.0** Open takes the key outbox.db is encrypted with
- **0.10.0** Flush with a plug-in per account (PluginResolver): a JMAP account sends through the JMAP plug-in, the rest through SMTP
- **0.9.0** ServerFolders::mailbox: the copies of a JMAP account go through the JMAP plug-in
- **0.8.0** withdrawn messages: a Drafts copy that cannot be deleted now is deleted by a later pass; copies are expunged
- **0.7.0** a copy in the Sent folder once sent; ServerCopies (was DraftsKeeper); DeleteMessage and held messages for the outbox window
- **0.6.0** OutboxRetryClock: when the outbox tries again by itself
- **0.5.0** a copy in the Drafts folder until the message is sent; the message keeps its Message-ID and its reply headers
- **0.4.0** Flush with per-account session options (credentials, username, TLS)
