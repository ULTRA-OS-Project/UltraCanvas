// include/UltraRTC/UltraRTCTypes.h
// UltraRTC - types of the real-time communication API (WebRTC peers, data channels)
// Version: 0.4.0 - UltraRtcSilentDevices
// Version: 0.3.0 - UltraRtcDevices: each device's name beside its id; UltraRtcDevicesMoved: what became of the
//                  devices in use when the choice changed
// Version: 0.2.0 - UltraRtcDevices: the microphone, speaker and camera an application chose for its calls
// Version: 0.1.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

// Every object with a lifetime (peer, data channel) is an opaque handle.
using UltraRtcHandle = uint64_t;
constexpr UltraRtcHandle UltraRtcInvalidHandle = 0;

// ============================================================================
// RESULTS
// ============================================================================

enum class UltraRtcResultCode {
    Ok,
    NotInitialized,
    InvalidHandle,
    InvalidArgument,
    InvalidState,
    InvalidSdp,
    IceFailed,
    DtlsFailed,
    Unsupported,        // No engine in this build (OpenSSL was not found)
    Unknown
};

struct UltraRtcResult {
    UltraRtcResultCode code = UltraRtcResultCode::Unknown;
    bool               success = false;
    std::string        message;

    operator bool() const { return success; }

    static UltraRtcResult Ok() { return {UltraRtcResultCode::Ok, true, std::string()}; }
    static UltraRtcResult Error(UltraRtcResultCode code, const std::string& message) {
        return {code, false, message};
    }
};

// ============================================================================
// CONFIGURATION
// ============================================================================

struct UltraRtcIceServer {
    // "stun:stun.example.org:3478", "turn:turn.example.org:3478?transport=udp",
    // "turns:turn.example.org:5349"
    std::string url;
    std::string username;       // TURN only
    std::string credential;     // TURN only
};

enum class UltraRtcIceTransportPolicy {
    All,                        // host, server-reflexive and relayed candidates
    Relay                       // relayed (TURN) only: hides the local addresses
};

struct UltraRtcPeerConfig {
    std::vector<UltraRtcIceServer> iceServers;
    UltraRtcIceTransportPolicy iceTransportPolicy = UltraRtcIceTransportPolicy::All;
    // true: adding a data channel produces an offer, a remote offer produces
    // an answer, each as a LocalDescription event, with no call needed.
    // false: call UltraRtc_SetLocalDescription yourself.
    bool        autoNegotiation = true;
    bool        enableIceTcp = false;
    uint16_t    portRangeBegin = 0;     // 0 = any port
    uint16_t    portRangeEnd = 0;
    std::string bindAddress;            // "" = every interface
};

enum class UltraRtcSdpType {
    Unspecified,                // UltraRtc_SetLocalDescription: whichever the state needs
    Offer,
    Answer,
    Pranswer,
    Rollback
};

struct UltraRtcDataChannelInit {
    bool        ordered = true;
    int         maxRetransmits = -1;        // -1 = reliable
    int         maxPacketLifeTimeMs = -1;   // -1 = reliable
    std::string protocol;
    int         negotiatedId = -1;          // -1 = announced in-band
};

// ============================================================================
// MEDIA
// ============================================================================

enum class UltraRtcMediaKind { Audio, Video };

enum class UltraRtcDirection { SendRecv, SendOnly, RecvOnly, Inactive };

// Uncompressed audio, interleaved 16-bit samples. Calls run at 48 kHz mono;
// a frame of any length may be sent - it is cut into the codec's 20 ms
// frames inside.
struct UltraRtcAudioFrame {
    int                  sampleRate = 48000;
    int                  channels = 1;
    std::vector<int16_t> samples;
};

// Called on a media thread for every decoded 20 ms of received audio. It
// must not block; copy what it needs and return.
using UltraRtcAudioFrameCallback = std::function<void(const UltraRtcAudioFrame& frame)>;

// A video picture: RGBA, 8 bits per channel, rows top first, width * 4
// bytes per row.
struct UltraRtcVideoFrame {
    int                  width = 0;
    int                  height = 0;
    std::vector<uint8_t> rgba;
};

// Called on a media or capture thread for every decoded (or captured)
// picture. It must not block; copy what it needs and return.
using UltraRtcVideoFrameCallback = std::function<void(const UltraRtcVideoFrame& frame)>;

// What a video track sends: VP8 at this size (pictures of another size are
// scaled), at most this many frames a second, at about this bit rate.
struct UltraRtcVideoConfig {
    int width = 640;
    int height = 480;
    int fps = 24;
    int bitrateKbps = 700;
};

