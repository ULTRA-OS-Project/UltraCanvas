// Plugins/UltraIM/direct/DirectCalls.cpp
// ChatCube Direct - 1:1 voice and video calls
// Version: 0.3.0 - a call is with one device of the other person (see DirectCalls.h)
// Version: 0.2.3 - the callee's other ChatCubes stop ringing ("answered elsewhere" / "declined
//                  elsewhere") once one of them answers or declines: a hangup naming that one
// Version: 0.2.2 - a video call the callee cannot show video in becomes a voice call; early network
//                  candidates kept until the offer or answer is set (SetRemote); "no TURN server" said
//                  when a call cannot connect without one
// Version: 0.2.1 - SetScreenShare while sharing only changes the size: the other side is not told again
// Version: 0.2.0 - sharing the screen: SetScreenShare, SendScreenFrame, "share" in the invite and the accept
// Version: 0.1.0
// Last Modified: 2026-12-24
// Author: UltraCanvas Framework

#include "DirectCalls.h"

#include "DirectDevices.h"

#include "DataFormats/UltraCanvasJSON.h"
#include "UltraIM/UltraIMCore.h"
#include "UltraRTC/UltraRTCCore.h"

#include <algorithm>
#include <chrono>

namespace UltraIMDirect {

using UltraCanvas::JSONValue;

namespace {

const char* const kCallPrefix = "call:";
const char* const kAudioMid = "audio";
const char* const kVideoMid = "video";

// A hang-up travels through the relay, the closing connection directly, so
// the close usually arrives first: a dropped connection waits this long for
// the hang-up that explains it before the call counts as lost.
constexpr int64_t kLostGraceMs = 1500;

// Candidates kept before the offer or answer: more than any network gives.
constexpr size_t kMaxEarlyCandidates = 64;

int64_t NowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::system_clock::now().time_since_epoch()).count();
}

bool IsFinal(UltraIMCallState state) {
    return state == UltraIMCallState::Ended || state == UltraIMCallState::Failed;
}

UltraIMResult NoSuchCall() {
    return UltraIMResult::Error(UltraIMResultCode::NotFound, "There is no such call");
}

} // namespace

void CallManager::SetProviderId(const std::string& providerId) {
    std::lock_guard<std::mutex> lock(mutex_);
    providerId_ = providerId;
}

void CallManager::SetLocalUserId(const std::string& userId) {
    std::lock_guard<std::mutex> lock(mutex_);
    localUserId_ = userId;
}

void CallManager::SetIceServers(const std::vector<UltraRtcIceServer>& servers) {
    std::lock_guard<std::mutex> lock(mutex_);
    iceServers_ = servers;
}

void CallManager::SetTimings(const CallTimings& timings) {
    std::lock_guard<std::mutex> lock(mutex_);
    timings_ = timings;
}

void CallManager::SetVideoConfig(const UltraRtcVideoConfig& config) {
    std::lock_guard<std::mutex> lock(mutex_);
    videoConfig_ = config;
}

void CallManager::SetVideoCapable(bool capable) {
    std::lock_guard<std::mutex> lock(mutex_);
    videoCapable_ = capable ? 1 : 0;
}

bool CallManager::CanVideo() {
    return videoCapable_ < 0 ? UltraRtc_GetCapabilities().video : videoCapable_ == 1;
}

bool CallManager::HasTurnServer() {
    for (const UltraRtcIceServer& server : iceServers_)
        if (server.url.rfind("turn:", 0) == 0 || server.url.rfind("turns:", 0) == 0) return true;
    return false;
}

void CallManager::SetUseDevices(bool useDevices) {
    std::lock_guard<std::mutex> lock(mutex_);
    useDevices_ = useDevices;
}

bool CallManager::IsCallSession(const std::string& session) {
    return session.rfind(kCallPrefix, 0) == 0;
}

bool CallManager::InCall() {
    std::lock_guard<std::mutex> lock(mutex_);
    return !calls_.empty();
}

UltraRtcHandle CallManager::GetVideoTrack(const std::string& callId) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = calls_.find(callId);
    return it == calls_.end() ? UltraRtcInvalidHandle : it->second.videoTrack;
}

