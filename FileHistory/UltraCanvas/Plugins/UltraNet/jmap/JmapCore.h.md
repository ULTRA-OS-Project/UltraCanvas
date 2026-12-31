# UltraCanvas/Plugins/UltraNet/jmap/JmapCore.h

- **0.4.0** Mailbox/set: a folder made (BuildMailboxCreateRequest, SplitFolderPath) and removed (BuildMailboxDestroyRequest)
- **0.3.3** Guarded / GuardedVoid moved to common/UltraNetPluginGuard.h
- **0.3.2** Guarded / GuardedVoid: an exception inside a plug-in entry point becomes a PluginError result
- **0.3.1** a null where a string or number is expected (Fastmail's "subject": null, "to": null) reads as absent, never throws
- **0.3.0** push: the event-source URL and the StateChange events (phase 3)
- **0.2.0** the write path: Email/set keyword and mailbox patches, destroy, blob upload + Email/import, Identity/get and EmailSubmission/set (phase 2)
- **0.1.0**
