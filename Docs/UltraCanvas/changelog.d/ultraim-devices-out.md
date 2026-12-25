- **UltraIM: a device taken out of an account, and the spare key** (plug-in
  interface 21). `UltraIM_RemoveDevice` (on the main device, optionally
  asking the device to erase its history), `UltraIM_LeaveDevice` (a linked
  device signs itself out), `UltraIM_LogOutDevice` (any device has another
  logged out at the service at once, confirmed by the owner through a link
  e-mailed to them), `UltraIM_LetDeviceBackIn` and `UltraIM_AskBackIn`;
  `UltraIM_MakeSpareKey`, `UltraIM_GiveSpareKey`, `UltraIM_BecomeMainDevice`
  and `UltraIM_DeleteSpareKey`: a copy of the account's key that only a
  passphrase of six random words opens, kept by one linked device, which
  becomes the main device with it. `UltraIM_GetDeviceSafety` says what the
  device at hand can do; `UltraIMDevice::isLoggedOut` and `keepsSpareKey`;
  the `AccountGone` event when the account is on a device no more.
  Implemented by ChatCube Direct (relay 1.13 for the logout).
