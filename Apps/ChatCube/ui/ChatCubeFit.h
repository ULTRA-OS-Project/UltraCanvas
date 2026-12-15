// Apps/ChatCube/ui/ChatCubeFit.h
// A window built at fixed widths, made to fit a narrower one (a phone): the
// Settings and Edit profile windows' texts and fields are laid out at fixed
// widths (a label measures its lines once it has a width), and a phone's
// window is narrower than those. FitWidths takes every element under a root
// that was built wider than a threshold and makes it narrower by what the
// window lacks - or, a part of a row, narrower by its share of that - and
// gives it its width back when the window is wide enough again.
// Version: 0.1.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "CSSLayout/CSSLayout.h"

#include <algorithm>
#include <map>

namespace ChatCube {

struct FitRule {
    float column = 0;      // the width the content was built for
    float wideFrom = 0;    // this wide or more: across the column, narrower by the whole lack
    float partFrom = 0;    // this wide or more (and less than wideFrom): a part of a row, by its share
};

// `lack`: how much narrower than rule.column the room is now (0: wide enough).
// `built` keeps each element's width as built; keep it as long as the elements.
inline void FitWidths(UltraCanvas::CSSLayout::Element& root, float lack, const FitRule& rule,
                      std::map<UltraCanvas::CSSLayout::Element*, float>& built) {
    for (const auto& child : root.Children()) {
        if (!child) continue;
        auto known = built.find(child.get());
        if (known == built.end() && child->size.width.unit == UltraCanvas::CSSLayout::DimensionUnit::Pixels &&
            child->size.width.value >= std::min(rule.wideFrom, rule.partFrom > 0 ? rule.partFrom : rule.wideFrom))
            known = built.emplace(child.get(), child->size.width.value).first;
        if (known != built.end()) {
            const float w = known->second;
            float width = w;
            if (w >= rule.wideFrom) width = w - lack;
            else if (rule.column > 0) width = w * (rule.column - lack) / rule.column;
            width = std::max(width, w / 3);     // never a sliver
            if (child->size.width.value != width) {
                child->size.width = UltraCanvas::CSSLayout::Dimension::Px(width);
                child->InvalidateLayout();
            }
        }
        FitWidths(*child, lack, rule, built);
    }
}

} // namespace ChatCube
