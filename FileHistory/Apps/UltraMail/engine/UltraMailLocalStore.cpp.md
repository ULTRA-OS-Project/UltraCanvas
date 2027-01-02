# Apps/UltraMail/engine/UltraMailLocalStore.cpp

- **0.8.2** (2027-01-02) what accounts removed by a version before schema 15 left behind is looked for once after the update (HasUnknownRemovals, NoteUnknownRemovals, AddMailOwners)
- **0.8.1** (2027-01-02) schema 15 (removed_accounts); RemoveAccount reports a failed delete
- **0.8.0** schema 14 (folder_download): SetAccountFolderDownload
- **0.7.1** the INBOX folder row always has the inbox role: SetFolderUidState no longer re-creates it without one (after ClearAccountMail), and Open repairs a store where it lost it (the account bar counted 0 unread, 0 today, 0 waiting for that account)
- **0.7.0** schema 13 (security_method, security_sign, security_encrypt, pgp_key): SetAccountSecurity
- **0.6.0** schema 12 (incoming_protocol: IMAP or JMAP)
- **0.5.0** schema 11 (findings: the codes of a verdict's findings)
- **0.4.0** schema 10 (verified_domain, verified_by); ListStaleVerdicts
- **0.3.0** WeighSentRecipients (recent mail weighs more)
- **0.2.0** schema 8: the account's signature (SetAccountSignature)
- **0.1.0** (Phase 1)
