// OS/iOS/UltraCanvasiOSAudioSession.h
// The app's audio session on iOS (AVAudioSession), for the audio backend
// (libspecific/Audio/AudioBackendMiniaudio.cpp) and the video one
// (libspecific/Video/VideoBackendAVFoundation.mm).
//
// iOS decides from the session what an app's sound does: whether it plays
// with the silent switch on, whether it stops other apps' audio, whether the
// microphone can be opened. Nothing is set at launch, so an app that never
// plays a sound never interrupts the music the user was listening to. The
// first stream that plays makes the session Playback (heard with the silent
// switch on, as a media player is) and activates it; the first that records
// makes it PlayAndRecord, sounding from the speaker rather than the earpiece.
// When the last one is released the session is deactivated, and the audio of
// other apps that it interrupted resumes.
// Version: 1.0.0
// Last Modified: 2026-12-01
// Author: UltraCanvas Framework

#pragma once

#ifndef ULTRACANVAS_IOS_AUDIO_SESSION_H
#define ULTRACANVAS_IOS_AUDIO_SESSION_H

#include <functional>

namespace UltraCanvas {

    enum class iOSAudioUse { Playback, Recording };

    // Count one more user of the session, set its category for every user
    // there now and activate it. False when iOS refused (another app holds
    // the audio hardware, a call is in progress); the use is not counted then.
    bool iOSAudioSessionAcquire(iOSAudioUse use);
    // One user fewer; the last one deactivates the session.
    void iOSAudioSessionRelease(iOSAudioUse use);

    // The microphone permission: 0 not asked yet, 1 granted, 2 denied.
    int iOSMicrophonePermission();
    // Ask (iOS shows its prompt once; afterwards it answers at once with the
    // user's choice). `done` runs on an arbitrary thread. The app's
    // Info.plist must carry NSMicrophoneUsageDescription, or iOS ends the app
    // here: OS/iOS/packaging/Info.plist.in does.
    void iOSRequestMicrophonePermission(std::function<void(bool granted)> done);

} // namespace UltraCanvas

#endif // ULTRACANVAS_IOS_AUDIO_SESSION_H
