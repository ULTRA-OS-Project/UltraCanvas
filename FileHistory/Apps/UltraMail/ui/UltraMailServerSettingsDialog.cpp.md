# Apps/UltraMail/ui/UltraMailServerSettingsDialog.cpp

- **0.12.0** every text goes through Tr; captions as wide as their widest word
- **0.11.0** the Folders row (download all folders in the background)
- **0.10.0** the colours follow a change of the look
- **0.9.0** the interface texts go through Tr / TrF / TrN (UltraLocalisation); the colours and sizes are the theme's (UltraMailTheme.h)
- **0.8.4** an editable password row on the setup and server-re-entry pages (AccountFields::askPassword), prefilled with the typed password, so a failed sign-in can be fixed in place
- **0.10.0** the Security row in place of the S/MIME row (the security dialog)
- **0.9.0** the S/MIME row: the certificate, Import... (a .p12 file) and Remove
- **0.8.3** a header (icon tile, title, the intro); Save, Details, Delete account, Edit signature and the browser sign-in carry icons
- **0.8.2** switching a password account between IMAP and JMAP asks for the password again: a warning on the switch, and Save / "Save anyway" wait for it
- **0.8.1** the outgoing server is optional for a JMAP account (it sends through JMAP); the port's security nudge leaves a disabled security dropdown alone
- **0.8.0** the Protocol row: the incoming server is IMAP or JMAP; the incoming rows, the port, the security and the sign-in choices follow the choice
- **0.7.0** a server name that cannot be one (an @, a scheme, a port after a colon, ...) is reported on Save, before the sign-in
- **0.6.0** the Signature row: the account's signature in a few words and "Edit signature…" (UltraMailSignatureDialog)
- **0.5.0** the app-wide view options (preview pane, sender icons) moved to the Settings window (UltraMailSettingsDialog)
- **0.4.0** an authentication method per server (Automatic, normal or encrypted password, OAuth2, Kerberos, NTLM, none for SMTP)
