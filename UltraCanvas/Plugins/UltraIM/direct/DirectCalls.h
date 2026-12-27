// Plugins/UltraIM/direct/DirectCalls.h
// ChatCube Direct - 1:1 voice and video calls: the invite / accept /
// reject / hang-up exchange over the provider's signalling, and one UltraRTC
// peer per call with an Opus track (and a VP8 track for video)
// Version: 0.3.0 - a call is with one device of the other person: the one that invited, or the first that
//                  answered. What follows goes to that device alone, and only its signals count (the
//                  verified sender device comes with each signal)
// Version: 0.2.2 - the callee's other ChatCubes (same account, each rung) stop ringing when one answers or
//                  declines - a hangup naming that one - instead of ringing on and showing a missed call
// Version: 0.2.1 - a video call answered by a ChatCube that cannot show video goes on as a voice call
//                  ("video" in the accept) instead of failing; network candidates that come before the
//                  offer or the answer kept until it is there; a call that cannot connect says when the
//                  relay gave no TURN server; SetVideoCapable for tests
// Version: 0.2.0 - sharing the screen: CanShareScreen, SetScreenShare, SendScreenFrame, ScreenVideoConfig;
//                  "share" in the invite and the accept, a video track in a voice call both can show it in
// Version: 0.1.0
// Last Modified: 2026-12-24
// Author: UltraCanvas Framework
#pragma once

