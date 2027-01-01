# UltraCanvas/Plugins/UltraNet/imap/ImapPlugin.cpp

- **0.9.1** every entry point is guarded (UltraNetPluginGuard.h): an exception becomes a PluginError result, never ends the process
- **0.9.0** CreateFolder / DeleteFolder (CREATE, DELETE)
- **0.8.0** one sign-in serves many checks: sessions are kept in a pool (SessionPool, per server, user and credentials, up to 330 s idle) and every command that can runs on one (WithSession): folders, status, envelopes, flags, bodies, a message, flag changes, expunge and move. Before, each signed in anew - four sign-ins a check. Bigger blocks: 200 headers to a FETCH, and bodies cut by size (RFC822.SIZE asked first; 4 MB or 100 to a FETCH). The URL-based way stays as the fallback.
- **0.7.0** headers and bodies are fetched in batches - fifty headers or ten bodies to a FETCH, with BODY.PEEK - on a session of the plug-in's own (ImapSession, on a connection libcurl signs in): per message, the URL-based fetch took four to six round trips, a second a message on a slow link. It stays as the fallback.
- **0.6.1** FetchMessages searches with UID SEARCH: it fetched sequence numbers as UIDs, so it got the wrong mail or none at all
- **0.6.0** FetchEnvelopesByUid (the envelopes of named messages); a message whose header could not be read is no longer handed on as an empty envelope, which the caller stored as a blank row and never asked for again
- **0.5.0** reading a message no longer marks it read: libcurl fetches with BODY[...], which sets \Seen, so an unread message's \Seen is taken off again (FetchKeepingUnread)
- **0.4.0** ExpungeMessage (UID EXPUNGE)
- **0.3.0** AppendMessage sets the flags it is given (found again by Message-ID, then UID STORE)
- **0.2.0**
