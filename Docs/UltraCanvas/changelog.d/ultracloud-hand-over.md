- **UltraCloud: a stored file for somebody without an account**
  (`CloudService::HandOver`, `FetchHandedOver`, `TakeBack`; the provider
  interface `IHandOverProvider`): a word one copy of an application passes to
  another, not a link for a browser. `StorageUsage::handOverBytes` is the
  largest such file, `ResultCode::NotInPlan` the answer when the account's plan
  has none of it. The ULTRA OS Cloud offers it.
- **UltraCloud tells how far a transfer is** (`SetThreadTransferProgress`).
- **UltraCloud: a slow upload is not lost when the sign-in runs out meanwhile.**
  A file that took longer than the access token lasts was refused after it was
  through, and had to be sent again. The token is now renewed and the service
  asked once more.
- **UltraCloud: two transfers at once no longer end a sign-in.** Both renewed
  the token with the same refresh token, which a service may answer by ending
  the sign-in; now one renews and the other waits for it. A renewal without a
  network reads as "no network", no longer as "sign in again".
- **UltraIM: a storage for files too large for a network**
  (`IUltraIMFileStore`, `UltraIM_SetFileStore`), given by the application.
  ChatCube Direct uses it for files over 64 MiB. Provider modules built before
  this have to be built again (plug-in ABI 23).
