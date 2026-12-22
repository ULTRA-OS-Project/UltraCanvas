- **UltraIM says when someone was last online.** `UltraIMContact`,
  `UltraIMConversation` and the `PresenceChange` event carry `lastSeenMs`,
  filled by ChatCube Direct (from ChatCube relay 1.7.0), Telegram
  (`was_online`) and Matrix (`last_active_ago`). `UltraIM_SetLastSeenShared`
  says whether others are told the owner's, `UltraIMAccountProfile::
  lastSeenSupported` and `lastSeenShared` how that stands. The provider modules'
  ABI is 16: a module built before has to be built again.
- **ChatCube relay 1.7.0** keeps when a user's last device disconnected and
  sends it with their presence, unless the user turned it off - then it keeps
  none (`share_last_seen` in `PUT /v1/profile`; database version 6).
- **ChatCube Direct tells a presence that changed while the relay's socket was
  closed.** The contacts were read again when it opened, but nobody was told
  what had changed.
