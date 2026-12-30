// include/UltraRTC/UltraRTCCore.h
// UltraRTC - the public real-time communication API (UltraRtc_* functions)
// Version: 0.5.0 - UltraRtc_GetSilentDevices: a microphone or speaker of a call that was unplugged
// Version: 0.4.0 - UltraRtc_SetPreferredDevices: finds a device by its name once its id changed, answers what
//                  became of the devices in use, and opens one a track is still waiting for
// Version: 0.3.0 - UltraRtc_SetPreferredDevices, UltraRtc_GetPreferredDevices: the microphone, speaker and
//                  camera a call opens when it names none, changed during a call too
// Version: 0.2.0 - UltraRtc_SetVideoConfig: a video track's size, frame rate and bit rate changed
//                  during the call (a shared screen sent sharper than a camera)
// Version: 0.1.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework
#pragma once

#include "UltraRTCTypes.h"

#include <string>
#include <vector>

// Threading: the engine runs its own threads. Peer events are delivered
// through the dispatcher installed with UltraRtc_SetEventDispatcher (an app
// with a UI posts them to its UI thread); without one they run on an engine
// thread, where a callback must not block. Events queued for a peer that
// was closed meanwhile are dropped. Every function may be called from any
// thread, including from inside an event callback.
//
// SDP and candidates pass through untouched: the strings a LocalDescription
// or IceCandidate event carries are sent to the other side as they are, and
// what arrives is handed to UltraRtc_SetRemoteDescription /
// UltraRtc_AddIceCandidate as it is. DTLS is always on; the remote
// certificate is checked against the fingerprint in the remote SDP, so a
// signalling channel that authenticates the SDP authenticates the link.

// ---- Lifecycle ---------------------------------------------------------------
UltraRtcResult       UltraRtc_Initialize();
// Closes every peer and waits for the engine's threads to stop.
void                 UltraRtc_Shutdown();
bool                 UltraRtc_IsAvailable();
UltraRtcCapabilities UltraRtc_GetCapabilities();
// The version of this API ("0.1.0"), with or without an engine, before or
// after UltraRtc_Initialize. The engine's own version is in
// UltraRtc_GetCapabilities().engine.
std::string          UltraRtc_GetVersion();
// Replaces the dispatcher (nullptr: events run on an engine thread again).
// An event an engine thread had already taken the old dispatcher for is
// still handed to it, so the old one may be called once more just after
// this returns; events raised from then on go to the new one.
void                 UltraRtc_SetEventDispatcher(UltraRtcDispatcher dispatcher);

// ---- Peers -------------------------------------------------------------------
UltraRtcResult UltraRtc_CreatePeer(const UltraRtcPeerConfig& config,
                                   UltraRtcPeerEventCallback onEvent,
                                   UltraRtcHandle& outPeer);
// Closes the peer and every data channel on it. No event for it follows.
UltraRtcResult UltraRtc_ClosePeer(UltraRtcHandle peer);
UltraRtcResult UltraRtc_SetPeerEventCallback(UltraRtcHandle peer, UltraRtcPeerEventCallback onEvent);

// Produces the local offer or answer; it arrives as a LocalDescription event.
UltraRtcResult UltraRtc_SetLocalDescription(UltraRtcHandle peer,
                                            UltraRtcSdpType type = UltraRtcSdpType::Unspecified);
UltraRtcResult UltraRtc_SetRemoteDescription(UltraRtcHandle peer, UltraRtcSdpType type,
                                             const std::string& sdp);
UltraRtcResult UltraRtc_AddIceCandidate(UltraRtcHandle peer, const std::string& candidate,
                                        const std::string& sdpMid);
UltraRtcResult UltraRtc_GetLocalDescription(UltraRtcHandle peer, UltraRtcSdpType& outType,
                                            std::string& outSdp);
UltraRtcResult UltraRtc_GetRemoteDescription(UltraRtcHandle peer, UltraRtcSdpType& outType,
                                             std::string& outSdp);
UltraRtcConnectionState   UltraRtc_GetConnectionState(UltraRtcHandle peer);
UltraRtcIceGatheringState UltraRtc_GetIceGatheringState(UltraRtcHandle peer);
UltraRtcSignalingState    UltraRtc_GetSignalingState(UltraRtcHandle peer);

// ---- Data channels -----------------------------------------------------------
UltraRtcResult UltraRtc_CreateDataChannel(UltraRtcHandle peer, const std::string& label,
                                          const UltraRtcDataChannelInit& init,
                                          UltraRtcHandle& outChannel);
UltraRtcResult UltraRtc_DataChannelSendText(UltraRtcHandle channel, const std::string& text);
UltraRtcResult UltraRtc_DataChannelSendBinary(UltraRtcHandle channel, const std::vector<uint8_t>& data);
UltraRtcResult UltraRtc_DataChannelClose(UltraRtcHandle channel);
UltraRtcDataChannelState UltraRtc_GetDataChannelState(UltraRtcHandle channel);
std::string    UltraRtc_GetDataChannelLabel(UltraRtcHandle channel);
UltraRtcHandle UltraRtc_GetDataChannelPeer(UltraRtcHandle channel);
size_t         UltraRtc_GetDataChannelBufferedAmount(UltraRtcHandle channel);

// ---- Audio -------------------------------------------------------------------
// An Opus audio track (48 kHz, mono, in-band FEC). Add it on both sides,
// with the same mid, before the offer / before applying the remote offer:
// the two then share one send-and-receive m-line. A track the other side
// adds that we did not arrives as a Track event.
UltraRtcResult UltraRtc_AddAudioTrack(UltraRtcHandle peer, const std::string& mid,
                                      UltraRtcDirection direction, UltraRtcHandle& outTrack);
