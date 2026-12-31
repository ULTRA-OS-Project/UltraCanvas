# UltraRTC — real-time communication

WebRTC behind an UltraCanvas-owned API: peer connections, data channels,
audio and video calls, as `UltraRtc_*` free functions with opaque
`UltraRtcHandle`s and an `UltraRtcResult` from every call. First user:
ChatCube Direct, for peer-to-peer chat and calls. Design:
[`Docs/Research/UltraRTCDesignProposal.md`](../../Research/UltraRTCDesignProposal.md);
engine choice and phases: [`Docs/Research/ChatCubeDirectPlan.md`](../../Research/ChatCubeDirectPlan.md).

| | |
|---|---|
| Headers | `<UltraRTC/UltraRTC.h>` (umbrella), `UltraRTCTypes.h`, `UltraRTCCore.h` |
| Sources | `UltraCanvas/core/UltraRTC/` (`UltraRTCEngine.cpp`; `UltraRTCStub.cpp` without an engine) |
| Target | `UltraRTC` (archive `uc-rtc`, absorbed into the shared core) |
| Option | `ULTRACANVAS_ENABLE_ULTRARTC` (ON) |
| Engine | libdatachannel 0.24.6 + libjuice, usrsctp, libsrtp, plog — vendored, `UltraCanvas/third_party/libdatachannel/` |
| Needs | OpenSSL (the engine's DTLS). Without it the module builds and every call answers `Unsupported`. Audio also needs libopus (pkg-config `opus`); without it `caps.audio` is false and `UltraRtc_AddAudioTrack` answers `Unsupported`. Video needs FFmpeg's libavcodec and libswscale (VideoFX's dependency) with a VP8 encoder (libvpx); without them `caps.video` is false |
| Tests | `Tests/UltraRTC` (`-DULTRACANVAS_BUILD_ULTRARTC_TESTS=ON`, binary `UltraRTCTests`) |
| Status report | `UltraRtcApiStatus` (same option): WORKING / IMPLEMENTED / NOT IMPLEMENTED / BROKEN per function, for this build on this machine — [`ApiStatus.md`](ApiStatus.md) |

## Rules

- **SDP and candidates pass through untouched.** Send the `sdp` of a
  `LocalDescription` event and the `candidate` / `sdpMid` of an
  `IceCandidate` event to the other side over your signalling channel as
  they are; hand what arrives to `UltraRtc_SetRemoteDescription` and
  `UltraRtc_AddIceCandidate` as it is.
- **DTLS is always on.** The remote certificate is checked against the
  fingerprint in the remote SDP, so a signalling channel that authenticates
  the SDP (ChatCube signs it with the user's identity key) authenticates the
  link end to end; a relay in the middle cannot substitute itself.
- **No engine type in a public header.** The engine can be replaced (the
  proposal's Rust tier) without touching a caller.
- **Nothing on stdout.** The engine's warnings are written to stderr, one
  line each, starting `UltraRTC engine warning:`. A command-line program
  that prints a report or speaks a protocol on stdout is not disturbed.
- **Threading:** the engine runs its own threads. Events go through the
  dispatcher installed with `UltraRtc_SetEventDispatcher`; without one they
  run on an engine thread and must not block. Every function may be called
  from any thread, also from inside an event callback (closing a peer from
  its own callback included). Events queued for a peer that was closed are
  dropped.

## What this build can do

```cpp
std::string version = UltraRtc_GetVersion();        // the API's version, "0.5.0"; engine or not
UltraRtcCapabilities caps = UltraRtc_GetCapabilities();
if (!caps.available) { /* no engine in this build: every call answers Unsupported */ }
// caps.engine "libdatachannel 0.24.6"; caps.dataChannels, caps.audio (Opus), caps.video (VP8)
```

`UltraRtc_GetVersion` is the version of the `UltraRtc_*` surface, not of the
engine behind it, and answers before `UltraRtc_Initialize` and in a build
without an engine. To see what each function does on a given machine — a
build without Opus, a host without a camera — run
[`UltraRtcApiStatus`](ApiStatus.md).

## Connecting two peers

```cpp
UltraRtc_Initialize();

UltraRtcPeerConfig config;
config.iceServers = {{"stun:stun.example.org:3478"},
                     {"turn:turn.example.org:3478", "user", "secret"}};

UltraRtcHandle peer;
UltraRtc_CreatePeer(config, [&](const UltraRtcPeerEvent& e) {
    switch (e.type) {
        case UltraRtcPeerEventType::LocalDescription: Signal("sdp", e.sdpType, e.sdp); break;
        case UltraRtcPeerEventType::IceCandidate:     Signal("ice", e.candidate, e.sdpMid); break;
        case UltraRtcPeerEventType::DataChannel:      remoteChannel = e.channel; break;   // the other side opened one
        case UltraRtcPeerEventType::DataChannelOpen:  /* ready */ break;
        case UltraRtcPeerEventType::DataChannelMessage: Show(e.isBinary ? Decode(e.binary) : e.text); break;
        default: break;
    }
}, peer);

// The caller opens a channel; with autoNegotiation (the default) that
// produces the offer as a LocalDescription event.
UltraRtcHandle channel;
UltraRtc_CreateDataChannel(peer, "chat", UltraRtcDataChannelInit(), channel);

// What the signalling channel delivers from the other side:
UltraRtc_SetRemoteDescription(peer, type, sdp);   // a remote offer produces our answer
UltraRtc_AddIceCandidate(peer, candidate, sdpMid);

UltraRtc_DataChannelSendText(channel, "hello");
UltraRtc_ClosePeer(peer);
UltraRtc_Shutdown();
```

<!-- doc-check: void Signal(const char* kind, UltraRtcSdpType type, const std::string& sdp); void Signal(const char* kind, const std::string& candidate, const std::string& mid); std::string Decode(const std::vector<uint8_t>& bytes); void Show(const std::string& text); UltraRtcHandle remoteChannel; -->
`Signal` stands for the application's own signalling channel - whatever
carries the offer, the answer and the candidates to the other side - and
`Decode` and `Show` for what it does with a message.

With `autoNegotiation = false` call `UltraRtc_SetLocalDescription(peer)`
yourself once the channels are added and after each remote offer.

## Audio

An audio track is Opus at 48 kHz, mono, 20 ms frames, with in-band FEC: a
lost packet is rebuilt from the next one where it can be, and concealed
otherwise. Both sides add the track, with the same mid, before the offer is
made (and before the remote offer is applied), so the two share one
send-and-receive m-line. Media alone does not trigger auto-negotiation: the
caller asks with `UltraRtc_SetLocalDescription(peer, Offer)`; the answer
follows by itself.

```cpp
UltraRtcHandle track = UltraRtcInvalidHandle;
UltraRtc_AddAudioTrack(peer, "audio", UltraRtcDirection::SendRecv, track);
UltraRtc_SetLocalDescription(peer, UltraRtcSdpType::Offer);   // the caller only

// On the TrackOpen event for `track`: the microphone and the speaker.
UltraRtc_StartMicrophone(track);       // "" = the preferred device, else the system's default
UltraRtc_StartPlayback(track);
UltraRtc_SetTrackEnabled(track, false);   // mute
```

Which devices: an application that lets its user choose says so once, for
the whole program, and every call follows - also one that is going on:

```cpp
UltraRtcDevices devices;                       // "" = the system's default
devices.microphone = "in:alsa_input.usb-headset";     // ids as UltraCanvasAudioDevices lists them
devices.speaker    = "out:alsa_output.usb-headset";
devices.camera     = "/dev/video2";                   // as UltraCanvasVideoDevices::ListCameras
devices.microphoneName = "USB headset";        // the names they are listed with (may stay empty)
devices.speakerName    = "USB headset";
devices.cameraName     = "Webcam";
UltraRtcDevicesMoved moved = UltraRtc_SetPreferredDevices(devices);
if (moved.microphone == UltraRtcDeviceMove::Lost) { /* a call goes on, and nobody hears us */ }
```

A Start call with `deviceId` `""` opens the preferred device - the one with
that id, else the one with that name: the system may have given it another id
since (ALSA numbers its sound cards, and Linux its cameras, as they come) -
and the system's default where none is preferred or the preferred one will not
open (unplugged since it was chosen). A microphone, playback or camera that
was started with `""` is closed and opened on the new choice when it changes,
so a call in progress moves with it. That holds until it is stopped: also for
one whose Start call failed, or that found no device at an earlier choice -
setting the same choice again tries just these, and a device that went silent
when it was unplugged (plugged in by now).
`UltraRtc_SetPreferredDevices` answers what became of each kind of device in
use:

| `UltraRtcDeviceMove` | |
|---|---|
| `NotInUse` | no track wanted one, or the one in use is the choice already |
| `Moved` | the chosen device is in use |
| `FellBack` | it would not open: the system's default is in use |
| `Kept` | neither opened: the one before goes on |
| `Lost` | nothing opened: the track is without one, until a later call finds one |

It waits for the devices it opens. `UltraRtc_GetPreferredDevices` reads the
choice back; it is kept before `UltraRtc_Initialize`, across
`UltraRtc_Shutdown` and in a build without an engine. A `deviceId` given
outright is opened as given, and fails when it is not there.

A headset unplugged during a call ends nothing and answers no error: the
sound just stops. Ask once a second or so, and say it:

```cpp
UltraRtcSilentDevices silent = UltraRtc_GetSilentDevices();
if (silent.microphone) { /* nobody hears us any more */ }
if (silent.speaker)    { /* we hear nothing any more */ }
UltraRtc_SetPreferredDevices(UltraRtc_GetPreferredDevices());   // look again: it is back, or the default
```

It is told from the sound, two seconds after the last: a microphone delivers
in a quiet room too, and a speaker takes what is pushed - so one is missed
only while the other side is heard. Where the system moves the sound to
another device by itself (one that was opened as the system's default), it
goes on, and nothing is silent.

`UltraRtc_SendAudioFrame` / `UltraRtc_SetAudioFrameCallback` feed and read
the track directly (tests, an application with its own audio): PCM of any
length goes in, decoded 20 ms frames come out on a media thread. The devices
are the framework's audio backend - `UltraCanvasAudioRecorder` in live mode
for the microphone, `UltraCanvasAudioPlayer`'s push sink for the speaker,
which drops the oldest audio when more than 120 ms piles up, keeping the
delay of a call short. A device that cannot be opened makes the Start call
fail; the track still carries the other direction. Closing the peer stops
both devices.

## Video

A video track is VP8: libvpx through FFmpeg's libavcodec in its real-time
mode (no frame lag, no B-frames, a key frame at least every 3 s), decoded by
FFmpeg's own VP8 decoder, pictures scaled and converted by libswscale. The
RTP payload format (RFC 7741) is UltraRTC's own - libdatachannel has
packetizers for H.264, H.265 and AV1 only. Pictures go in and come out as
RGBA. `UltraRtcVideoConfig` sets what is sent: the size (pictures of
another size are scaled to it), the frame rate (faster pictures are
dropped) and the bit rate. As with audio, both sides add the track with the
same mid before the offer.

```cpp
UltraRtcVideoConfig video;          // 640 x 480, 24 fps, 700 kbit/s
UltraRtcHandle track = UltraRtcInvalidHandle;
UltraRtc_AddVideoTrack(peer, "video", UltraRtcDirection::SendRecv, video, track);

// What arrives, decoded, on a media thread - into a tile, which takes
// pictures from any thread (UltraCanvasVideoTile):
UltraRtc_SetVideoFrameCallback(track, [](const UltraRtcVideoFrame& frame) {
    (void)frame;    // remoteTile->PushFrame(frame.rgba.data(), frame.width, frame.height);
});
// On TrackOpen: the camera, with its pictures for the self view.
UltraRtc_StartCamera(track, "", [](const UltraRtcVideoFrame& frame) {
    (void)frame;    // selfTile->PushFrame(frame.rgba.data(), frame.width, frame.height);
});
UltraRtc_SetTrackEnabled(track, false);    // camera off: nothing is sent
```

Loss: a frame with a packet missing is dropped by the depacketizer, and the
receiver shows nothing more until a key frame arrives - it asks for one with
an RTCP PLI (at most every 300 ms), which the sender answers with its next
picture. Re-enabling a track starts it with a key frame too.
`UltraRtc_SendVideoFrame` feeds a track directly (tests, an application with
its own pictures). `UltraRtc_SetVideoConfig` changes what a track sends during
the call - its size, frame rate and bit rate: the encoder starts again at the
new size with a key frame, and the receiver's pictures change size with it,
with nothing negotiated (ChatCube sends a shared screen this way, sharper and
fewer pictures a second than its camera). The camera is the framework's video capture -
`UltraCanvasVideoRecorder`'s live preview with nothing recorded (GStreamer
on Linux, Media Foundation, AVFoundation, Android); a camera that cannot be
opened makes `UltraRtc_StartCamera` fail, and the track still receives.

## Status

Phase 1 implemented: peers, ICE servers (STUN / TURN / TURNS), transport
policy, port range, the W3C state machines as events, data channels (ordered
or not, reliable or partially reliable, negotiated ids), text and binary
messages. Phase 2 implemented: Opus audio tracks, the microphone and the
speaker. Phase 3 implemented: VP8 video tracks, the camera, key-frame
recovery after loss; pictures shown with `UltraCanvasVideoTile`. Not yet:
bandwidth estimation (the bit rate is fixed), NACK retransmission requests
from the receiving side, simulcast. Known limit: the miniaudio backend
opens the default devices whatever `deviceId` says.
