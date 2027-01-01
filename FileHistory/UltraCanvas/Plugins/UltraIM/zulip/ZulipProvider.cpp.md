# UltraCanvas/Plugins/UltraIM/zulip/ZulipProvider.cpp

- **0.2.4** (2026-12-28) the contacts: names are in the order of the interface's language, accents with their letter
- **0.2.3** the words with a file as they are when it is up (UltraIM_WordsToSend); an edit the server refused is told (MessageEditFailed)
- **0.2.2** HasStoredSession no longer opens the vault each time (DeviceKeyVault::Holds)
- **0.2.1** reactions: a message's reactions (its emoji_code as the character; the organization's own emoji as :name:) counted per emoji, and the queue's "reaction" events adding and taking them away (a MessageUpdate)
- **0.2.0** typing indicators both ways (POST /api/v1/typing, the queue's "typing" events; a typist's start told again every typingRefreshMs until their stop, message or expiry); a message deleted here before the queue's echo of it came is not received again
- **0.1.0**