// Encodes and sends PCM (48 kHz; stereo is mixed down). For a test or an
// application that captures audio itself; UltraRtc_StartMicrophone does it
// from a device.
UltraRtcResult UltraRtc_SendAudioFrame(UltraRtcHandle track, const UltraRtcAudioFrame& frame);
// Decoded received audio, 20 ms at a time, on a media thread (lost packets
// are concealed). Replaces any earlier callback; nullptr removes it.
UltraRtcResult UltraRtc_SetAudioFrameCallback(UltraRtcHandle track, UltraRtcAudioFrameCallback onFrame);
// Mute / camera off: a disabled track sends nothing (the other side
// conceals silence, or keeps the last picture).
UltraRtcResult UltraRtc_SetTrackEnabled(UltraRtcHandle track, bool enabled);
bool           UltraRtc_IsTrackOpen(UltraRtcHandle track);

// The devices the person chose for calls, for the whole program: what a
// Start call below opens when its deviceId is "": the device with that id,
// else the one with that name (its id changed), else the system's default -
// where a field is "", and where the chosen device will not open (it was
// unplugged since). Devices in use move at once: every microphone, playback
// and camera that was started with "" is closed and opened on the new
// choice, so a call in progress goes on with it - also one whose Start
// failed, or that was lost at an earlier choice, for as long as it was not
// stopped. The same choice set again tries just these once more, and a
// device that went silent when it was unplugged. Where neither the choice
// nor the default opens, the device before goes on. The answer says what
// became of each. Kept before UltraRtc_Initialize and across
// UltraRtc_Shutdown; in a build without an engine the choice is kept and
// nothing else happens. Any thread; it waits for the devices it opens.
UltraRtcDevicesMoved UltraRtc_SetPreferredDevices(const UltraRtcDevices& devices);
UltraRtcDevices      UltraRtc_GetPreferredDevices();

// Whether a microphone or speaker that a track opened went silent since: it
// was unplugged, or its wireless connection broke. The system says nothing of
// that; it is told from the sound - a microphone always delivers, also in a
// quiet room, and a speaker takes what is pushed - after two seconds without
// any. A speaker is only known to be gone while sound arrives. False again
// once the device goes on, or another was opened (UltraRtc_SetPreferredDevices,
// also with the same choice). Cheap, for a timer of the application's; any
// thread. A device that never opened is not among them: its Start call said so.
UltraRtcSilentDevices UltraRtc_GetSilentDevices();

// Device audio: the microphone feeds the track, received audio plays on the
// output device. deviceId "" = the preferred device (above), else the
// system default. Stopped by the Stop calls or when the peer closes. One
// started with "" that would not open is tried again whenever the preferred
// devices are set, unless it was stopped.
UltraRtcResult UltraRtc_StartMicrophone(UltraRtcHandle track, const std::string& deviceId = std::string());
UltraRtcResult UltraRtc_StopMicrophone(UltraRtcHandle track);
UltraRtcResult UltraRtc_StartPlayback(UltraRtcHandle track, const std::string& deviceId = std::string());
UltraRtcResult UltraRtc_StopPlayback(UltraRtcHandle track);

// ---- Video -------------------------------------------------------------------
// A VP8 video track. As with audio, add it on both sides with the same mid
// before the offer. A receiver that loses part of a picture asks the sender
// for a key frame by itself and shows nothing broken meanwhile.
UltraRtcResult UltraRtc_AddVideoTrack(UltraRtcHandle peer, const std::string& mid, UltraRtcDirection direction,
                                      const UltraRtcVideoConfig& config, UltraRtcHandle& outTrack);
// Encodes and sends one picture (any size; scaled to the track's). Pictures
// faster than the track's frame rate are dropped.
UltraRtcResult UltraRtc_SendVideoFrame(UltraRtcHandle track, const UltraRtcVideoFrame& frame);
// What the track sends from now on: the next picture is encoded at this
// size, rate and bit rate, as a key frame - the receiver's pictures change
// size with it, nothing else is negotiated. A camera already running keeps
// the size it was opened at (its pictures are scaled); stop and start it to
// capture at the new one. InvalidArgument for the sizes AddVideoTrack refuses.
UltraRtcResult UltraRtc_SetVideoConfig(UltraRtcHandle track, const UltraRtcVideoConfig& config);
// Decoded received pictures. Replaces any earlier callback; nullptr removes it.
UltraRtcResult UltraRtc_SetVideoFrameCallback(UltraRtcHandle track, UltraRtcVideoFrameCallback onFrame);
// Asks the other side for a key frame (a receiver that joins late).
UltraRtcResult UltraRtc_RequestKeyFrame(UltraRtcHandle track);
// The camera feeds the track. onPreview gets every captured picture (the
// self view), on the capture thread. deviceId "" = the preferred camera
// (UltraRtc_SetPreferredDevices), else the default one.
// Stopped by UltraRtc_StopCamera or when the peer closes. A disabled track
// (UltraRtc_SetTrackEnabled) sends nothing; the preview goes on.
UltraRtcResult UltraRtc_StartCamera(UltraRtcHandle track, const std::string& deviceId = std::string(),
                                    UltraRtcVideoFrameCallback onPreview = nullptr);
UltraRtcResult UltraRtc_StopCamera(UltraRtcHandle track);
