- **UltraIM: the providers fill `UltraIMMessage::reactions`** - each emoji
  with how many chose it, the most chosen first - and send a
  `MessageUpdate` when they change:
  - **Telegram**: a message's `interaction_info` (a paid reaction as ⭐ and
    first; a custom emoji, which has no character, left out), changed by
    `updateMessageInteractionInfo` (not when only views or replies change).
  - **Matrix**: the `m.reaction` events (`m.annotation`) on a message, from
    the sync, the history paged back and encrypted rooms; a redaction of
    one takes it away; a server's bundled counts are read too.
  - **Mattermost**: a post's `metadata.reactions`, the emoji's name as its
    character (a custom one as `:name:`).
  - **Zulip**: a message's `reactions` (the character from `emoji_code`;
    the organization's own emoji as `:name:`) and the queue's `reaction`
    events.
  - **Signal**: a data message's `reaction` and the phone's sync copy of
    one - one per person, a new one in place of theirs, `isRemove` taking it
    back.
  - **XMPP**: XEP-0444 `<reactions>` (each person's whole set), live, from
    carbons and in the archive's pages.
  - **IRC**: `+draft/react` / `+draft/unreact` on a TAGMSG with the
    `+draft/reply` of the message.
  - **Mastodon**: a status's favourites as ⭐, and `pleroma.emoji_reactions`
    / `emoji_reactions`.
  - The test servers (the fake TDLib, Mattermost, Zulip, signal-cli,
    XMPP, Mastodon) take reactions, and every provider's tests leave some
    and take them back (Matrix's against Synapse).
