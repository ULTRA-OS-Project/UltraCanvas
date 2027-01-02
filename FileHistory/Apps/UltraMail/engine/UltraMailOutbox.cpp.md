# Apps/UltraMail/engine/UltraMailOutbox.cpp

- **0.9.2** (2027-01-02) AddOwners: every account id something is filed under
- **0.9.1** (2027-01-02) RemoveAccount; Flush asks again before each message whether it still waits
- **0.9.0** every text goes through Tr
- **0.8.0** signed and encrypted mail (migration 5): made once per send, the same bytes to Drafts, out and to Sent
- **0.7.0** withdrawn messages (migration 4): a deleted or replaced message whose Drafts copy is not deleted yet; the copy is expunged (UID EXPUNGE) once flagged \Deleted
- **0.6.0** the Sent copy, DeleteMessage, ServerFilesSentMail, held messages; a message is sent with the Message-ID its copies carry
- **0.5.0** OutboxRetryClock
- **0.4.0** a Drafts copy until the message is sent (migration 3: the Message-ID, reply headers and Drafts folder of each message)
- **0.3.0** keeps an HTML draft's text version and inline pictures (migration 2)
