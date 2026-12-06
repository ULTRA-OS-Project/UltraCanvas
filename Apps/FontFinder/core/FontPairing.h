// Apps/FontFinder/core/FontPairing.h
// Families that go well with a family: the companions a designer would
// set beside it - a text face for body copy under a display face, a sans
// serif with a serif, a display face for the headings of a text face.
//
// Worked out from the catalogue alone, so it works offline and on any
// mirror:
//   - the partner is of a contrasting category (never two serifs);
//   - it covers the family's writing systems, so a Cyrillic or a Thai text
//     is not left with a partner that cannot set it;
//   - a partner of the same superfamily comes first (Merriweather and
//     Merriweather Sans, PT Serif and PT Sans, Noto Serif JP and Noto Sans
//     JP), then one by the same designer; then text faces that can carry a
//     document - italics, several weights, a variable weight axis.
// The order is stable: equal scores go by name.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "FontCatalog.h"

#include <string>
#include <vector>

namespace FontFinder {

// What the partner is for, beside the family.
enum class PairingRole {
    BodyText,    // the family is for headlines; the partner sets the text
    Headings,    // the family sets the text; the partner the headlines
    Companion,   // two text faces that contrast: a serif and a sans serif
};

// Why it was chosen above the others.
enum class PairingReason {
    Superfamily,    // the same design in another category
    SameDesigner,
    Contrast,       // a contrasting category, and fit for the role
};

struct FontPairing {
    const FontFamilyEntry* family = nullptr;   // the partner, in the catalogue
    PairingRole role = PairingRole::Companion;
    PairingReason reason = PairingReason::Contrast;
    int score = 0;
};

// Up to `count` partners for `family`, the best first. At most one
// Headings partner, so a text face's list is mostly text faces.
std::vector<FontPairing> SuggestPairings(const FontCatalog& catalog, const FontFamilyEntry& family,
                                         size_t count = 4);

// The family's name without its category words and numbers: "Merriweather
// Sans" -> "merriweather", "Noto Serif JP" -> "noto jp", "Source Serif 4" ->
// "source". Two families with the same stem and different categories are
// one superfamily.
std::string SuperfamilyStem(const std::string& name);

// The words for the page: "For body text", "Its sister family", ...
std::string PairingRoleLabel(PairingRole role);
std::string PairingReasonLabel(PairingReason reason);

} // namespace FontFinder
