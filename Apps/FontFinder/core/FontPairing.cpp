// Apps/FontFinder/core/FontPairing.cpp
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "FontPairing.h"

#include "FontQuery.h"

#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cctype>
#include <set>
#include <sstream>

using UltraCanvas::Tr;

namespace FontFinder {

namespace {

const std::string& PrimaryCategory(const FontFamilyEntry& family) {
    static const std::string sans = "sans-serif";
    return family.categories.empty() ? sans : family.categories.front();
}

// The partner's role, or false when its category is no partner for the family's.
bool RoleFor(const std::string& own, const std::string& other, PairingRole& role) {
    if (own == "display" || own == "handwriting") {
        role = PairingRole::BodyText;
        return other == "serif" || other == "sans-serif";
    }
    if (own == "serif" || own == "sans-serif") {
        if (other == "display") {
            role = PairingRole::Headings;
            return true;
        }
        role = PairingRole::Companion;
        return (own == "serif" && other == "sans-serif") || (own == "sans-serif" && other == "serif");
    }
    if (own == "monospace") {
        role = PairingRole::Companion;
        return other == "serif" || other == "sans-serif";
    }
    return false;
}

// The writing systems a partner must have: the family's, without the
// extended ranges and the extras every text does without.
std::vector<std::string> RequiredSubsets(const FontFamilyEntry& family) {
    static const std::set<std::string> optional = {"menu", "vietnamese", "symbols", "symbols2", "math",
                                                   "music", "emoji"};
    std::vector<std::string> required;
    for (const std::string& subset : family.subsets) {
        if (optional.count(subset)) continue;
        if (subset.size() > 4 && subset.compare(subset.size() - 4, 4, "-ext") == 0) continue;
        required.push_back(subset);
    }
    return required;
}

bool ShareDesigner(const FontFamilyEntry& a, const FontFamilyEntry& b) {
    for (const std::string& x : a.designers) {
        if (x.empty()) continue;
        const std::string lx = LowerAscii(x);
        if (lx == "various" || lx == "multiple designers") continue;
        for (const std::string& y : b.designers)
            if (LowerAscii(y) == lx) return true;
    }
    return false;
}

bool HasWeight(const std::vector<int>& weights, int weight) {
    return std::find(weights.begin(), weights.end(), weight) != weights.end();
}

// How well a text face carries a document: italics, a range of weights,
// a regular and a bold.
int TextFitness(const FontFamilyEntry& family) {
    const std::vector<int> weights = family.Weights();
    int score = 0;
    if (family.HasItalic()) score += 10;
    if (weights.size() >= 4) score += 10;
    if (HasWeight(weights, 400) && HasWeight(weights, 700)) score += 5;
    // A text face that is also listed as display or handwriting is less
    // of a workhorse.
    for (const std::string& category : family.categories)
        if (category == "display" || category == "handwriting") score -= 15;
    return score;
}

} // namespace

std::string SuperfamilyStem(const std::string& name) {
    static const std::set<std::string> categoryWords = {"sans", "serif", "slab", "mono", "display", "text"};
    std::istringstream words(LowerAscii(name));
    std::string word, stem;
    while (words >> word) {
        if (categoryWords.count(word)) continue;
        if (std::all_of(word.begin(), word.end(), [](unsigned char c) { return std::isdigit(c) != 0; })) continue;
        if (!stem.empty()) stem += ' ';
        stem += word;
    }
    return stem;
}

std::vector<FontPairing> SuggestPairings(const FontCatalog& catalog, const FontFamilyEntry& family, size_t count) {
    const std::string& own = PrimaryCategory(family);
    const std::vector<std::string> required = RequiredSubsets(family);
    const std::string stem = SuperfamilyStem(family.name);

    std::vector<FontPairing> candidates;
    for (const FontFamilyEntry& other : catalog.families) {
        if (other.id == family.id) continue;
        PairingRole role;
        if (!RoleFor(own, PrimaryCategory(other), role)) continue;
        if (!std::all_of(required.begin(), required.end(),
                         [&other](const std::string& s) { return other.HasSubset(s); }))
            continue;

        FontPairing pairing;
        pairing.family = &other;
        pairing.role = role;
        int score = 0;
        if (!stem.empty() && SuperfamilyStem(other.name) == stem) {
            score += 100;
            pairing.reason = PairingReason::Superfamily;
        } else if (ShareDesigner(family, other)) {
            score += 40;
            pairing.reason = PairingReason::SameDesigner;
        }
        if (role == PairingRole::Headings) {
            const std::vector<int> weights = other.Weights();
            if (!weights.empty() && weights.back() >= 700) score += 5;
        } else {
            score += TextFitness(other);
        }
        // Every script the family has, the extended ranges too.
        if (std::all_of(family.subsets.begin(), family.subsets.end(),
                        [&other](const std::string& s) { return other.HasSubset(s); }))
            score += 3;
        pairing.score = score;
        candidates.push_back(pairing);
    }
    std::stable_sort(candidates.begin(), candidates.end(), [](const FontPairing& a, const FontPairing& b) {
        if (a.score != b.score) return a.score > b.score;
        return LowerAscii(a.family->name) < LowerAscii(b.family->name);
    });

    std::vector<FontPairing> chosen;
    bool haveHeadings = false;
    for (const FontPairing& pairing : candidates) {
        if (chosen.size() >= count) break;
        if (pairing.role == PairingRole::Headings) {
            if (haveHeadings) continue;
            haveHeadings = true;
        }
        chosen.push_back(pairing);
    }
    return chosen;
}

std::string PairingRoleLabel(PairingRole role) {
    switch (role) {
        case PairingRole::BodyText: return Tr("For body text");
        case PairingRole::Headings: return Tr("For headings");
        case PairingRole::Companion: return Tr("A contrasting companion");
    }
    return "";
}

std::string PairingReasonLabel(PairingReason reason) {
    switch (reason) {
        case PairingReason::Superfamily: return Tr("Its sister family");
        case PairingReason::SameDesigner: return Tr("By the same designer");
        case PairingReason::Contrast: return "";
    }
    return "";
}

} // namespace FontFinder
