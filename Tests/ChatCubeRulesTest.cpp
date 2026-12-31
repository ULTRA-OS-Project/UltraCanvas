// Tests/ChatCubeRulesTest.cpp
// What the owner of a ChatCube ID agrees to (Apps/ChatCube/ui/ChatCubeRules.cpp):
//   - the house rules: each with an icon that is there, a title and a phrase;
//   - the reasons of a report: every rule is one, by the same name, and
//     together they are those the relay takes (Server/ChatCubeRelay,
//     chatcube_relay/reports.py: another name is refused there);
//   - the terms of service and the privacy declaration, in both languages:
//     the version they say, their sections, and nothing in them that only the
//     page on the web needs; wrapped lines joined, lists, tables, addresses
//     kept;
//   - when newer terms are to be accepted: number by number, 0.10 after 0.9.
// Argument: the repository's root. Opens no window.
// Version: 1.0.0
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework

#include "ChatCubeRules.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>

using namespace ChatCube;

namespace {

int failures = 0;

void Check(bool ok, const std::string& what) {
    if (ok) return;
    ++failures;
    std::printf("FAIL: %s\n", what.c_str());
}

bool Has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

void CheckRules(const std::filesystem::path& root) {
    std::set<std::string> reasons, rules;
    for (const ReportReason& r : ReportReasons()) {
        Check(!r.text.empty(), "a reason has words: " + r.id);
        Check(reasons.insert(r.id).second, "a reason is there once: " + r.id);
    }
    for (const HouseRule& r : HouseRules()) {
        Check(!r.title.empty() && !r.phrase.empty(), "a rule has a title and a phrase: " + r.id);
        Check(rules.insert(r.id).second, "a rule is there once: " + r.id);
        Check(reasons.count(r.id) == 1, "what a rule forbids can be reported: " + r.id);
        Check(std::filesystem::exists(root / "media/icons/chatcube" / (r.icon + ".svg")), "its icon is there: " + r.icon);
    }
    Check(!rules.empty(), "there are rules");

    // The relay's names, from its source: REASONS: dict[str, str] = { "name": "words", ... }
    std::ifstream in(root / "Server/ChatCubeRelay/chatcube_relay/reports.py");
    std::set<std::string> relays;
    std::string line;
    bool inside = false;
    while (std::getline(in, line)) {
        if (line.rfind("REASONS", 0) == 0) { inside = true; continue; }
        if (!inside) continue;
        if (!line.empty() && line[0] == '}') break;
        const size_t a = line.find('"'), b = line.find('"', a + 1);
        if (b != std::string::npos) relays.insert(line.substr(a + 1, b - a - 1));
    }
    Check(!relays.empty(), "the relay's reasons were read");
    Check(relays == reasons, "ChatCube and the relay have the same reasons");
}

void CheckText(LegalText which, bool german, const std::string& heading, const std::string& address) {
    const std::string text = LegalMarkdown(which, german);
    const std::string name = heading.substr(0, heading.find('\n'));
    Check(text.rfind(heading, 0) == 0, name + ": begins with its title");
    Check(Has(text, "**Version " + LegalVersion()), name + ": says the version");
    Check(Has(text, "\n## 1. ") && Has(text, "\n## 9. "), name + ": has its sections");
    Check(Has(text, "\n|---|"), name + ": a table's rows are lines of their own");
    Check(Has(text, address), name + ": the lines of the address stay");
    for (const char* web : {"<div", "<script", "`"}) Check(!Has(text, web), name + ": nothing for the web alone: " + web);
    // A paragraph is one line: none ends in the middle of a sentence and goes on in the next.
    std::istringstream lines(text);
    std::string line, before;
    while (std::getline(lines, line)) {
        const bool plain = !line.empty() && line[0] != '#' && line[0] != '|' && line[0] != ' ' && line[0] != '-' && line[0] != '>';
        const bool wrapped = plain && !before.empty() && before[0] != '#' && before[0] != '|' && before.back() != ' ';
        Check(!wrapped, name + ": wrapped lines are joined: " + line.substr(0, 60));
        before = line;
    }
}

void CheckVersions() {
    Check(!LegalVersion().empty(), "the texts have a version");
    Check(!MustAcceptAgain(LegalVersion()), "who accepted this version is not asked again");
    Check(!MustAcceptAgain("9999"), "nor who accepted a newer one");
    Check(MustAcceptAgain(""), "who accepted none is");
    Check(MustAcceptAgain("0"), "and who accepted an older one");
    Check(MustAcceptAgain("0.0.9"), "a longer number is not a newer one");
    Check(!MustAcceptAgain(LegalVersion() + ".0"), "a 0 at the end changes nothing");
    Check(!MustAcceptAgain(LegalVersion() + "0"), "0.10 is newer than 0.1");
    Check(LegalIsDraft() == (LegalVersion().rfind("0.", 0) == 0), "0.x is a draft");
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::printf("usage: ChatCubeRulesTest <repository>\n");
        return 2;
    }
    CheckRules(argv[1]);
    const std::string street = "An den Klippen 23  \n57462 Olpe";
    CheckText(LegalText::Terms, false, "# Terms of service", street);
    CheckText(LegalText::Terms, true, "# Nutzungsbedingungen", street);
    CheckText(LegalText::Privacy, false, "# Privacy declaration", street);
    CheckText(LegalText::Privacy, true, "# Datenschutzerkl\xC3\xA4rung", street);
    CheckVersions();
    std::printf(failures == 0 ? "ChatCubeRulesTest: all passed\n" : "ChatCubeRulesTest: %d failed\n", failures);
    return failures == 0 ? 0 : 1;
}
