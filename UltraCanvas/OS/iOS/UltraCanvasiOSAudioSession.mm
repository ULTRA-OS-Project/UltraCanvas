// OS/iOS/UltraCanvasiOSAudioSession.mm
// The app's audio session on iOS: see UltraCanvasiOSAudioSession.h.
// Version: 1.0.0
// Last Modified: 2026-12-01
// Author: UltraCanvas Framework

#include "UltraCanvasiOSAudioSession.h"
#include "UltraCanvasDebug.h"

#import <AVFoundation/AVFoundation.h>

#include <mutex>

namespace UltraCanvas {

    namespace {
        std::mutex g_sessionMutex;
        int g_playing = 0;     // users that play
        int g_recording = 0;   // users that record (and may play)

        // The category the users there now need, set and activated. Called
        // with the mutex held.
        bool ApplyLocked() {
            AVAudioSession* session = [AVAudioSession sharedInstance];
            NSError* error = nil;
            if (g_playing == 0 && g_recording == 0) {
                // Let the audio this session interrupted resume. Fails while
                // a player still runs its I/O, which then ends it itself.
                [session setActive:NO
                       withOptions:AVAudioSessionSetActiveOptionNotifyOthersOnDeactivation
                             error:&error];
                return true;
            }
            BOOL set = NO;
            if (g_recording > 0) {
                // The speaker, not the earpiece PlayAndRecord would choose.
                set = [session setCategory:AVAudioSessionCategoryPlayAndRecord
                               withOptions:AVAudioSessionCategoryOptionDefaultToSpeaker
                                     error:&error];
            } else {
                set = [session setCategory:AVAudioSessionCategoryPlayback error:&error];
            }
            if (!set) {
                debugOutput << "UltraCanvas iOS: audio session category refused: "
                            << (error ? error.localizedDescription.UTF8String : "?") << std::endl;
                return false;
            }
            if (![session setActive:YES error:&error]) {
                debugOutput << "UltraCanvas iOS: audio session not activated: "
                            << (error ? error.localizedDescription.UTF8String : "?") << std::endl;
                return false;
            }
            return true;
        }

        int& CounterFor(iOSAudioUse use) {
            return use == iOSAudioUse::Recording ? g_recording : g_playing;
        }
    }

    bool iOSAudioSessionAcquire(iOSAudioUse use) {
        std::lock_guard<std::mutex> lock(g_sessionMutex);
        @autoreleasepool {
            ++CounterFor(use);
            if (ApplyLocked()) return true;
            --CounterFor(use);
            ApplyLocked();   // back to what the others need (or inactive)
            return false;
        }
    }

    void iOSAudioSessionRelease(iOSAudioUse use) {
        std::lock_guard<std::mutex> lock(g_sessionMutex);
        @autoreleasepool {
            int& counter = CounterFor(use);
            if (counter <= 0) return;
            --counter;
            ApplyLocked();
        }
    }

    int iOSMicrophonePermission() {
        @autoreleasepool {
            if (@available(iOS 17.0, *)) {
                switch ([AVAudioApplication sharedInstance].recordPermission) {
                    case AVAudioApplicationRecordPermissionGranted: return 1;
                    case AVAudioApplicationRecordPermissionDenied:  return 2;
                    default:                                         return 0;
                }
            }
            switch ([AVAudioSession sharedInstance].recordPermission) {
                case AVAudioSessionRecordPermissionGranted: return 1;
                case AVAudioSessionRecordPermissionDenied:  return 2;
                default:                                     return 0;
            }
        }
    }

    void iOSRequestMicrophonePermission(std::function<void(bool granted)> done) {
        // The block keeps its own copy of the callback.
        auto callback = std::make_shared<std::function<void(bool)>>(std::move(done));
        @autoreleasepool {
            if (@available(iOS 17.0, *)) {
                [AVAudioApplication requestRecordPermissionWithCompletionHandler:^(BOOL granted) {
                    if (*callback) (*callback)(granted == YES);
                }];
                return;
            }
            [[AVAudioSession sharedInstance] requestRecordPermission:^(BOOL granted) {
                if (*callback) (*callback)(granted == YES);
            }];
        }
    }

} // namespace UltraCanvas
