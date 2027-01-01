# UltraCanvas/Plugins/UltraIM/direct/DirectGroups.cpp

- **0.2.0** (2026-12-25) a linked device makes a group and changes who is in it: it signs the entry with its own key, and shows the ID's certificate for it (SignRosterEntry); with a relay before 1.14 it says that this is the main device's there
- **0.1.2** a chat with one person that is deleted is deleted on the owner's other devices too (LeaveConversation, TellOwnDevicesGone)
- **0.1.1** a linked device signs no entry of a group's list: it says so (MainDeviceOnly); the notices about a contact's devices
- **0.1.0** (the code was DirectProvider.cpp's until its 0.2.0)
