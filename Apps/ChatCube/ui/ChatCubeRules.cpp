// Apps/ChatCube/ui/ChatCubeRules.cpp
// The house rules, the reasons of a report and the legal texts - see the
// header.
// Version: 0.1.0
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework / ULTRA OS

#include "ChatCubeRules.h"
#include "ChatCubeLegalTexts.h"

#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cstdlib>
#include <sstream>

using namespace UltraCanvas;

namespace ChatCube {

std::vector<HouseRule> HouseRules() {
    return {
        {"child-abuse", "rules/children", Tr("No sexual abuse of children"),
         Tr("Nothing that sexualises anyone under 18 - no pictures, no words, no contact.")},
        {"violence", "rules/violence", Tr("No violence"),
         Tr("No threats, and no promoting of violence against any person or group.")},
        {"hate", "rules/hate", Tr("No racism, no hatred"),
         Tr("Nobody is attacked for their origin, skin colour, religion, gender, sexuality or disability.")},
        {"drugs-weapons", "rules/drugs-weapons", Tr("No drugs, no weapons"),
         Tr("No selling, buying or arranging of drugs, weapons or other forbidden goods.")},
        {"terrorism", "rules/terrorism", Tr("No terrorism, no serious crime"),
         Tr("No planning of it, no money for it, no praise and no recruiting.")},
        {"harassment", "rules/harassment", Tr("No harassment"),
         Tr("No stalking, blackmail or bullying - whoever wants to be left alone is left alone.")},
        {"intimate", "rules/intimate", Tr("Nothing intimate without consent"),
         Tr("No intimate pictures and no private data of others unless they agreed to it.")},
        {"fraud", "rules/fraud", Tr("No fraud, no spam"),
         Tr("No scams, no pretending to be somebody else, no unasked advertising.")},
    };
}

std::vector<ReportReason> ReportReasons() {
    return {
        {"child-abuse", Tr("Sexual abuse of children")},
        {"violence", Tr("Violence or threats")},
        {"hate", Tr("Racism or hatred")},
        {"drugs-weapons", Tr("Drugs, weapons or other forbidden goods")},
        {"terrorism", Tr("Terrorism or other serious crime")},
        {"harassment", Tr("Harassment, stalking or blackmail")},
        {"intimate", Tr("Intimate pictures or private data without consent")},
        {"fraud", Tr("Fraud, spam or a false name")},
        {"other", Tr("Something else")},
    };
}

std::string LegalMarkdown(LegalText text, bool german) {
    const char* const raw = text == LegalText::Terms ? (german ? kTermsGerman : kTermsEnglish)
                                                     : (german ? kPrivacyGerman : kPrivacyEnglish);
    // What is for the published web page alone (the box the store's plans
    // are written into) is a line of HTML: nothing to read here.
    // And its lines end where the file's do: a paragraph, a point of a list
    // or a quote is one line here, which the window breaks at its own width.
    std::istringstream in(raw);
    std::string line, out, block;
    const auto flush = [&out, &block]() {
        if (!block.empty()) out += block + "\n";
        block.clear();
    };
    while (std::getline(in, line)) {
        if (line.rfind("<div", 0) == 0 || line.rfind("<script", 0) == 0) continue;
        // `code` is for the page on the web; here it would only stand out.
        line.erase(std::remove(line.begin(), line.end(), '`'), line.end());
        const size_t first = line.find_first_not_of(' ');
        if (first == std::string::npos) {
            flush();
            out += "\n";
            continue;
        }
        const char mark = line[first];
        const bool quote = mark == '>';
        // A heading, a row of a table, a point of a list: a line of its own.
        const bool alone = mark == '#' || mark == '|';
        const bool point = mark == '-' && first + 1 < line.size() && line[first + 1] == ' ';
        const bool goesOn = !block.empty() && !alone && !point && quote == (block[0] == '>');
        if (!goesOn) {
            flush();
            block = line;
        } else {
            const size_t words = quote ? line.find_first_not_of("> ") : first;
            if (words != std::string::npos) block += " " + line.substr(words);
        }
        // (Two spaces at the end of a line are Markdown's break: an address.)
        if (alone || (line.size() > 2 && line.compare(line.size() - 2, 2, "  ") == 0)) flush();
    }
    flush();
    return out;
}

bool ReadsGermanFirst() { return UltraLocalisation::CurrentLanguage().rfind("de", 0) == 0; }

std::string LegalVersion() { return kLegalVersion; }

bool LegalIsDraft() { return std::strtol(kLegalVersion, nullptr, 10) == 0; }

bool MustAcceptAgain(const std::string& acceptedVersion) {
    if (acceptedVersion.empty()) return true;
    // Number by number: 0.10 is newer than 0.9.
    std::istringstream ours(kLegalVersion), theirs(acceptedVersion);
    std::string a, b;
    while (true) {
        const bool moreOurs = static_cast<bool>(std::getline(ours, a, '.'));
        const bool moreTheirs = static_cast<bool>(std::getline(theirs, b, '.'));
        if (!moreOurs && !moreTheirs) return false;
        const long left = moreOurs ? std::strtol(a.c_str(), nullptr, 10) : 0;
        const long right = moreTheirs ? std::strtol(b.c_str(), nullptr, 10) : 0;
        if (left != right) return left > right;
    }
}

} // namespace ChatCube
