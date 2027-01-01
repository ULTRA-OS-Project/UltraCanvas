# UltraCanvas/Plugins/UltraIM/mattermost/MattermostProvider.cpp

- **0.2.3** (2026-12-28) the words with a file as they are when it is up (UltraIM_WordsToSend); an edit the server refused is told (MessageEditFailed)
- **0.2.2** HasStoredSession no longer opens the vault each time (DeviceKeyVault::Holds)
- **0.2.1** reactions: a post's metadata.reactions, each emoji (its Mattermost name as the character, a custom one as :name:) with how many chose it; a MessageUpdate when they change
- **0.2.0** typing indicators both ways: POST /api/v4/users/me/typing, and a WebSocket for the others' typing (its UltraNet callbacks chained to those installed before)
- **0.1.0**
