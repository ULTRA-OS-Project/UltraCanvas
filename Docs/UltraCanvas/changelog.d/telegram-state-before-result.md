- **Telegram (UltraIM): a failed sign-in step sets the connection state before
  it answers.** The result went to the caller first and the state followed, so
  a caller woken by a failure - a sign-in refused for its proxy - could still
  read the old state. `TelegramProviderTests` caught it once on Windows CI.
- **IRC and Direct (UltraIM): signing out sets Disconnected before the waiting
  requests are told "Signed out"** - IRC's pending joins and WHOIS, Direct's
  pending contact adds (now answered outside the provider's lock). The other
  providers already set the state first.
