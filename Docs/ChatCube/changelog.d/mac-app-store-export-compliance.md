- **The Mac App Store bundle answers App Store Connect's export questions.**
  Its Info.plist has `ITSAppUsesNonExemptEncryption` set to `true`: ChatCube
  encrypts with standard algorithms of its own (TLS, its end-to-end
  encryption, Matrix's Olm and Megolm, Telegram's MTProto). This is a
  declaration only; ChatCube keeps its encryption. Once App Store Connect
  has approved the encryption documents (the French declaration, where
  ChatCube is sold in France), the `ITSEncryptionExportComplianceCode` it
  issues goes into the bundle as well, and builds are no longer asked. See
  `Apps/ChatCube/macos/README.md`, *Export compliance*.
