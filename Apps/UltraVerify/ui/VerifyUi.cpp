// Apps/UltraVerify/ui/VerifyUi.cpp
// Author: UltraCanvas Framework / ULTRA OS
#include "VerifyUi.h"

#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <chrono>
#include <cstdio>

using namespace UltraCanvas;

namespace UltraVerify {

std::string StatementText(const std::string& what, const std::string& organisation) {
    if (what == "age_16") return Tr("16 or older");
    if (what == "age_18") return Tr("18 or older");
    if (what == "acts") return TrF("May act for {0}", organisation);
    return Tr("Their identity was checked");
}

std::string HowText(const std::string& strength) {
    if (strength == "met") return Tr("Met in a video call");
    return strength == "proven" ? Tr("Proven") : Tr("Seen on the document, without a call");
}

std::string ScopeText(const std::string& scope) {
    if (scope == "age_16") return Tr("That you are 16 or older");
    if (scope == "age_18") return Tr("That you are 18 or older");
    if (scope == "verified_name") return Tr("Your name as your document has it");
    if (scope == "organisations") return Tr("The organisations you act for");
    return scope;
}

std::string StateText(const CaseShort& check) {
    if (check.state == "confirmed") return Tr("Confirmed");
    if (check.state == "refused") return Tr("Refused");
    if (check.state == "lapsed") return Tr("Over");
    return check.forYou.empty() ? Tr("With us") : Tr("Waits for you");
}

BadgeVariant StateVariant(const CaseShort& check) {
    if (check.state == "confirmed") return BadgeVariant::Successful;
    if (check.state == "refused") return BadgeVariant::Danger;
    if (check.state == "lapsed") return BadgeVariant::Neutral;
    return check.forYou.empty() ? BadgeVariant::Info : BadgeVariant::Warning;
}

std::string TitleOf(const CaseShort& check) { return check.organisation.empty() || check.aboutAPerson ? Tr("Your identity") : check.organisation; }

std::string QuestionText(const Question& question) {
    if (question.key == "identity") return Tr("Who is this person?");
    if (question.key == "exists") return Tr("Does it exist?");
    if (question.key == "them") return Tr("Is it really them?");
    if (question.key == "acts") return Tr("May somebody act for it?");
    return question.text;
}

std::string VerdictText(Verdict verdict) {
    switch (verdict) {
        case Verdict::Good: return {};
        case Verdict::NoKeys: return Tr("The keys to check it with are not here yet. Connect to the network once; after that it works without.");
        case Verdict::NoCode: return Tr("This is no code of UltraVerify's.");
        case Verdict::UnknownKey: return Tr("This code is not signed by a key of UltraVerify's.");
        case Verdict::Changed: return Tr("This code was changed after it was signed. It says nothing.");
        case Verdict::TooOld: return Tr("This code is older than five minutes. Ask for a new one.");
        case Verdict::TooEarly: return Tr("This code is from the future: one of the two clocks is wrong.");
    }
    return {};
}

std::string MomentText(const std::string& iso) {
    int y = 0, mo = 0, d = 0, h = 0, mi = 0, s = 0;
    if (std::sscanf(iso.c_str(), "%4d-%2d-%2dT%2d:%2d:%2d", &y, &mo, &d, &h, &mi, &s) != 6) return iso;
    using namespace std::chrono;
    const year_month_day day{year{y}, month{static_cast<unsigned>(mo)}, std::chrono::day{static_cast<unsigned>(d)}};
    if (!day.ok()) return iso;
    const auto at = sys_days{day} + hours{h} + minutes{mi} + seconds{s};
    return UltraLocalisation::FormatDateTime(system_clock::to_time_t(at), UltraLocalisation::DateStyle::Medium);
}

std::string MinutesText(int64_t seconds) {
    seconds = std::max<int64_t>(0, seconds);
    const std::string rest = std::to_string(seconds % 60);
    return std::to_string(seconds / 60) + (rest.size() < 2 ? ":0" : ":") + rest;
}

Choices KindChoices() {
    return {{"company", Tr("Company in a register")}, {"trader", Tr("Sole trader or freelancer")}, {"association", Tr("Association, foundation, charity or church")},
            {"school", Tr("School")}, {"university", Tr("University")}, {"authority", Tr("Public authority")}};
}

UltraAffiliates::FieldErrors ForTheForm(const FieldErrors& wrong) {
    UltraAffiliates::FieldErrors out;
    for (const auto& field : wrong) out[field.first] = UltraAffiliates::FieldError{field.second.code, field.second.message};
    return out;
}

std::shared_ptr<UltraCanvasContainer> MakeEntry(const std::string& id, const std::string& title, const std::string& text,
                                                const std::vector<std::shared_ptr<UltraCanvasUIElement>>& beside) {
    auto row = Ui::MakeRow(id, 0);
    row->size.height = CSSLayout::Dimension::Auto();
    auto words = Ui::Grow(Ui::MakeColumn(id + "Words", 2));
    words->AddChild(Ui::MakeWrapped(id + "Title", title, Ui::SizeBody(), LabelVariant::Body, FontWeight::Bold));
    if (!text.empty()) words->AddChild(Ui::MakeWrapped(id + "Text", text, Ui::SizeSmall(), LabelVariant::Muted));
    row->AddChild(words);
    for (const auto& element : beside)
        if (element) row->AddChild(element);
    return row;
}

std::shared_ptr<UltraCanvasBadge> MakeBadge(const std::string& id, const std::string& text, BadgeVariant variant) {
    return CreateBadge(id, 0, 0, text, variant);
}

} // namespace UltraVerify