void CallManager::EmitMedia(const Call& call, bool remotePictures, bool remoteScreen) {
    if (!emit) return;
    UltraIMEvent event;
    event.type = UltraIMEventType::CallMediaChange;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        event.providerId = providerId_;
    }
    event.callId = call.id;
    event.conversationId = call.peerId;
    event.contactId = call.peerId;
    event.isVideo = remotePictures;
    event.isScreenShare = remoteScreen;
    event.callState = call.state;
    emit(event);
}

UltraRtcHandle CallManager::GetAudioTrack(const std::string& callId) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = calls_.find(callId);
    return it == calls_.end() ? UltraRtcInvalidHandle : it->second.track;
}

bool CallManager::Signal(const std::string& to, const char* kind, const std::string& session,
                         const std::string& data) {
    return sendSignal && sendSignal(to, kind, session, data);
}

std::string CallManager::Target(const Call& call) {
    return call.peerDevice.empty() ? call.peerId : DeviceAddress(call.peerId, call.peerDevice);
}

void CallManager::EmitState(const Call& call, const std::string& reason) {
    if (!emit) return;
    UltraIMEvent event;
    event.type = UltraIMEventType::CallStateChange;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        event.providerId = providerId_;
    }
    event.callId = call.id;
    event.conversationId = call.peerId;
    event.contactId = call.peerId;
    event.isVideo = call.video;
    event.callState = call.state;
    event.errorText = reason;
    emit(event);
}

void CallManager::SetState(const std::string& callId, UltraIMCallState state, const std::string& reason) {
    Call copy;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = calls_.find(callId);
        if (it == calls_.end() || it->second.state == state) return;
        it->second.state = state;
        it->second.sinceMs = NowMs();
        copy = it->second;
    }
    EmitState(copy, reason);
}

void CallManager::Finish(const std::string& callId, UltraIMCallState state, const std::string& reason,
                         const char* signalKind, const std::string& signalData) {
    Call copy;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = calls_.find(callId);
        if (it == calls_.end()) return;
        copy = it->second;
        calls_.erase(it);
    }
    // (A call still ringing out is with nobody yet: every device of theirs hears that it is over.)
    if (signalKind) Signal(Target(copy), signalKind, copy.id, signalData);
    // Closing the peer stops its microphone and speaker too.
    if (copy.peer != UltraRtcInvalidHandle) UltraRtc_ClosePeer(copy.peer);
    copy.state = state;
    EmitState(copy, reason);
}

// ============================================================================
// PLACING, ANSWERING, ENDING
// ============================================================================

UltraIMResult CallManager::Start(const std::string& peerId, bool video, std::string& outCallId) {
    outCallId.clear();
    Call call;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (localUserId_.empty())
            return UltraIMResult::Error(UltraIMResultCode::NotAuthenticated, "Not signed in");
        if (!calls_.empty())
            return UltraIMResult::Error(UltraIMResultCode::InvalidState, "Another call is in progress");
        call.id = std::string(kCallPrefix) + UltraIM_NewClientMessageId();
        call.peerId = peerId;
        call.outgoing = true;
        call.video = video;
        call.cameraOn = video;
        call.sinceMs = NowMs();
        calls_[call.id] = call;
    }
    outCallId = call.id;
    JSONValue invite = JSONValue::MakeObject();
    invite.Set("video", JSONValue(video));
    // We can show the other side's screen (and send ours) - in a voice call too.
    bool canVideo = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        canVideo = CanVideo();
    }
    invite.Set("share", JSONValue(canVideo));
    if (!Signal(peerId, "call-invite", call.id, UltraCanvas::JSON::Serialize(invite))) {
        std::lock_guard<std::mutex> lock(mutex_);
        calls_.erase(call.id);
        outCallId.clear();
        return UltraIMResult::Error(UltraIMResultCode::NotConnected, "Not connected to the relay");
    }
    EmitState(call, std::string());     // Ringing
    return UltraIMResult::Ok();
}

