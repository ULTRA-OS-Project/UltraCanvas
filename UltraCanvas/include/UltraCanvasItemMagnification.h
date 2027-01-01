// include/UltraCanvasItemMagnification.h
// The sizes and places of a row of items that grow under the pointer, as the
// icons of a dock do
// Version: 1.0.0
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework
#pragma once

#include <algorithm>
#include <cmath>

namespace UltraCanvas {

    // A dock's magnification, as plain arithmetic along the bar: where a
    // point of the bar at rest goes while the pointer is over it. Nothing in
    // the result depends on where the items went before, so there is no
    // feedback between the pointer and the items moving under it: the point
    // under the pointer stays where it is, and what lies on either side is
    // pushed outwards. Every element of a dock - items, gaps, the ground -
    // put through the same Place() stays joined to its neighbours.
    struct ItemMagnification {
        float scale = 1.0f;       // how large an item is right under the pointer
        float radius = 100.0f;    // how far from the pointer items still grow
        float amount = 1.0f;      // 0 at rest .. 1 grown: what an animation runs over
        float pointer = 0.0f;     // the pointer, along the bar at rest

        bool IsActive() const { return amount > 0.0f && scale > 1.0f && radius > 0.0f; }

        // How large a point of the bar is drawn: `scale` under the pointer,
        // 1 from `radius` on, a smooth hump between.
        float ScaleAt(float at) const {
            if (!IsActive()) return 1.0f;
            const float away = std::fabs(at - pointer);
            if (away >= radius) return 1.0f;
            return 1.0f + Growth() * 0.5f * (1.0f + std::cos(kPi * away / radius));
        }

        // Where a point of the bar at rest is now.
        float Place(float at) const {
            if (!IsActive()) return at;
            const float away = std::clamp(at - pointer, -radius, radius);
            // The integral of ScaleAt() - 1 from the pointer to the point
            return at + Growth() * 0.5f * (away + radius / kPi * std::sin(kPi * away / radius));
        }

        // The place in the bar at rest that is under a point now: Place()
        // the other way round.
        float PlaceAtRest(float at) const {
            if (!IsActive()) return at;
            float low = at - Growth() * radius, high = at + Growth() * radius;
            for (int i = 0; i < 24; ++i) {
                const float middle = (low + high) / 2.0f;
                if (Place(middle) < at) low = middle;
                else high = middle;
            }
            return (low + high) / 2.0f;
        }

        // How much larger an item from `from` to `to` (at rest) is now.
        float ItemScale(float from, float to) const {
            const float length = to - from;
            return length > 0.0f ? (Place(to) - Place(from)) / length : 1.0f;
        }

        // How much longer the bar is with the pointer well inside it: half
        // of it to either side.
        float LengthAdded() const { return IsActive() ? Growth() * radius : 0.0f; }

    private:
        static constexpr float kPi = 3.14159265358979f;
        float Growth() const { return (scale - 1.0f) * std::clamp(amount, 0.0f, 1.0f); }
    };

} // namespace UltraCanvas
