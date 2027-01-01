- **UltraIM: the history from another device is the owner's to give**
  (plug-in interface 32). `UltraIMHistoryState::asks` lists the account's
  devices that ask this one for the messages from before they were linked
  and wait (`UltraIMHistoryAsk`), `UltraIM_AnswerHistoryAsk` is the owner's
  answer, and on the device that asked `awaitsApproval`, `approvalDeviceId`
  and `refused` say where that stands. ChatCube Direct gives what was
  written since a device was linked whenever it asks, and what was written
  before unasked only on the main device, to a device it linked a moment
  ago - see `Docs/Modules/UltraIM/README.md`.
