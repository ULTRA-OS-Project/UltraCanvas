# Apps/UltraMail/ui/UltraMailServerSettingsDialog.h

- **0.9.0** the Folders row: whether all folders are downloaded in the background
- **0.8.0** the Security row (summary, "Mail security..." - the security dialog) in place of the S/MIME row
- **0.7.0** askPassword / initialPassword / keepExisting: an editable password field on the setup and server-re-entry pages, so a failed sign-in can be fixed in place
- **0.6.1** a password account switched between IMAP and JMAP must enter its password again (AccountFields::signedInWithOAuth exempts an OAuth2 account)
- **0.6.0** the Protocol row: IMAP or JMAP for the incoming server
- **0.6.0** the S/MIME row: the account's certificate, Import... and Remove
- **0.5.0** the Signature row (account settings page)
- **0.4.0** an authentication method per server
