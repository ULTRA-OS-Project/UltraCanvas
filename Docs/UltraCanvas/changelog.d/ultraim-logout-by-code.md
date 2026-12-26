- **UltraIM: a device logged out with an authenticator's code** (plug-in
  interface 22). `UltraIM_LogOutDevice` and `UltraIM_AskBackIn` take a
  `code`: where the owner has a logout confirmed by an authenticator
  (`UltraIMDeviceSafety::logOutByCode`) it is what the authenticator shows,
  and the device is logged out - or let back in - at once; `NeedsInput`
  asks for it, `AuthFailed` says it was wrong. `UltraIM_StartLogOutCodeSetup`
  (the `otpauth://` link of a new key, to show as a QR code),
  `UltraIM_FinishLogOutCodeSetup` (the first code) and
  `UltraIM_RemoveLogOutCode` choose it on the main device
  (`canSetLogOutCode`). Modules built for interface 21 are skipped until
  they are rebuilt.
