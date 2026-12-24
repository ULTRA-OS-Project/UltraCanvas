- **Calls connect when their signals cross.** Network candidates that arrive
  before the offer or answer (the local network and the relay carry a call's
  signals at once) are kept until it is there, instead of being dropped - the
  call no longer fails to connect then.
- **A video call to a ChatCube that cannot show video** goes on as a voice
  call, both sides told so, instead of failing.
- **A missing microphone or speaker is said in the call bar**, not only in the
  status line; "No camera" shows in every language. A call that cannot
  connect says when the relay gave no TURN server.
- **One account on several ChatCubes:** when one of them answers or declines a
  call, the others stop ringing ("answered on another device") instead of
  ringing on and then showing a missed call.
- **ChatCube relay 1.9.1:** `/healthz` says whether calls get a STUN and a
  TURN server (`"calls":{"stun":true,"turn":true}`), and the relay warns at
  start when it has no TURN server - without one, calls between two
  different networks ring, are answered and never connect.
