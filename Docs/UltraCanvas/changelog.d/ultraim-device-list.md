- **UltraIM, ChatCube Direct: every device has a key of its own, and an ID's
  devices are a list the ID signs** (`DirectDevices.h`, `DirectOwnDevices.cpp`;
  the design: `Docs/Research/ChatCubeMultiDeviceDesignProposal.md`). A log like
  a group's member list - `main`, `add`, `remove`, `leave` - begun at sign-in
  with this device as the main one, kept in the record and in step with the
  relay's copy. `DirectProvider::GetDeviceId`, `GetOwnDevices`. The
  plug-in interface is unchanged; nothing is sealed for a device yet.
- **ChatCube relay 1.10.0:** `GET` / `POST /v1/devices`,
  `GET /v1/users/{id}/devices`, the `devices.update` push,
  `CHATCUBE_RELAY_MAX_DEVICES`; database schema 9.