UltraIMResult CallManager::Accept(const std::string& callId, bool camera) {
    std::string peerId;
    std::string device;
    bool video = false;
    bool canVideo = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = calls_.find(callId);
        if (it == calls_.end()) return NoSuchCall();
        if (it->second.outgoing || it->second.state != UltraIMCallState::Ringing)
            return UltraIMResult::Error(UltraIMResultCode::InvalidState, "The call is not ringing here");
        peerId = Target(it->second);        // the device that invited
        canVideo = CanVideo();
        // A video call we cannot show video in (no VP8 codec here): taken as
        // a voice call, and the caller told so, rather than failing.
        if (it->second.video && !canVideo) it->second.video = false;
        video = it->second.video;
        it->second.cameraOn = it->second.video && camera;
        camera = it->second.cameraOn;
        // Both can show a screen: a voice call gets a video track for one.
        it->second.shareTrack = !it->second.video && it->second.peerShows && canVideo;
        it->second.device = UltraIM_NewClientMessageId();
        device = it->second.device;
    }
    // The peer exists before the caller's offer can arrive.
    if (!StartMedia(callId, false)) {
        Finish(callId, UltraIMCallState::Failed, "The call could not be set up", "hangup");
        return UltraIMResult::Error(UltraIMResultCode::PluginError, "The call could not be set up");
    }
    SetState(callId, UltraIMCallState::Connecting);
    JSONValue accept = JSONValue::MakeObject();
    accept.Set("camera", JSONValue(camera));
    accept.Set("video", JSONValue(video));
    accept.Set("device", JSONValue(device));
    accept.Set("share", JSONValue(canVideo));
    Signal(peerId, "call-accept", callId, UltraCanvas::JSON::Serialize(accept));
    return UltraIMResult::Ok();
}

UltraIMResult CallManager::End(const std::string& callId) {
    bool declining = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = calls_.find(callId);
        if (it == calls_.end()) return NoSuchCall();
        declining = !it->second.outgoing && it->second.state == UltraIMCallState::Ringing;
    }
    if (declining) {
        JSONValue reject = JSONValue::MakeObject();
        reject.Set("reason", JSONValue("declined"));
        reject.Set("device", JSONValue(UltraIM_NewClientMessageId()));
        Finish(callId, UltraIMCallState::Ended, "declined", "call-reject", UltraCanvas::JSON::Serialize(reject));
    } else {
        Finish(callId, UltraIMCallState::Ended, std::string(), "hangup");
    }
    return UltraIMResult::Ok();
}

UltraIMResult CallManager::SetMuted(const std::string& callId, bool muted) {
    UltraRtcHandle track = UltraRtcInvalidHandle;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = calls_.find(callId);
        if (it == calls_.end()) return NoSuchCall();
        it->second.muted = muted;
        track = it->second.track;
    }
    if (track != UltraRtcInvalidHandle) UltraRtc_SetTrackEnabled(track, !muted);
    return UltraIMResult::Ok();
}

UltraIMResult CallManager::SetCamera(const std::string& callId, bool on) {
    std::string peerId;
    UltraRtcHandle videoTrack = UltraRtcInvalidHandle;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = calls_.find(callId);
        if (it == calls_.end()) return NoSuchCall();
        if (!it->second.video)
            return UltraIMResult::Error(UltraIMResultCode::InvalidState, "This is a voice call");
        if (it->second.cameraOn == on) return UltraIMResult::Ok();
        it->second.cameraOn = on;
        // The screen goes out meanwhile: the camera's turn comes when it stops.
        if (it->second.sharing) return UltraIMResult::Ok();
        peerId = Target(it->second);
        videoTrack = it->second.videoTrack;
    }
    if (videoTrack != UltraRtcInvalidHandle) {
        UltraRtc_SetTrackEnabled(videoTrack, on);
        if (on && UltraRtc_IsTrackOpen(videoTrack)) StartCamera(callId);
        if (!on) UltraRtc_StopCamera(videoTrack);
    }
    JSONValue update = JSONValue::MakeObject();
    update.Set("camera", JSONValue(on));
    Signal(peerId, "call-update", callId, UltraCanvas::JSON::Serialize(update));
    return UltraIMResult::Ok();
}

UltraIMResult CallManager::SetVideoSinks(const std::string& callId, UltraIMVideoFrameCallback remote,
                                         UltraIMVideoFrameCallback local) {
    std::shared_ptr<VideoSinks> sinks;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = calls_.find(callId);
        if (it == calls_.end()) return NoSuchCall();
        sinks = it->second.sinks;
    }
    std::lock_guard<std::mutex> lock(sinks->mutex);     // waits for a picture being handed over
    sinks->remote = std::move(remote);
    sinks->local = std::move(local);
    return UltraIMResult::Ok();
}

