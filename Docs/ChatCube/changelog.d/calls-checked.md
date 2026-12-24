- **Calls connect when their signals cross.** Network candidates that arrive
  before the offer or answer (the local network and the relay carry a call's
  signals at once) are kept until it is there, instead of being dropped - the
  call no longer fails to connect then.
- **A video call to a ChatCube that cannot show video** goes on as a voice
  call, both sides told so, instead of failing.
- **A missing microphone or speaker is said in the call bar**, not only in the
  status line; "No camera" shows in every language. A call that cannot
  connect says when the relay gave no TURN server.
