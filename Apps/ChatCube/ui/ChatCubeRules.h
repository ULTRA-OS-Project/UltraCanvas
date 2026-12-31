// Apps/ChatCube/ui/ChatCubeRules.h
// What somebody agrees to before ChatCube makes them an ID, in words: the
// terms of service and the privacy declaration, which come with the program,
// the house rules they tick one by one (ChatCubeTermsPage.h), and the reasons
// a report can have on ChatCube's own network (ChatCubeReportWindow.h).
//
// The texts are Docs/Legal/Terms/ChatCube*.md and Docs/Legal/Privacy/
// ChatCube*.md, compiled in by the build (LegalTexts.cpp.in), so the program
// can always show the very text that is accepted. Their version is the one
// they carry in their first lines ("**Version 0.1").
//
// A rule and a reason that are about the same thing have the same id, which
// is the relay's (Server/ChatCubeRelay/chatcube_relay/reports.py); the rules
// are section 7.2 of the terms in short. A change to one is a change to all
// three (Tests/ChatCubeRulesTest.cpp).
// Version: 0.1.0
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <string>
#include <vector>

namespace ChatCube {

struct HouseRule {
    std::string id;         // "violence"
    std::string icon;       // media/icons/chatcube/<icon>.svg
    std::string title;      // "No violence"
    std::string phrase;     // what that means, in a sentence
};
std::vector<HouseRule> HouseRules();

struct ReportReason {
    std::string id;         // the relay's
    std::string text;
};
std::vector<ReportReason> ReportReasons();

// ---- the texts ----------------------------------------------------------------
enum class LegalText { Terms, Privacy };

// The text in Markdown, in German or in English (the two it is written in).
std::string LegalMarkdown(LegalText text, bool german);
// Whether somebody with this user interface reads it in German first.
bool ReadsGermanFirst();
// The version of the two texts this ChatCube brings.
std::string LegalVersion();
// Whether that version is a draft: 0.x, not reviewed yet. A new ID's owner
// is shown it; nobody who has an ID already is asked to accept one.
bool LegalIsDraft();
// Whether the texts are newer than those accepted ("" for none).
bool MustAcceptAgain(const std::string& acceptedVersion);

} // namespace ChatCube
