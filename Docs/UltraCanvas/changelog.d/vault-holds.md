- **`UltraVault::DeviceKeyVault::Holds(account)`: whether a secret is stored,
  without opening the vault every time.** Opening it derives the key
  (Argon2id, about a tenth of a second and 64 MB); `Holds` does that the first
  time and again only when the file or its device key has changed, and
  remembers the yes or no - never the secret. Every UltraIM provider's
  `HasStoredSession`, and with it `UltraIM_GetProviderInfo`, answers this way
  now: it took about 70 ms a call and waited for whichever vault was open.
