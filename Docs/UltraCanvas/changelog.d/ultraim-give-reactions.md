- **UltraIM gives reactions.** `UltraIM_SetReaction` gives an emoji reaction
  or takes it back, `UltraIM_FetchReactionChoices` lists the emoji a message
  can be given, and `UltraIMMessage::ownReactions` says which of a message's
  reactions are this account's. A provider that can has the `Reactions`
  capability: Telegram so far; the others keep showing reactions only.
  - Telegram's paid star is refused (`PermissionDenied`) and never sent.
  - The UltraIM plugin interface is ABI 15: provider modules are rebuilt with
    the application.
