// libspecific/Video/VideoCallbackGate.h
// The way into an object for callbacks that a system library makes on threads
// of its own, until the object closes: Apple's camera delivers its frames and
// "the recording is finished" that way, and has no call that waits for one
// that is under way or takes back one that is still coming.
//
// The callback holds the gate, never the object. Close() waits for a callback
// that is inside and lets no more in, so the object may be destroyed after it.
// A callback that closes its own object does not wait for itself; it must not
// touch the object afterwards.
// Version: 0.1.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework
#pragma once
#ifndef ULTRACANVASVIDEOCALLBACKGATE_H
#define ULTRACANVASVIDEOCALLBACKGATE_H

#include <mutex>
#include <utility>

namespace UltraCanvas {

template <class T>
class VideoCallbackGate {
public:
    explicit VideoCallbackGate(T* behind) : object(behind) {}
    VideoCallbackGate(const VideoCallbackGate&) = delete;
    VideoCallbackGate& operator=(const VideoCallbackGate&) = delete;

    // Calls `callback(object)` unless the gate is closed; whether it did.
    template <class Callback>
    bool Enter(Callback&& callback) {
        std::lock_guard<std::recursive_mutex> inside(mutex);
        if (!object) return false;
        std::forward<Callback>(callback)(*object);
        return true;
    }

    void Close() {
        std::lock_guard<std::recursive_mutex> inside(mutex);
        object = nullptr;
    }

private:
    std::recursive_mutex mutex;   // recursive: a callback may close its own object
    T* object;
};

} // namespace UltraCanvas

#endif // ULTRACANVASVIDEOCALLBACKGATE_H
