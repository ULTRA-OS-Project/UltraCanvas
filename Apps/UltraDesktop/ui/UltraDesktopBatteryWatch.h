// Apps/UltraDesktop/ui/UltraDesktopBatteryWatch.h
// When the desktop warns that the battery runs low. Two levels, each a
// percentage or 0 for "no warning": the first (25 % by default) says the
// battery is low, the second (5 %) that it is almost empty. BatteryWatch
// takes each reading of the battery and answers with the warning to show
// now, if any:
// - once for each level in one discharge - the second takes the first
//   one's place, and a battery already under both gets only the second;
// - not while charging, and charging re-arms both, so pulling the plug
//   again under a level warns again;
// - a reading that wavers around a level warns once: a level is re-armed
//   only kBatteryRearm percent above it.
// No UI here: UltraDesktopWindow shows the warning, and takes it away when
// Raised() has fallen.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <algorithm>

namespace UltraDesktop {

inline constexpr int kBatteryLowDefault = 25;
inline constexpr int kBatteryCriticalDefault = 5;
// What UOS-Settings offers (Desktop > First / Second battery warning). The
// settings keep any value from 1 to 99.
inline constexpr int kBatteryLowLevels[] = {15, 20, 25, 30, 40, 50};
inline constexpr int kBatteryCriticalLevels[] = {3, 5, 8, 10};
inline constexpr int kBatteryRearm = 3;

enum class BatteryWarning { NoWarning, Low, Critical };

// The levels as the settings keep them: each 0 (off) or 1..99, and the
// second below the first when both are on.
inline void SanitizeBatteryLevels(int& lowAt, int& criticalAt) {
    lowAt = std::clamp(lowAt, 0, 99);
    criticalAt = std::clamp(criticalAt, 0, 99);
    if (lowAt > 0 && criticalAt >= lowAt) criticalAt = lowAt - 1;
}

// Where a battery that is not charging stands.
inline BatteryWarning BatteryLevelOf(int percent, int lowAt, int criticalAt) {
    if (criticalAt > 0 && percent <= criticalAt) return BatteryWarning::Critical;
    if (lowAt > 0 && percent <= lowAt) return BatteryWarning::Low;
    return BatteryWarning::NoWarning;
}

class BatteryWatch {
public:
    // A reading (`percent` below 0: not read). The warning to show now, or
    // NoWarning - also when Raised() fell: the caller compares it.
    BatteryWarning Update(bool present, int percent, bool charging, int lowAt, int criticalAt) {
        if (!present || percent < 0 || charging) {
            raised_ = BatteryWarning::NoWarning;
            return BatteryWarning::NoWarning;
        }
        const BatteryWarning level = BatteryLevelOf(percent, lowAt, criticalAt);
        if (level > raised_) {
            raised_ = level;
            return level;
        }
        if (raised_ == BatteryWarning::Critical && (criticalAt <= 0 || percent >= criticalAt + kBatteryRearm)) {
            raised_ = BatteryWarning::Low;   // which the next lines may take away too
        }
        if (raised_ == BatteryWarning::Low && (lowAt <= 0 || percent >= lowAt + kBatteryRearm)) {
            raised_ = BatteryWarning::NoWarning;
        }
        return BatteryWarning::NoWarning;
    }

    // The highest warning given in this discharge and not re-armed since.
    BatteryWarning Raised() const { return raised_; }

private:
    BatteryWarning raised_ = BatteryWarning::NoWarning;
};

} // namespace UltraDesktop
