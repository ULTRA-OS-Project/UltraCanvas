// core/UltraRTC/UltraRTCStub.cpp
// UltraRTC - the UltraRtc_* API in a build without an engine (no OpenSSL):
// every call answers Unsupported, so callers can offer the feature or not.
// Version: 0.5.0 - UltraRtc_GetSilentDevices: none is in use here
// Version: 0.4.0 - UltraRtc_SetPreferredDevices answers UltraRtcDevicesMoved (nothing is in use here)
// Version: 0.3.0 - UltraRtc_SetPreferredDevices, UltraRtc_GetPreferredDevices: the choice kept, nothing opened
// Version: 0.2.0 - UltraRtc_SetVideoConfig
// Version: 0.1.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework

#include "UltraRTC/UltraRTCCore.h"
#include "UltraRTCVersion.h"

#include <mutex>

namespace {
// The chosen devices: kept, so an application reads back what it set.
struct PreferredDevices {
    std::mutex mutex;
    UltraRtcDevices devices;
};
PreferredDevices& Preferred() {
    static PreferredDevices* preferred = new PreferredDevices();
    return *preferred;
}

UltraRtcResult NoEngine() {
    return UltraRtcResult::Error(UltraRtcResultCode::Unsupported,
                                 "This build has no WebRTC engine (UltraRTC was built without OpenSSL)");
}
} // namespace

UltraRtcResult UltraRtc_Initialize() { return NoEngine(); }
void UltraRtc_Shutdown() {}
bool UltraRtc_IsAvailable() { return false; }
std::string UltraRtc_GetVersion() { return ULTRARTC_API_VERSION; }
UltraRtcCapabilities UltraRtc_GetCapabilities() { return UltraRtcCapabilities(); }
void UltraRtc_SetEventDispatcher(UltraRtcDispatcher) {}

UltraRtcResult UltraRtc_CreatePeer(const UltraRtcPeerConfig&, UltraRtcPeerEventCallback, UltraRtcHandle& outPeer) {
    outPeer = UltraRtcInvalidHandle;
    return NoEngine();
}
UltraRtcResult UltraRtc_ClosePeer(UltraRtcHandle) { return NoEngine(); }
UltraRtcResult UltraRtc_SetPeerEventCallback(UltraRtcHandle, UltraRtcPeerEventCallback) { return NoEngine(); }
UltraRtcResult UltraRtc_SetLocalDescription(UltraRtcHandle, UltraRtcSdpType) { return NoEngine(); }
UltraRtcResult UltraRtc_SetRemoteDescription(UltraRtcHandle, UltraRtcSdpType, const std::string&) { return NoEngine(); }
UltraRtcResult UltraRtc_AddIceCandidate(UltraRtcHandle, const std::string&, const std::string&) { return NoEngine(); }
UltraRtcResult UltraRtc_GetLocalDescription(UltraRtcHandle, UltraRtcSdpType&, std::string&) { return NoEngine(); }
UltraRtcResult UltraRtc_GetRemoteDescription(UltraRtcHandle, UltraRtcSdpType&, std::string&) { return NoEngine(); }
UltraRtcConnectionState UltraRtc_GetConnectionState(UltraRtcHandle) { return UltraRtcConnectionState::Closed; }
UltraRtcIceGatheringState UltraRtc_GetIceGatheringState(UltraRtcHandle) { return UltraRtcIceGatheringState::New; }
UltraRtcSignalingState UltraRtc_GetSignalingState(UltraRtcHandle) { return UltraRtcSignalingState::Stable; }

UltraRtcResult UltraRtc_CreateDataChannel(UltraRtcHandle, const std::string&, const UltraRtcDataChannelInit&,
                                          UltraRtcHandle& outChannel) {
    outChannel = UltraRtcInvalidHandle;
    return NoEngine();
}
UltraRtcResult UltraRtc_DataChannelSendText(UltraRtcHandle, const std::string&) { return NoEngine(); }
UltraRtcResult UltraRtc_DataChannelSendBinary(UltraRtcHandle, const std::vector<uint8_t>&) { return NoEngine(); }
UltraRtcResult UltraRtc_DataChannelClose(UltraRtcHandle) { return NoEngine(); }
UltraRtcDataChannelState UltraRtc_GetDataChannelState(UltraRtcHandle) { return UltraRtcDataChannelState::Closed; }
std::string UltraRtc_GetDataChannelLabel(UltraRtcHandle) { return std::string(); }
UltraRtcHandle UltraRtc_GetDataChannelPeer(UltraRtcHandle) { return UltraRtcInvalidHandle; }
size_t UltraRtc_GetDataChannelBufferedAmount(UltraRtcHandle) { return 0; }

UltraRtcResult UltraRtc_AddAudioTrack(UltraRtcHandle, const std::string&, UltraRtcDirection, UltraRtcHandle& outTrack) {
    outTrack = UltraRtcInvalidHandle;
    return NoEngine();
}
UltraRtcResult UltraRtc_SendAudioFrame(UltraRtcHandle, const UltraRtcAudioFrame&) { return NoEngine(); }
UltraRtcResult UltraRtc_SetAudioFrameCallback(UltraRtcHandle, UltraRtcAudioFrameCallback) { return NoEngine(); }
UltraRtcResult UltraRtc_SetTrackEnabled(UltraRtcHandle, bool) { return NoEngine(); }
bool UltraRtc_IsTrackOpen(UltraRtcHandle) { return false; }
UltraRtcDevicesMoved UltraRtc_SetPreferredDevices(const UltraRtcDevices& devices) {
    std::lock_guard<std::mutex> lock(Preferred().mutex);
    Preferred().devices = devices;
    return UltraRtcDevicesMoved();
}
UltraRtcDevices UltraRtc_GetPreferredDevices() {
    std::lock_guard<std::mutex> lock(Preferred().mutex);
    return Preferred().devices;
}
UltraRtcSilentDevices UltraRtc_GetSilentDevices() { return UltraRtcSilentDevices(); }
UltraRtcResult UltraRtc_StartMicrophone(UltraRtcHandle, const std::string&) { return NoEngine(); }
UltraRtcResult UltraRtc_StopMicrophone(UltraRtcHandle) { return NoEngine(); }
UltraRtcResult UltraRtc_StartPlayback(UltraRtcHandle, const std::string&) { return NoEngine(); }
UltraRtcResult UltraRtc_StopPlayback(UltraRtcHandle) { return NoEngine(); }

UltraRtcResult UltraRtc_AddVideoTrack(UltraRtcHandle, const std::string&, UltraRtcDirection, const UltraRtcVideoConfig&,
                                      UltraRtcHandle& outTrack) {
    outTrack = UltraRtcInvalidHandle;
    return NoEngine();
}
UltraRtcResult UltraRtc_SendVideoFrame(UltraRtcHandle, const UltraRtcVideoFrame&) { return NoEngine(); }
UltraRtcResult UltraRtc_SetVideoFrameCallback(UltraRtcHandle, UltraRtcVideoFrameCallback) { return NoEngine(); }
UltraRtcResult UltraRtc_SetVideoConfig(UltraRtcHandle, const UltraRtcVideoConfig&) { return NoEngine(); }
UltraRtcResult UltraRtc_RequestKeyFrame(UltraRtcHandle) { return NoEngine(); }
UltraRtcResult UltraRtc_StartCamera(UltraRtcHandle, const std::string&, UltraRtcVideoFrameCallback) { return NoEngine(); }
UltraRtcResult UltraRtc_StopCamera(UltraRtcHandle) { return NoEngine(); }
