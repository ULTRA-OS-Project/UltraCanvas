// Apps/UltraFeedback/ui/FeedbackUi.cpp
// Author: UltraCanvas Framework / ULTRA OS
#include "FeedbackUi.h"

#include "UltraLocalisation/UltraLocalisation.h"

#include <cstdlib>
#include <ctime>

#ifndef ULTRAFEEDBACK_VERSION
#error "ULTRAFEEDBACK_VERSION is set by Apps/UltraFeedback/CMakeLists.txt from Docs/UltraFeedback/CHANGELOG.md"
#endif

using UltraCanvas::BadgeVariant;
using UltraCanvas::Tr;
using UltraCanvas::TrC;
using UltraCanvas::TrF;

namespace UltraFeedback {

std::string KindLabel(const std::string& kind) {
    if (kind == "error") return Tr("Error report");
    if (kind == "feature") return Tr("Feature wish");
    if (kind == "proposal") return Tr("App or service proposal");
    if (kind == "inquiry") return Tr("Programming inquiry");
    if (kind == kHelp) return TrC("a question to the team", "Help");
    return kind;
}

std::string KindPlural(const std::string& kind) {
    if (kind == "error") return Tr("Error reports");
    if (kind == "feature") return Tr("Feature wishes");
    if (kind == "proposal") return Tr("Proposals");
    if (kind == "inquiry") return Tr("Inquiries");
    if (kind == kHelp) return TrC("a question to the team", "Help");
    return kind;
}

std::string StatusLabel(const std::string& status) {
    if (status == "new") return TrC("status", "New");
    if (status == "confirmed") return Tr("Verified");
    if (status == "under_review") return Tr("Under review");
    if (status == "planned") return Tr("Planned");
    if (status == "in_progress") return Tr("In progress");
    if (status == "shipped") return Tr("Shipped");
    if (status == "declined") return Tr("Rejected");
    if (status == "duplicate") return TrC("status", "Duplicate");
    if (status == "clarifying") return Tr("Questioned");
    if (status == "forwarded") return Tr("Forwarded to email");
    if (status == "quoted") return Tr("Quoted");
    if (status == "accepted") return Tr("Accepted");
    if (status == "in_work") return Tr("In work");
    if (status == "delivered") return Tr("Delivered");
    if (status == "solved") return Tr("Solved");
    return status;
}

std::string HelpStatusLabel(const std::string& status, bool forTheTeam) {
    if (status == "clarifying") return forTheTeam ? Tr("Waiting for them") : Tr("Waiting for you");
    return StatusLabel(status);
}

std::string StatusLabel(const Item& item, bool forTheTeam) {
    return item.kind == kHelp ? HelpStatusLabel(item.status, forTheTeam) : StatusLabel(item.status);
}

BadgeVariant StatusVariant(const std::string& status) {
    if (status == "shipped" || status == "delivered" || status == "solved") return BadgeVariant::Successful;
    if (status == "planned" || status == "accepted" || status == "quoted") return BadgeVariant::Primary;
    if (status == "in_progress" || status == "in_work" || status == "forwarded") return BadgeVariant::Info;
    if (status == "confirmed" || status == "under_review" || status == "clarifying") return BadgeVariant::Warning;
    if (status == "declined") return BadgeVariant::Danger;
    return BadgeVariant::Neutral;
}

std::string FieldLabel(const std::string& name) {
    if (name == "steps") return Tr("Steps to reproduce");
    if (name == "expected") return Tr("What you expected");
    if (name == "actual") return Tr("What happened instead");
    if (name == "severity") return Tr("How bad it is");
    if (name == "app_version") return Tr("Version");
    if (name == "system") return Tr("System (only the team reads this)");
    if (name == "lib_version") return Tr("Library version or commit");
    if (name == "platform") return Tr("Platform and compiler");
    if (name == "code") return Tr("Smallest code that shows it");
    if (name == "output") return Tr("Build or program output (only the team reads this)");
    if (name == "problem") return Tr("What it would solve");
    if (name == "importance") return Tr("How important it is to you");
    if (name == "api") return Tr("The API you would like to see");
    if (name == "audience") return Tr("Who it is for");
    if (name == "alternatives") return Tr("What exists today");
    if (name == "platforms") return Tr("Platforms");
    if (name == "deadline") return Tr("Needed by");
    if (name == "budget") return Tr("Budget range (only the team reads this)");
    if (name == "contact") return Tr("How to reach you (only the team reads this)");
    return name;
}

std::vector<Choice> ChoicesOf(const std::string& field) {
    if (field == "severity")
        return {{"blocking", Tr("It stops my work")}, {"annoying", Tr("It gets in the way")}, {"cosmetic", Tr("It is a blemish")}};
    if (field == "importance")
        return {{"nice", Tr("Nice to have")}, {"important", Tr("Important")}, {"essential", Tr("I cannot work without it")}};
    return {};
}

std::vector<Choice> AboutChoices() {
    return {{"account", Tr("My account and signing in")}, {"storage", Tr("My cloud storage")}, {"order", Tr("Something I bought")},
            {"app", Tr("An app I publish")},              {"decision", Tr("A decision I got")}, {"", Tr("Something else")}};
}

std::string AboutText(const Help& help) {
    if (!help.aboutTitle.empty()) return help.aboutTitle;
    if (help.aboutKind.empty()) return {};
    for (const Choice& choice : AboutChoices())
        if (choice.value == help.aboutKind) return choice.label;
    return {};
}

std::string FieldValueText(const std::string& field, const std::string& value) {
    for (const Choice& choice : ChoicesOf(field))
        if (choice.value == value) return choice.label;
    return value;
}

std::string ProductText(const std::vector<Product>& products, const Item& item) {
    if (item.product == kOtherProduct) return item.productOther;
    if (item.product.empty()) return {};
    const Product* product = FindProduct(products, item.product);
    // A product the list no longer has (retired since) is named by its id's last part.
    std::string name = product ? product->name : item.product.substr(item.product.find('.') + 1);
    if (!item.component.empty()) name += " - " + item.component;
    return name;
}

std::string DayText(const std::string& iso) {
    // "YYYY-MM-DD...": the service's times are UTC, and a day is all that is shown.
    if (iso.size() < 10) return iso;
    std::tm day{};
    day.tm_year = std::atoi(iso.substr(0, 4).c_str()) - 1900;
    day.tm_mon = std::atoi(iso.substr(5, 2).c_str()) - 1;
    day.tm_mday = std::atoi(iso.substr(8, 2).c_str());
    if (day.tm_year < 70 || day.tm_mon < 0 || day.tm_mon > 11 || day.tm_mday < 1 || day.tm_mday > 31) return iso.substr(0, 10);
    return UltraCanvas::UltraLocalisation::FormatDate(day, UltraCanvas::UltraLocalisation::DateStyle::Medium);
}

std::string SystemText() {
#if defined(_WIN32)
    const char* name = "Windows";
#elif defined(__APPLE__)
    const char* name = "macOS";
#elif defined(__linux__)
    const char* name = "Linux";
#else
    const char* name = "Other";
#endif
    return std::string(name) + ", UltraFeedback " ULTRAFEEDBACK_VERSION;
}

} // namespace UltraFeedback