UltraRtcVideoConfig CallManager::ScreenVideoConfig(int width, int height) {
    constexpr int kMaxWidth = 1920;
    constexpr int kMaxHeight = 1080;
    UltraRtcVideoConfig config;
    width = std::max(width, 16);
    height = std::max(height, 16);
    const double scale = std::min({1.0, static_cast<double>(kMaxWidth) / width, static_cast<double>(kMaxHeight) / height});
    config.width = std::max(16, static_cast<int>(width * scale) & ~1);
    config.height = std::max(16, static_cast<int>(height * scale) & ~1);
    // Text wants few, sharp pictures: 10 a second, 2.5 Mbit/s for 1080p.
    config.fps = 10;
    const double share = static_cast<double>(config.width) * config.height / (1920.0 * 1080.0);
    config.bitrateKbps = std::clamp(static_cast<int>(2500.0 * share), 400, 2500);
    return config;
}

bool CallManager::CanShareScreen(const std::string& callId) {
    if (!UltraRtc_GetCapabilities().video) return false;
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = calls_.find(callId);
    return it != calls_.end() && !IsFinal(it->second.state) && (it->second.video || it->second.shareTrack);
}

UltraIMResult CallManager::SetScreenShare(const std::string& callId, bool on, int width, int height) {
    if (on && (width < 2 || height < 2))
        return UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "Nothing to share");
    std::string peerId;
    UltraRtcHandle videoTrack = UltraRtcInvalidHandle;
    bool video = false;
    bool cameraOn = false;
    bool wasSharing = false;
    UltraRtcVideoConfig cameraConfig;
    UltraRtcVideoConfig shareConfig = ScreenVideoConfig(width, height);
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = calls_.find(callId);
        if (it == calls_.end()) return NoSuchCall();
        Call& call = it->second;
        if (!call.video && !call.shareTrack)
            return UltraIMResult::Error(UltraIMResultCode::CapabilityMissing,
                                        "The other side's ChatCube cannot show a screen in a voice call");
        if (!on && !call.sharing) return UltraIMResult::Ok();
        wasSharing = call.sharing;
        call.sharing = on;
        if (on) call.shareConfig = shareConfig;
        peerId = Target(call);
        videoTrack = call.videoTrack;
        video = call.video;
        cameraOn = call.cameraOn;
        cameraConfig = videoConfig_;
    }
    if (videoTrack != UltraRtcInvalidHandle) {
        if (on) {
            if (!wasSharing) UltraRtc_StopCamera(videoTrack);
            UltraRtc_SetVideoConfig(videoTrack, shareConfig);
            UltraRtc_SetTrackEnabled(videoTrack, true);
        } else {
            UltraRtc_SetVideoConfig(videoTrack, cameraConfig);
            UltraRtc_SetTrackEnabled(videoTrack, video && cameraOn);
            if (video && cameraOn && UltraRtc_IsTrackOpen(videoTrack)) StartCamera(callId);
        }
    }
    // Only another size (a shared window resized): the other side knows already.
    if (on && wasSharing) return UltraIMResult::Ok();
    // An older ChatCube reads only "camera": pictures on while the screen goes out.
    JSONValue update = JSONValue::MakeObject();
    update.Set("camera", JSONValue(on || (video && cameraOn)));
    update.Set("screen", JSONValue(on));
    Signal(peerId, "call-update", callId, UltraCanvas::JSON::Serialize(update));
    return UltraIMResult::Ok();
}

UltraIMResult CallManager::SendScreenFrame(const std::string& callId, const uint8_t* rgba, int width, int height) {
    if (!rgba || width < 2 || height < 2) return UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "No picture");
    UltraRtcHandle videoTrack = UltraRtcInvalidHandle;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = calls_.find(callId);
        if (it == calls_.end()) return NoSuchCall();
        if (!it->second.sharing)
            return UltraIMResult::Error(UltraIMResultCode::InvalidState, "The screen is not being shared");
        videoTrack = it->second.videoTrack;
    }
    if (videoTrack == UltraRtcInvalidHandle) return UltraIMResult::Ok();    // the media is still being set up
    // One buffer per capture thread: no allocation for every picture.
    thread_local UltraRtcVideoFrame frame;
    frame.width = width;
    frame.height = height;
    frame.rgba.assign(rgba, rgba + static_cast<size_t>(width) * static_cast<size_t>(height) * 4);
    UltraRtc_SendVideoFrame(videoTrack, frame);     // dropped while the track is not open yet
    return UltraIMResult::Ok();
}

