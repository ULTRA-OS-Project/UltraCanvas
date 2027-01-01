# UltraCanvas/Plugins/UltraIM/direct/DirectDevicesOut.cpp

- **0.4.4** (2026-12-28) NoteSkipped: what a device that is logged out was allowed of the earlier chats is forgotten
- **0.4.3** RenewSession: an ID that was deleted (OnIdDeleted), or blocked by the operator of the relay
- **0.4.2** GetDeviceSafety: isNotListedHere
- **0.4.1** a link that could not be e-mailed is an error of its own (PluginError; relay 1.16.1)
- **0.4.0** what left by an older list of devices goes to those that were linked by then as well (NoteLeftBy, SendLate)
- **0.3.0** a copy for a device that is logged out as far as is known is held back and asked about, not left out (HoldBack, AskAboutWithheld): a device that is back a moment longer misses nothing
- **0.2.0** a logout confirmed by an authenticator's code instead of the e-mailed link (relay 1.14): the main device registers one (StartLogOutCodeSetup, FinishLogOutCodeSetup, RemoveLogOutCode); LogOutDevice and AskBackIn take its code
- **0.1.0**
