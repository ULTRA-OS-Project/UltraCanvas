# UltraCanvas/Plugins/UltraIM/direct/DirectCalls.cpp

- **0.3.0** (2026-12-24) a call is with one device of the other person (see DirectCalls.h)
- **0.2.3** the callee's other ChatCubes stop ringing ("answered elsewhere" / "declined elsewhere") once one of them answers or declines: a hangup naming that one
- **0.2.2** a video call the callee cannot show video in becomes a voice call; early network candidates kept until the offer or answer is set (SetRemote); "no TURN server" said when a call cannot connect without one
- **0.2.1** SetScreenShare while sharing only changes the size: the other side is not told again
- **0.2.0** sharing the screen: SetScreenShare, SendScreenFrame, "share" in the invite and the accept
- **0.1.0**