void CallManager::StartCamera(const std::string& callId) {
    UltraRtcHandle videoTrack = UltraRtcInvalidHandle;
    std::shared_ptr<VideoSinks> sinks;
    Call copy;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = calls_.find(callId);
        if (it == calls_.end() || !useDevices_ || !it->second.cameraOn || it->second.sharing) return;
        videoTrack = it->second.videoTrack;
        sinks = it->second.sinks;
        copy = it->second;
    }
    if (videoTrack == UltraRtcInvalidHandle) return;
    std::weak_ptr<VideoSinks> weak = sinks;
    UltraRtcResult r = UltraRtc_StartCamera(videoTrack, std::string(), [weak](const UltraRtcVideoFrame& frame) {
        auto s = weak.lock();
        if (!s) return;
        std::lock_guard<std::mutex> lock(s->mutex);
        if (s->local) s->local(frame.rgba.data(), frame.width, frame.height);
    });
    if (!r) EmitState(copy, "No camera: " + r.message);     // the call goes on without our picture
}

void CallManager::EndAll(const std::string& reason) {
    std::vector<std::string> ids;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (const auto& entry : calls_) ids.push_back(entry.first);
    }
    for (const auto& id : ids) Finish(id, UltraIMCallState::Ended, reason, "hangup");
}

void CallManager::ExpireStale(int64_t nowMs) {
    std::vector<std::pair<std::string, int>> expired;    // 0 no answer, 1 missed, 2 no media, 3 lost
    bool turn = true;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        turn = HasTurnServer();
        for (const auto& entry : calls_) {
            const Call& call = entry.second;
            const int64_t age = nowMs - call.sinceMs;
            if (call.state == UltraIMCallState::Ringing && age > timings_.ringTimeoutMs)
                expired.push_back({call.id, call.outgoing ? 0 : 1});
            else if (call.state == UltraIMCallState::Connecting && age > timings_.connectTimeoutMs)
                expired.push_back({call.id, 2});
            else if (call.lostAtMs != 0 && nowMs - call.lostAtMs > kLostGraceMs)
                expired.push_back({call.id, 3});
        }
    }
    for (const auto& entry : expired) {
        if (entry.second == 0) Finish(entry.first, UltraIMCallState::Ended, "no answer", "hangup");
        else if (entry.second == 1) Finish(entry.first, UltraIMCallState::Ended, "missed");
        // Without a TURN server, two networks behind routers seldom find a way to each other.
        else if (entry.second == 2)
            Finish(entry.first, UltraIMCallState::Failed,
                   turn ? "The call could not connect"
                        : "The call could not connect - the relay gives no TURN server, which calls between "
                          "different networks need",
                   "hangup");
        else Finish(entry.first, UltraIMCallState::Failed, "The connection was lost", "hangup");
    }
}

// ============================================================================
// MEDIA
// ============================================================================

