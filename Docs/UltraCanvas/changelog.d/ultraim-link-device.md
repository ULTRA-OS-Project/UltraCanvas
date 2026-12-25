- **UltraIM: an account on several devices** (plug-in interface 20).
  `UltraIM_FetchDevices`, `UltraIM_RenameDevice`, `UltraIM_StartDeviceLink`,
  `UltraIM_JoinDeviceLink`, `UltraIM_ConfirmDeviceLink`,
  `UltraIM_CancelDeviceLink`, `UltraIM_GetDeviceLink`; `UltraIMDevice`,
  `UltraIMDeviceLink`, `UltraIMDeviceLinkRequest`; the `DeviceLinkChange` and
  `DevicesChange` events; `UltraIMProviderInfo::deviceLinking`; the notices
  `DeviceLinked`, `DeviceRemoved`, `MainDeviceChanged`, `DeviceListConflict`.
  A provider module has to be rebuilt.
- **ChatCube Direct: a device is linked** (step 1c of
  `Docs/Research/ChatCubeMultiDeviceDesignProposal.md`). The pairing
  (`DirectLinking.h`: a commitment, X25519, a six-digit number to compare or
  a QR code's proof, sealed frames), carried through the relay
  (`DirectLinkDevices.cpp`); a linked device knows its ID's public key alone
  (`IsLinkedDevice`) and says so where the ID's key is needed; what the owner
  writes goes to their other devices (`own` bodies, each confirmed), whom they
  let in too, and a stranger's first words are passed on by the main device.
- **ChatCube relay 1.12.0:** `POST /v1/link`, `/v1/link/join`,
  `/v1/link/{id}`, `/v1/link/{id}/close` - a pairing for linking a device;
  `GET /v1/devices` tells the owner each device's name and when it was last
  connected, `PUT /v1/devices/{device}` names one. Database schema 11.
