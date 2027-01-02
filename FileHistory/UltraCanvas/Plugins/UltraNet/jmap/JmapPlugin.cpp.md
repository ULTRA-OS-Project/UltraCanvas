# UltraCanvas/Plugins/UltraNet/jmap/JmapPlugin.cpp

- **0.4.0** CreateFolder / DeleteFolder (Mailbox/set): both reported "not implemented", so no folder could be added to, or deleted from, a JMAP account
- **0.3.1** every entry point is guarded: an exception becomes a PluginError result instead of ending the process
- **0.3.0** (Phase 3 — push: WatchMailbox / StopWatching over the session's event source)
- **0.2.0** (Phase 2 — the write path: StoreFlags, MoveMessage, AppendMessage, ExpungeMessage, FetchAllFlags and SendMail through EmailSubmission)
- **0.1.0** (Phase 1 — read path)