bool CallManager::StartMedia(const std::string& callId, bool offer) {
    UltraRtcPeerConfig config;
    bool muted = false;
    bool video = false;
    bool cameraOn = false;
    bool shareTrack = false;
    bool sharing = false;
    UltraRtcVideoConfig videoConfig;
    UltraRtcVideoConfig shareConfig;
    std::shared_ptr<VideoSinks> sinks;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = calls_.find(callId);
        if (it == calls_.end() || it->second.peer != UltraRtcInvalidHandle) return false;
        config.iceServers = iceServers_;
        muted = it->second.muted;
        video = it->second.video;
        cameraOn = it->second.cameraOn;
        shareTrack = it->second.shareTrack;
        sharing = it->second.sharing;
        videoConfig = videoConfig_;
        shareConfig = it->second.shareConfig;
        sinks = it->second.sinks;
    }
    UltraRtcHandle peer = UltraRtcInvalidHandle;
    auto onEvent = [this, callId](const UltraRtcPeerEvent& event) { OnPeerEvent(callId, event); };
    if (!UltraRtc_CreatePeer(config, onEvent, peer)) return false;
    UltraRtcHandle track = UltraRtcInvalidHandle;
    if (!UltraRtc_AddAudioTrack(peer, kAudioMid, UltraRtcDirection::SendRecv, track)) {
        UltraRtc_ClosePeer(peer);
        return false;
    }
    if (muted) UltraRtc_SetTrackEnabled(track, false);
    // A video call: both sides add the video track too, before the offer -
    // and a voice call both can show a screen in, its pictures off until then.
    UltraRtcHandle videoTrack = UltraRtcInvalidHandle;
    if (video || shareTrack) {
        if (!UltraRtc_AddVideoTrack(peer, kVideoMid, UltraRtcDirection::SendRecv, sharing ? shareConfig : videoConfig,
                                    videoTrack)) {
            UltraRtc_ClosePeer(peer);
            return false;
        }
        if (!cameraOn && !sharing) UltraRtc_SetTrackEnabled(videoTrack, false);
        std::weak_ptr<VideoSinks> weak = sinks;
        UltraRtc_SetVideoFrameCallback(videoTrack, [weak](const UltraRtcVideoFrame& frame) {
            auto s = weak.lock();
            if (!s) return;
            std::lock_guard<std::mutex> lock(s->mutex);
            if (s->remote) s->remote(frame.rgba.data(), frame.width, frame.height);
        });
    }
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = calls_.find(callId);
        if (it == calls_.end()) {           // ended meanwhile
            UltraRtc_ClosePeer(peer);
            return false;
        }
        it->second.peer = peer;
        it->second.track = track;
        it->second.videoTrack = videoTrack;
    }
    // Media only: nothing triggers auto-negotiation, so the caller asks.
    if (offer && !UltraRtc_SetLocalDescription(peer, UltraRtcSdpType::Offer)) return false;
    return true;
}

void CallManager::OnPeerEvent(const std::string& callId, const UltraRtcPeerEvent& event) {
    std::string peerId;
    UltraRtcHandle track = UltraRtcInvalidHandle;
    UltraRtcHandle videoTrack = UltraRtcInvalidHandle;
    bool useDevices = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = calls_.find(callId);
        if (it == calls_.end() || it->second.peer != event.peer) return;
        peerId = Target(it->second);
        track = it->second.track;
        videoTrack = it->second.videoTrack;
        useDevices = useDevices_;
    }
    switch (event.type) {
        case UltraRtcPeerEventType::LocalDescription: {
            JSONValue p = JSONValue::MakeObject();
            p.Set("sdp", JSONValue(event.sdp));
            Signal(peerId, event.sdpType == UltraRtcSdpType::Answer ? "answer" : "offer", callId,
                   UltraCanvas::JSON::Serialize(p));
            break;
        }
        case UltraRtcPeerEventType::IceCandidate: {
            JSONValue p = JSONValue::MakeObject();
            p.Set("candidate", JSONValue(event.candidate));
            p.Set("mid", JSONValue(event.sdpMid));
            Signal(peerId, "ice", callId, UltraCanvas::JSON::Serialize(p));
            break;
        }
        case UltraRtcPeerEventType::TrackOpen: {
            if (event.track != UltraRtcInvalidHandle && event.track == videoTrack) {
                StartCamera(callId);
                break;
            }
            if (event.track != track) break;
            std::string problem;
            if (useDevices) {
                UltraRtcResult mic = UltraRtc_StartMicrophone(track);
                if (!mic) problem = "No microphone: " + mic.message;
                UltraRtcResult speaker = UltraRtc_StartPlayback(track);
                if (!speaker) problem += (problem.empty() ? "" : "; ") + std::string("No speaker: ") + speaker.message;
            }
            SetState(callId, UltraIMCallState::Active, problem);
            break;
        }
        case UltraRtcPeerEventType::ConnectionStateChange: {
            // Lost - unless a hang-up explains it in a moment (ExpireStale
            // decides), or the connection comes back.
            const bool lost = event.connectionState == UltraRtcConnectionState::Failed ||
                              event.connectionState == UltraRtcConnectionState::Disconnected ||
                              event.connectionState == UltraRtcConnectionState::Closed;
            std::lock_guard<std::mutex> lock(mutex_);
            auto it = calls_.find(callId);
            if (it == calls_.end()) break;
            if (lost && it->second.lostAtMs == 0) it->second.lostAtMs = NowMs();
            if (event.connectionState == UltraRtcConnectionState::Connected) it->second.lostAtMs = 0;
            break;
        }
        default:
            break;
    }
}

