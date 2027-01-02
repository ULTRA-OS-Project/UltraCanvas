// Apps/UltraAdminSupport/ui/SupportUi.h
// The texts and small elements the window's parts share: times and amounts,
// who is talking in a conversation, a box of facts, a row of buttons.
//
// Author: UltraCanvas Framework / ULTRA OS
#pragma once
#ifndef ULTRAADMINSUPPORT_SUPPORTUI_H
#define ULTRAADMINSUPPORT_SUPPORTUI_H

#include "AdminPortal.h"

#include "../../UltraFeedback/ui/FeedbackUi.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace UltraAdminSupport {

using namespace UltraAdmin;
namespace Ui = UltraFeedback::Ui;
using UltraFeedback::DayText;

// ----- the texts -----
std::string MomentText(const std::string& iso);      // "2 Jan 2027 14:05", in the person's time and format; a day alone as a day
std::string AgeText(const std::string& iso);         // how long ago: "5 minutes", "3 hours", "2 days"
std::string MoneyText(const std::string& amount, const std::string& currency);   // "12,90 EUR"
// A number of the portal's ("89.50") as the person writes one ("89,50"), for a
// field, and what they typed there as the portal reads it. What is no number
// goes as it was typed: the portal says so.
std::string NumberText(const std::string& number);
std::string NumberFrom(const std::string& typed);
std::string WaitingKindText(const WaitingGroup& group);   // what a group of the waiting list is: "Refunds to decide"
std::string TrustText(const std::string& trust);     // who is talking, and what that allows
std::string AboutKindText(const std::string& kind);  // what a question is about: "A purchase"
// The portal's own words (`name`) for a state there is no text for here.
std::string OrderStatusText(const std::string& status, const std::string& name = {});
std::string PaymentText(const std::string& kind, const std::string& name = {});   // "Refund"
std::string ReportStateText(const std::string& state, const std::string& name = {});
std::string ReportAboutText(const std::string& kind, const std::string& name = {});   // "App", "Review"
std::string HistoryText(const HistoryLine& line);    // "order.refund  ·  amount: 5.00"
std::string AccountStateText(const std::string& state);

// ----- the elements -----
using Container = std::shared_ptr<UltraCanvas::UltraCanvasContainer>;

// A bordered part of a page under a title of its own.
Container MakeBox(const std::string& id, const std::string& title);
// The facts of a box: a caption and what there is, one under the other.
Container MakeFacts(const std::string& id);
void AddFact(const Container& facts, const std::string& id, const std::string& caption, const std::string& text);   // nothing for an empty text
// A line across the box.
void AddText(const Container& box, const std::string& id, const std::string& text, UltraCanvas::LabelVariant variant = UltraCanvas::LabelVariant::Body);
// Buttons under each other's line, as wide as their texts; `act` runs after
// the click is over, so it may take the button itself away.
struct Act {
    std::string id, text;
    std::function<void()> act;
    UltraCanvas::ButtonVariant variant = UltraCanvas::ButtonVariant::Standard;
};
void AddActs(const Container& box, const std::string& id, const std::vector<Act>& acts);
// An entry of a list; without `open` one to read.
std::shared_ptr<UltraCanvas::UltraCanvasCard> MakeEntry(const std::string& id, const std::string& title, const std::string& line,
                                                       std::function<void()> open);
// What was decided and done, the latest first.
void AddHistory(UltraCanvas::UltraCanvasContainer& pane, const std::string& id, const std::vector<HistoryLine>& history);

} // namespace UltraAdminSupport

#endif // ULTRAADMINSUPPORT_SUPPORTUI_H
