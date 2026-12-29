// Apps/UltraDesktop/ui/UltraDesktopIdleWatch.h
// What the desktop does while nobody is at the computer, where it is the
// one that has to (UltraCanvasSystemPower::HasSystemPowerManager is false):
// after a while without a key press or a pointer movement the screen is
// dimmed, after a longer while the computer is suspended. Three times in
// minutes, each 0 for "never": when to dim, when to suspend on the
// battery, when to suspend on mains power.
//
// IdleWatch takes each reading of the idle time and answers with what to do
// now, if anything:
// - Dim once the idle time reaches the dimming time, Restore as soon as it
//   falls below it again (the person is back) or dimming is switched off;
// - Suspend once per stretch of idleness: a computer that wakes without
//   anybody touching it is not sent back to sleep at once, only after the
//   idle time has started again;
// - neither while a program asked for the screen to stay on (a film), but a
//   screen already dimmed is not lit again for that - only the person's
//   return does it.
// No system call here: UltraDesktopWindow reads the idle time and the
// inhibitors, sets the backlight and asks for the suspend.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <algorithm>

namespace UltraDesktop {

inline constexpr int kIdleDimDefault = 5;               // minutes
inline constexpr int kIdleSuspendBatteryDefault = 15;
inline constexpr int kIdleSuspendMainsDefault = 0;      // never
// What UOS-Settings offers (Desktop > Dim the screen / Suspend ...). The
// settings keep any value from 1 minute to a day.
inline constexpr int kIdleDimMinutes[] = {1, 2, 5, 10, 15, 30};
inline constexpr int kIdleSuspendMinutes[] = {5, 10, 15, 30, 60, 120};
inline constexpr int kIdleLongestMinutes = 24 * 60;
// A dimmed screen keeps this share of the brightness it had.
inline constexpr int kIdleDimShare = 30;                // percent

enum class IdleAction { NoAction, Dim, Restore, Suspend };

// The times as the settings keep them: each 0 (never) or 1..1440 minutes.
inline void SanitizeIdleMinutes(int& dim, int& suspendBattery, int& suspendMains) {
    dim = std::clamp(dim, 0, kIdleLongestMinutes);
    suspendBattery = std::clamp(suspendBattery, 0, kIdleLongestMinutes);
    suspendMains = std::clamp(suspendMains, 0, kIdleLongestMinutes);
}

// The brightness a dimmed screen gets, from the one it has: kIdleDimShare of
// it, never 0 (the light off). -1 when it would not get darker.
inline int IdleDimmedBrightness(int percent) {
    if (percent <= 1) return -1;
    const int dimmed = std::max(1, percent * kIdleDimShare / 100);
    return dimmed < percent ? dimmed : -1;
}

class IdleWatch {
public:
    // Whether the next Update can lead to Dim or Suspend, so that the
    // inhibitors are worth asking for (a call on the system bus): only
    // once a time is reached and its action has not been taken.
    bool AboutToAct(int idleSeconds, bool onBattery, int dimMinutes, int suspendBatteryMinutes,
                    int suspendMainsMinutes) const {
        if (idleSeconds < 0) return false;
        const int suspendAt = Seconds(onBattery ? suspendBatteryMinutes : suspendMainsMinutes);
        const int dimAt = Seconds(dimMinutes);
        return (suspendAt >= 0 && idleSeconds >= suspendAt && !suspended_) ||
               (dimAt >= 0 && idleSeconds >= dimAt && !dimmed_);
    }

    // One reading: seconds since the last input (-1: unknown), whether the
    // computer runs on its battery, and whether a program asked for the
    // screen to stay on.
    IdleAction Update(int idleSeconds, bool onBattery, bool inhibited, int dimMinutes, int suspendBatteryMinutes,
                      int suspendMainsMinutes) {
        const int dimAt = Seconds(dimMinutes);
        const int suspendAt = Seconds(onBattery ? suspendBatteryMinutes : suspendMainsMinutes);
        // Unknown counts as "at the computer": nothing is done blind.
        const int idle = idleSeconds < 0 ? 0 : idleSeconds;
        if (suspendAt < 0 || idle < suspendAt) suspended_ = false;
        if (dimmed_ && (dimAt < 0 || idle < dimAt)) {
            dimmed_ = false;
            return IdleAction::Restore;
        }
        if (inhibited || idleSeconds < 0) return IdleAction::NoAction;
        if (suspendAt >= 0 && idle >= suspendAt && !suspended_) {
            suspended_ = true;
            return IdleAction::Suspend;
        }
        if (dimAt >= 0 && idle >= dimAt && !dimmed_) {
            dimmed_ = true;
            return IdleAction::Dim;
        }
        return IdleAction::NoAction;
    }

    bool Dimmed() const { return dimmed_; }

private:
    static int Seconds(int minutes) { return minutes > 0 ? minutes * 60 : -1; }

    bool dimmed_ = false;
    bool suspended_ = false;   // in this stretch of idleness
};

} // namespace UltraDesktop
