# UltraCanvas/Plugins/UltraIM/signal/SignalProvider.cpp

- **0.2.4** (2026-12-28) a caption can be changed: the edit carries the file again; the words of a message that waited as they are when it goes (UltraIM_WordsToSend); a refused edit is told (MessageEditFailed)
- **0.2.3** HasStoredSession no longer opens the vault each time (DeviceKeyVault::Holds)
- **0.2.2** reactions: a data message's reaction (and one from the phone, its sync copy) counted on the message it is on, one per person, taken back by isRemove; a MessageUpdate
- **0.2.1** our daemon gone and not to be started again: the state says why (Error, once for one reason) instead of "reconnecting" for ever, and each failure in a row doubles the wait
- **0.2.0** the provider's own daemon is started for the shared proxy setting (Java's proxy options in its environment) and started again when the setting changes; a proxy signal-cli cannot use, or a signal-cli that would not send everything through one (no Java runtime, older than 0.13.13), is not left to connect directly
- **0.1.1** a receipt that comes before the send is recorded is kept and applied, not lost
- **0.1.0**
