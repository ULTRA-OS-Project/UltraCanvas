- **UltraIM: the earlier chats on a device that was linked** (plug-in
  interface 23). `UltraIM_RequestHistory(provider, scope, cb)` asks another
  of the account's devices for what was written before this one was linked
  (`UltraIMHistoryScope::Everything`, `Recent`, or `Nothing` to call it
  off), `UltraIM_GetHistoryState` says where that stands
  (`UltraIMHistoryState`) and a `HistoryChange` event says when it changes
  and which chat got earlier messages. `UltraIM_DownloadAttachment` fetches
  the file of such a message from another device (`NotConnected`: none can
  be reached; `NotFound`: none of those has it). `catchingUp` says that a
  device which was away for long is fetching what it missed. Modules built
  for interface 22 are skipped until they are rebuilt.
