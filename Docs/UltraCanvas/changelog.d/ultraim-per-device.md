- **UltraIM, ChatCube Direct: everything is a device's** (step 1b of
  `Docs/Research/ChatCubeMultiDeviceDesignProposal.md`). The device signs in
  with its own key (`LoginToRelay`, `EnrollDevice`), publishes its own prekeys,
  and a copy is sealed for each device of its recipient, in a session between
  the two devices: the outbox and the sessions are kept by a device's address
  (`DeviceAddress`), an envelope names both devices (`fd`, `td`), and others'
  device lists are read, followed and kept (`DirectPeerDevices.cpp`,
  `DirectProvider::DevicesOf`). Nothing is sealed under the two IDs' one key
  any more; an envelope from before is asked for again. The ID's key still
  signs signalling, the local network's handshake and a group's entries. The
  plug-in interface is unchanged.
- **ChatCube relay 1.11.0:** `POST /v1/login` takes a device and its signature
  (426 `upgrade_required` without one); the queue and the keys for new
  sessions are per device; `POST /v1/devices` takes a list's first entry, and
  a new main device after a recovery (`main_token`), with nobody signed in; a
  device off the list is out at once. Database schema 10.
