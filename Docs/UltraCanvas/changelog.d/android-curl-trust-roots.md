- **UltraNet on Android: every `https://` and `wss://` request failed its
  certificate check.** The error was "SSL peer certificate or SSH remote key
  was not OK" on every host, whatever its certificate. libcurl for Android is
  cross-compiled, so its build never looks for a CA bundle and has no
  fallback: with no CAINFO / CAPATH its OpenSSL store was empty. Only
  UltraNet's own TLS (`UltraNet_TlsWrap`) read the platform's roots. The HTTP
  client now reads the same roots too, from
  `/apex/com.android.conscrypt/cacerts` (Android 14+) or
  `/system/etc/security/cacerts`, and passes them to libcurl in memory
  (`CURLOPT_CAINFO_BLOB`). `UltraNet_DescribeTrustRoots()` names the store.
- **The libcurl WebSocket now trusts what the HTTP client trusts.** Before,
  `UltraNet_WebSocketConnect` set no trust anchors at all, so it had no CA
  file on Android. On Windows it had neither the system store
  (`CURLSSLOPT_NATIVE_CA`) nor best-effort revocation. Both now go through
  one `ApplyCaTrust`.
- **A failed HTTP transfer or WebSocket connect reports libcurl's specific
  reason.** Before, it gave only the error class. "SSL peer certificate or SSH
  remote key was not OK" is now, for example, "SSL certificate problem: unable
  to get local issuer certificate" or "schannel: ... untrusted root". The
  reason comes from `CURLOPT_ERRORBUFFER`, in `UltraNetResponse::transferError`,
  `UltraNetResult::message` and the WebSocket's `onError`.
