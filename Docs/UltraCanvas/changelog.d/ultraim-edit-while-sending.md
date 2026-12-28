- **UltraIM: a message can be edited before it was sent.** `UltraIM_EditMessage`
  takes one that is still being uploaded or not even handed to its provider yet
  (`UltraIM_AnnounceMessage` says that it exists): the words go along when they
  can, else they are kept and passed on as an edit once the network has the
  message. `UltraIM_CanEditMessage` says whether a message can be changed now;
  the new event `MessageEditFailed` brings an edit that was refused afterwards,
  with the words that stand.
  - Providers: `GetEditSupport()` (`UltraIMEditSupport`: captions, an outbox of
    its own, words asked for when the file is up) and `UltraIM_WordsToSend`.
    `ULTRAIM_PLUGIN_HOST_ABI_VERSION` is 26: modules built for 25 are skipped
    until they are rebuilt.
  - Captions of sent pictures and videos can be changed in Matrix, Telegram
    (`editMessageCaption`), Signal (the file goes with the edit), Mastodon,
    Mattermost, Zulip and ChatCube Direct. In Direct an edit no longer
    overtakes the message it changes, and a large file still being stored
    takes the new words along.
  - An edit that Matrix, Telegram, Signal, Mastodon, Mattermost or Zulip
    refuses is told; it was dropped without a word.
- **UltraIM, Mastodon: a picture just sent lost its file on this device** when
  the message before it in the chat had been edited: the next look at the server
  replaced the record, and the picture was fetched again.