// ============================================================================
// SIGNALLING IN
// ============================================================================

void CallManager::HandleSignal(const std::string& from, const std::string& kind,
                               const std::string& session, const std::string& data,
                               const std::string& fromDevice) {
    UltraCanvas::JSONParseResult parsed;
    JSONValue payload = UltraCanvas::JSON::Parse(data.empty() ? "{}" : data, &parsed);

    if (kind == "call-invite") {
        std::string crossed;            // our own outgoing call to the same contact
        bool busy = false;
        bool known = false;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            known = calls_.count(session) > 0;
            for (const auto& entry : calls_) {
                if (entry.first == session) continue;
                const Call& call = entry.second;
                if (call.peerId == from && call.outgoing && call.state == UltraIMCallState::Ringing) crossed = call.id;
                else busy = true;
            }
            // Both called each other at once: the smaller user id's call goes ahead.
            if (!crossed.empty() && localUserId_ < from) return;
        }
        if (known) return;              // a repeated invite
        if (busy) {
            JSONValue reject = JSONValue::MakeObject();
            reject.Set("reason", JSONValue("busy"));
            Signal(fromDevice.empty() ? from : DeviceAddress(from, fromDevice), "call-reject", session,
                   UltraCanvas::JSON::Serialize(reject));
            return;
        }
        if (!crossed.empty()) Finish(crossed, UltraIMCallState::Ended, "crossed");
        Call call;
        call.id = session;
        call.peerId = from;
        call.peerDevice = fromDevice;       // the call is with the device that invites
        call.outgoing = false;
        call.video = payload["video"].GetBoolean(false);
        call.peerShows = payload["share"].GetBoolean(false);
        call.sinceMs = NowMs();
        std::string providerId;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            calls_[call.id] = call;
            providerId = providerId_;
        }
        if (emit) {
            UltraIMEvent event;
            event.type = UltraIMEventType::CallReceive;
            event.providerId = providerId;
            event.callId = call.id;
            event.conversationId = from;
            event.contactId = from;
            event.isVideo = call.video;
            event.callState = UltraIMCallState::Ringing;
            emit(event);
        }
        // We were calling them too: this is the call we wanted.
        if (!crossed.empty()) Accept(call.id, call.video);
        return;
    }

    Call call;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = calls_.find(session);
        if (it == calls_.end() || it->second.peerId != from) return;   // not ours, or over
        // The call is with one device of theirs: no other is heard in it.
        if (!it->second.peerDevice.empty() && !fromDevice.empty() && it->second.peerDevice != fromDevice) return;
        call = it->second;
    }

    if (kind == "call-accept") {
        if (!call.outgoing || call.state != UltraIMCallState::Ringing) return;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            auto it = calls_.find(session);
            if (it == calls_.end()) return;
            // The first device to answer has the call.
            it->second.peerDevice = fromDevice;
            it->second.peerShows = payload["share"].GetBoolean(false);
            // Answered as a voice call (its ChatCube cannot show video): no
            // video track on either side, or the descriptions would not match.
            if (it->second.video && !payload["video"].GetBoolean(true)) {
                it->second.video = false;
                it->second.cameraOn = false;
            }
            it->second.shareTrack = !it->second.video && it->second.peerShows && CanVideo();
            call = it->second;
        }
        // The callee's other ChatCubes, rung too, stop ringing: a hangup
        // (a kind every relay forwards, and an older ChatCube obeys) naming
        // the one that answered, which keeps the call.
        if (!payload["device"].GetString().empty()) {
            JSONValue taken = JSONValue::MakeObject();
            taken.Set("by", JSONValue(payload["device"].GetString()));
            taken.Set("answered", JSONValue(true));
            Signal(from, "hangup", session, UltraCanvas::JSON::Serialize(taken));
        }
        SetState(session, UltraIMCallState::Connecting);
        if (!StartMedia(session, true)) {
            Finish(session, UltraIMCallState::Failed, "The call could not be set up", "hangup");
            return;
        }
        // Answered with the camera off: say so, so no empty picture waits.
        if (call.video && !payload["camera"].GetBoolean(true)) EmitMedia(call, false);
    } else if (kind == "call-update") {
        // Its camera, or its screen ("screen", which an older ChatCube never sends).
        const bool screen = payload["screen"].GetBoolean(false);
        if (call.video || call.shareTrack) EmitMedia(call, screen || payload["camera"].GetBoolean(call.video), screen);
    } else if (kind == "call-reject") {
        if (!call.outgoing) return;
        const std::string reason = payload["reason"].GetString();
        // Declined on one of the callee's ChatCubes: the others stop ringing.
        if (!payload["device"].GetString().empty() && call.state == UltraIMCallState::Ringing) {
            JSONValue taken = JSONValue::MakeObject();
            taken.Set("by", JSONValue(payload["device"].GetString()));
            taken.Set("answered", JSONValue(false));
            Signal(from, "hangup", session, UltraCanvas::JSON::Serialize(taken));
        }
        Finish(session, UltraIMCallState::Ended, reason.empty() ? "declined" : reason);
    } else if (kind == "hangup" && !payload["by"].GetString().empty()) {
        // Another of our ChatCubes answered or declined ("by" names it): this
        // one stops, without a word to the caller; the one named keeps the call.
        const std::string by = payload["by"].GetString();
        if (call.outgoing || by == call.device) return;
        Finish(session, UltraIMCallState::Ended,
               payload["answered"].GetBoolean(true) ? "answered elsewhere" : "declined elsewhere");
    } else if (kind == "hangup") {
        // An incoming call the caller gave up on was missed.
        const bool missed = !call.outgoing && call.state == UltraIMCallState::Ringing;
        Finish(session, UltraIMCallState::Ended, missed ? "missed" : "");
    } else if (kind == "offer") {
        if (call.outgoing || call.peer == UltraRtcInvalidHandle) return;
        // The answer follows by itself (auto-negotiation).
        SetRemote(session, call.peer, UltraRtcSdpType::Offer, payload["sdp"].GetString());
    } else if (kind == "answer") {
        if (!call.outgoing || call.peer == UltraRtcInvalidHandle) return;
        SetRemote(session, call.peer, UltraRtcSdpType::Answer, payload["sdp"].GetString());
    } else if (kind == "ice") {
        const std::string candidate = payload["candidate"].GetString();
        const std::string mid = payload["mid"].GetString();
        {
            // Before the offer or answer (it came the other way round): kept.
            std::lock_guard<std::mutex> lock(mutex_);
            auto it = calls_.find(session);
            if (it == calls_.end()) return;
            if (it->second.peer == UltraRtcInvalidHandle || !it->second.remoteSet) {
                if (it->second.earlyCandidates.size() < kMaxEarlyCandidates)
                    it->second.earlyCandidates.emplace_back(candidate, mid);
                return;
            }
        }
        UltraRtc_AddIceCandidate(call.peer, candidate, mid);
    }
}

void CallManager::SetRemote(const std::string& callId, UltraRtcHandle peer, UltraRtcSdpType type,
                            const std::string& sdp) {
    if (!UltraRtc_SetRemoteDescription(peer, type, sdp)) {
        Finish(callId, UltraIMCallState::Failed, "The call could not be set up", "hangup");
        return;
    }
    std::vector<std::pair<std::string, std::string>> early;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = calls_.find(callId);
        if (it == calls_.end() || it->second.peer != peer) return;
        it->second.remoteSet = true;
        early.swap(it->second.earlyCandidates);
    }
    for (const auto& candidate : early) UltraRtc_AddIceCandidate(peer, candidate.first, candidate.second);
}

void CallManager::HandleUndeliverable(const std::string& to, const std::string& session) {
    bool ringingOut = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = calls_.find(session);
        if (it == calls_.end() || it->second.peerId != to) return;
        ringingOut = it->second.outgoing && it->second.state == UltraIMCallState::Ringing;
    }
    if (ringingOut) Finish(session, UltraIMCallState::Ended, "offline");
    else Finish(session, UltraIMCallState::Failed, "The connection was lost");
}

} // namespace UltraIMDirect
