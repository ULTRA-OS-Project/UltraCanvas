# UltraCanvas/Plugins/UltraIM/direct/DirectCalls.h

- **0.3.0** (2026-12-24) a call is with one device of the other person: the one that invited, or the first that answered. What follows goes to that device alone, and only its signals count (the verified sender device comes with each signal)
- **0.2.2** the callee's other ChatCubes (same account, each rung) stop ringing when one answers or declines - a hangup naming that one - instead of ringing on and showing a missed call
- **0.2.1** a video call answered by a ChatCube that cannot show video goes on as a voice call ("video" in the accept) instead of failing; network candidates that come before the offer or the answer kept until it is there; a call that cannot connect says when the relay gave no TURN server; SetVideoCapable for tests
- **0.2.0** sharing the screen: CanShareScreen, SetScreenShare, SendScreenFrame, ScreenVideoConfig; "share" in the invite and the accept, a video track in a voice call both can show it in
- **0.1.0**
