- **The relay starts again without an SMS or public-URL setting.** The
  unified settings read `CHATCUBE_RELAY_SMS` and `CHATCUBE_RELAY_PUBLIC_URL`
  with no default, and `.lower()` / `.rstrip("/")` on the missing value
  stopped the relay at start (`AttributeError: 'NoneType'`): every relay
  set up without SMS, and UltraIM's `DirectProviderTests` on Linux ("the
  relay did not come up"). An unset one now keeps its default, as
  `CHATCUBE_RELAY_SMTP_SECURITY` does.