#include "UltraIM/UltraIMTypes.h"
#include "UltraRTC/UltraRTCTypes.h"

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace UltraIMDirect {

struct CallTimings {
    int64_t ringTimeoutMs = 45000;      // unanswered by then: "no answer" / "missed"
    int64_t connectTimeoutMs = 20000;   // answered but no media by then: failed
};

// Signalling (all signed by the provider, session = the call id):
//   call-invite  {"video":true}    caller -> callee
//   call-accept  {"camera":true}   callee -> caller; the caller then offers
//                {"video":false}   ... a video call taken as a voice call: the
//                                  callee's ChatCube cannot show video (an older
//                                  one says nothing: it can)
//   call-reject  {"reason":"..."}  callee -> caller ("declined", "busy")
//                accept and reject carry {"device":"..."}: which of the callee's
//                ChatCubes (one account can have several, each rung) it was
//   hangup       {"by":"...","answered":true}  caller -> callee: one of its
//                ChatCubes answered (or declined); the others stop ringing, the
//                one named goes on (a hangup: every relay forwards it, and an
//                older ChatCube stops too)
//   call-update  {"camera":false}  either side: its camera went off / on
//   offer / answer / ice           the media peer, as for a chat link
//   hangup                         either side, in any state
// The invite, a call given up while it rings, and the hangup that names who
// took it go to the person - every device of theirs. Everything else goes to
// the one device the call is with (sendSignal's `to` is then that device's
// address), and a signal for the call from another device is not heard.
class CallManager {
public:
    // false: the signal could not be sent (the relay socket is down). `to`
    // is a person - every device of theirs - or one device's address.
    std::function<bool(const std::string& to, const std::string& kind,
                       const std::string& session, const std::string& data)> sendSignal;
    std::function<void(const UltraIMEvent& event)> emit;

    void SetProviderId(const std::string& providerId);
    void SetLocalUserId(const std::string& userId);
    void SetIceServers(const std::vector<UltraRtcIceServer>& servers);
    void SetTimings(const CallTimings& timings);
    // false: a call does not open the microphone and speaker (tests feed
    // and read the track themselves).
    void SetUseDevices(bool useDevices);
    void SetVideoConfig(const UltraRtcVideoConfig& config);
    // Whether this side can send and show video (a VP8 codec): by default
    // what UltraRTC says; tests set it, both sides being one process.
    void SetVideoCapable(bool capable);

    static bool IsCallSession(const std::string& session);

    UltraIMResult Start(const std::string& peerId, bool video, std::string& outCallId);
    // camera: whether our camera goes on in a video call.
    UltraIMResult Accept(const std::string& callId, bool camera);
    // Hangs up, cancels or declines, whatever the call's state.
    UltraIMResult End(const std::string& callId);
    UltraIMResult SetMuted(const std::string& callId, bool muted);
    UltraIMResult SetCamera(const std::string& callId, bool on);
    UltraIMResult SetVideoSinks(const std::string& callId, UltraIMVideoFrameCallback remote,
                                UltraIMVideoFrameCallback local);
    // Sharing the screen: a video call, or a voice call both sides said they
    // can show a screen in ("share" in the invite and the accept - an older
    // ChatCube says nothing, and its voice calls stay as they were). On, the
    // video track sends the pictures of SendScreenFrame at a size fitted to
    // width x height instead of the camera's; off, the camera's again.
    bool CanShareScreen(const std::string& callId);
    UltraIMResult SetScreenShare(const std::string& callId, bool on, int width, int height);
    UltraIMResult SendScreenFrame(const std::string& callId, const uint8_t* rgba, int width, int height);
    // What a shared area of width x height is sent as: at most 1920 x 1080,
    // its proportions kept, never enlarged; 10 pictures a second, the bit
    // rate after the size.
    static UltraRtcVideoConfig ScreenVideoConfig(int width, int height);
    bool InCall();

    // `fromDevice`: the device of `from` that sent it, as the provider
    // verified it ("": not known - the call is then with the person).
    void HandleSignal(const std::string& from, const std::string& kind,
                      const std::string& session, const std::string& data,
                      const std::string& fromDevice = std::string());
    // The relay could not reach the other side.
    void HandleUndeliverable(const std::string& to, const std::string& session);
    void ExpireStale(int64_t nowMs);
    // Signing out: every call ends at once.
    void EndAll(const std::string& reason);

    // The call's tracks (UltraRtcInvalidHandle before the media peer exists,
    // or for the video track of a voice call).
    UltraRtcHandle GetAudioTrack(const std::string& callId);
    UltraRtcHandle GetVideoTrack(const std::string& callId);

private:
    // Where a call's pictures go. Called under its own lock, so replacing a
    // sink waits for a call in progress to finish.
    struct VideoSinks {
        std::mutex mutex;
        UltraIMVideoFrameCallback remote;
        UltraIMVideoFrameCallback local;
    };

    struct Call {
        std::string      id;
        std::string      peerId;
        std::string      peerDevice;        // the device of theirs the call is with ("": not settled yet)
        bool             outgoing = false;
        bool             video = false;
        UltraIMCallState state = UltraIMCallState::Ringing;
        int64_t          sinceMs = 0;       // when the state was entered
        UltraRtcHandle   peer = UltraRtcInvalidHandle;
        UltraRtcHandle   track = UltraRtcInvalidHandle;
        UltraRtcHandle   videoTrack = UltraRtcInvalidHandle;
        bool             muted = false;
        bool             cameraOn = false;
        bool             peerShows = false;     // its invite or accept said "share"
        bool             shareTrack = false;    // a voice call with a video track for a screen
        bool             sharing = false;       // our screen goes out
        UltraRtcVideoConfig shareConfig;
        int64_t          lostAtMs = 0;      // the media connection dropped (0: it did not)
        // The other side's network candidates that came before its offer or
        // answer (they can overtake it: the local network and the relay are
        // two ways), handed to the peer once the description is set
        bool             remoteSet = false;
        std::string      device;            // the callee's: this ChatCube's mark in its accept or reject
        std::vector<std::pair<std::string, std::string>> earlyCandidates;   // candidate, mid
        std::shared_ptr<VideoSinks> sinks = std::make_shared<VideoSinks>();
    };

    // Creates the media peer and its audio track; `offer` produces our offer.
    bool StartMedia(const std::string& callId, bool offer);
    void OnPeerEvent(const std::string& callId, const UltraRtcPeerEvent& event);
    void SetState(const std::string& callId, UltraIMCallState state, const std::string& reason = std::string());
    // Ends the call: closes its peer, emits the final state, forgets it.
    void Finish(const std::string& callId, UltraIMCallState state, const std::string& reason,
                const char* signalKind = nullptr, const std::string& signalData = std::string());
    void EmitState(const Call& call, const std::string& reason);
    void EmitMedia(const Call& call, bool remotePictures, bool remoteScreen = false);
    // Starts our camera on the call's video track (devices in use, camera on).
    void StartCamera(const std::string& callId);
    bool Signal(const std::string& to, const char* kind, const std::string& session,
                const std::string& data = std::string());
    // Where what follows in a call goes: the device it is with, or the person while there is none.
    static std::string Target(const Call& call);

    std::mutex mutex_;
    std::string providerId_;
    std::string localUserId_;
    std::vector<UltraRtcIceServer> iceServers_;
    CallTimings timings_;
    bool useDevices_ = true;
    UltraRtcVideoConfig videoConfig_;
    int videoCapable_ = -1;                 // -1: UltraRTC decides; 0 / 1: SetVideoCapable
    bool CanVideo();                        // under mutex_
    bool HasTurnServer();                   // under mutex_: a TURN server among the ICE servers
    void SetRemote(const std::string& callId, UltraRtcHandle peer, UltraRtcSdpType type, const std::string& sdp);
    std::map<std::string, Call> calls_;     // call id -> call
};

} // namespace UltraIMDirect