// The devices an application chose for its calls (UltraRtc_SetPreferredDevices):
// ids as UltraCanvasAudioDevices::ListInputDevices / ListOutputDevices and
// UltraCanvasVideoDevices::ListCameras give them. "" = the system's default.
// The name beside each id is the one the device is listed with (may be ""):
// it finds the device again where the system gave it another id since - ALSA
// numbers its cards, and Linux its cameras, as they come.
struct UltraRtcDevices {
    std::string microphone;
    std::string speaker;
    std::string camera;
    std::string microphoneName;
    std::string speakerName;
    std::string cameraName;
};

// What became of one kind of device when the choice changed
// (UltraRtc_SetPreferredDevices). Of several tracks', the last of these.
enum class UltraRtcDeviceMove {
    NotInUse,       // no track wanted one, or the one in use is the choice already
    Moved,          // the chosen device is in use
    FellBack,       // it would not open: the system's default is in use
    Kept,           // neither opened: the one before goes on
    Lost            // nothing opened: the track is without one, until the next call finds one
};

struct UltraRtcDevicesMoved {
    UltraRtcDeviceMove microphone = UltraRtcDeviceMove::NotInUse;
    UltraRtcDeviceMove speaker = UltraRtcDeviceMove::NotInUse;
    UltraRtcDeviceMove camera = UltraRtcDeviceMove::NotInUse;
};

// The devices of a call that stopped working while it goes on
// (UltraRtc_GetSilentDevices): a headset that was unplugged, a Bluetooth one
// out of reach.
struct UltraRtcSilentDevices {
    bool microphone = false;    // in use, and delivers nothing any more: nobody hears us
    bool speaker = false;       // in use, and plays nothing of what arrives any more
};

// ============================================================================
// STATES (W3C spellings)
// ============================================================================

enum class UltraRtcConnectionState { New, Connecting, Connected, Disconnected, Failed, Closed };
enum class UltraRtcIceGatheringState { New, InProgress, Complete };
enum class UltraRtcSignalingState { Stable, HaveLocalOffer, HaveRemoteOffer, HaveLocalPranswer, HaveRemotePranswer };
enum class UltraRtcDataChannelState { Connecting, Open, Closing, Closed };

// ============================================================================
// EVENTS
// ============================================================================

enum class UltraRtcPeerEventType {
    LocalDescription,       // sdpType, sdp: send to the other side
    IceCandidate,           // candidate, sdpMid: send to the other side
    IceGatheringStateChange,// gatheringState
    SignalingStateChange,   // signalingState
    ConnectionStateChange,  // connectionState
    DataChannel,            // channel, channelLabel: the other side opened a channel
    DataChannelOpen,        // channel
    DataChannelClose,       // channel
    DataChannelMessage,     // channel, isBinary, text or binary
    DataChannelError,       // channel, error
    Track,                  // track, mediaKind, mid: the remote side added a track we had not
    TrackOpen,              // track: media can flow
    TrackClose              // track
};

struct UltraRtcPeerEvent {
    UltraRtcPeerEventType     type = UltraRtcPeerEventType::LocalDescription;
    UltraRtcHandle            peer = UltraRtcInvalidHandle;
    UltraRtcHandle            channel = UltraRtcInvalidHandle;
    UltraRtcHandle            track = UltraRtcInvalidHandle;
    UltraRtcMediaKind         mediaKind = UltraRtcMediaKind::Audio;
    std::string               mid;
    UltraRtcSdpType           sdpType = UltraRtcSdpType::Unspecified;
    std::string               sdp;
    std::string               candidate;
    std::string               sdpMid;
    UltraRtcConnectionState   connectionState = UltraRtcConnectionState::New;
    UltraRtcIceGatheringState gatheringState = UltraRtcIceGatheringState::New;
    UltraRtcSignalingState    signalingState = UltraRtcSignalingState::Stable;
    std::string               channelLabel;
    bool                      isBinary = false;
    std::string               text;
    std::vector<uint8_t>      binary;
    std::string               error;
};

struct UltraRtcCapabilities {
    bool        available = false;      // An engine is compiled in
    std::string engine;                 // "libdatachannel 0.24.6"
    bool        dataChannels = false;
    bool        audio = false;
    bool        video = false;
};

using UltraRtcPeerEventCallback = std::function<void(const UltraRtcPeerEvent& event)>;
using UltraRtcDispatcher        = std::function<void(std::function<void()> task)>;
