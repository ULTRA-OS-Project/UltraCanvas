- **Android: ChatCube could not reach its relay.** The connect screen showed
  "SSL peer certificate or SSH remote key was not OK", whatever the relay's
  certificate. UltraNet's libcurl had no trust roots on Android; it now reads
  the platform's own roots (framework changelog). On every platform the
  connect screen now shows libcurl's specific reason for a certificate
  failure, not only the error class.
