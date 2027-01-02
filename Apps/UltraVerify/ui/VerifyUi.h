// Apps/UltraVerify/ui/VerifyUi.h
// The texts a person reads for what the service says in keys - a statement,
// a strength, a state, a verdict - and the elements the pages are built from.
// Those are UltraAffiliates' (Apps/UltraAffiliates/ui/AffiliateUi.h): the
// line, the wrapped text, the button, the section, the table, the form and
// the worker that keeps a call off the UI thread.
//
// Author: UltraCanvas Framework / ULTRA OS
#pragma once
#ifndef ULTRAVERIFY_VERIFYUI_H
#define ULTRAVERIFY_VERIFYUI_H

#include "../core/VerifyClient.h"
#include "AffiliateUi.h"

#include "UltraCanvasBadge.h"

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace UltraVerify {

namespace Ui = UltraAffiliates::Ui;
using UltraAffiliates::Async;
using UltraAffiliates::DayText;            // "2027-03-02" in the person's format
using UltraAffiliates::ErrorText;          // what a refusal means for the person
using UltraAffiliates::Trimmed;

// The choices of a list, as the service names them and as a person reads them.
using Choices = std::vector<std::pair<std::string, std::string>>;

std::string StatementText(const std::string& what, const std::string& organisation);   // "18 or older"
std::string HowText(const std::string& strength);           // "Met in a video call"
std::string ScopeText(const std::string& scope);            // what a service was told
std::string StateText(const CaseShort& check);
UltraCanvas::BadgeVariant StateVariant(const CaseShort& check);
std::string TitleOf(const CaseShort& check);                // the organisation, or "Your identity"
std::string QuestionText(const Question& question);
std::string VerdictText(Verdict verdict);
std::string MomentText(const std::string& iso);             // "2027-03-02T10:00:00Z" as the day and the time here
std::string MinutesText(int64_t seconds);                   // "4:05"
Choices KindChoices();                                      // the kinds of organisation
UltraAffiliates::FieldErrors ForTheForm(const FieldErrors& wrong);

// A bold line with a small one under it, what goes beside them at its end.
std::shared_ptr<UltraCanvas::UltraCanvasContainer>
MakeEntry(const std::string& id, const std::string& title, const std::string& text,
          const std::vector<std::shared_ptr<UltraCanvas::UltraCanvasUIElement>>& beside = {});
std::shared_ptr<UltraCanvas::UltraCanvasBadge> MakeBadge(const std::string& id, const std::string& text, UltraCanvas::BadgeVariant variant);

} // namespace UltraVerify

#endif // ULTRAVERIFY_VERIFYUI_H
