- **The privacy declaration says what UltraMail does today** (version 1.2,
  `Docs/Legal/Privacy/UltraMail.md` and `UltraMail.de.md`). Version 1.1 was
  written before several features and no longer matched the program:
  - the stored mail is encrypted (the databases, each message file), the
    vault opens with the device key or a Primary Password, and an opened
    attachment's copy is removed at every start - it still described plain
    `.eml` files, a master password and a week's attachment cache;
  - new sections: unsubscribing from a mailing list (the one-click request
    to the sender's address), signed and encrypted mail (S/MIME, OpenPGP:
    on the device, no online certificate or key lookup), the proxy, and the
    app stores;
  - account setup asks for JMAP first (`_jmap._tcp`, `/.well-known/jmap`);
    the MX lookup it named is not made;
  - the contacts UltraMail adds by itself, the notifications on every
    system, FTP and SFTP among the cloud accounts, the crash dump Windows
    writes, the `last-connected` file;
  - the sign-in service is named as the one place where data passes through
    ULTRA OS Development GmbH's servers, also in the summary and in "What we
    do not do", which said no data reaches us at all;
  - a statement on Google user data and the Limited Use requirements, which
    Google asks for when the Gmail sign-in is verified.
  Still a draft for legal review, with the bracketed items open.
