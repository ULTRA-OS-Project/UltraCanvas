- **UltraIM Telegram: a message's reactions.** `TelegramProvider` fills
  `UltraIMMessage::reactions` from a message's `interaction_info` - each
  emoji with its count, a paid reaction as ⭐ and first, then the most
  chosen; a custom emoji, which has no character, is left out - and sends a
  `MessageUpdate` when `updateMessageInteractionInfo` changes them (not when
  only the views or replies change).
  - The test TDLib (`Tests/UltraIM/FakeTdJson.cpp`) keeps reactions on a
    message (`fakeSetReactions` through `td_execute`), lists them in its
    `interaction_info` and tells every member; `TelegramProviderTests`
    checks the order, the custom emoji left out and reactions taken back.
