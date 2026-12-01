// Apps/EmailCleaner/engine/EmailCleanerActions.cpp
// Version: 0.2.1 - the plan's and the outcome's words through Tr / TrF / TrN (UltraLocalisation)
// Version: 0.2.0 (Phase 2)
// Author: UltraCanvas Framework / ULTRA OS
#include "EmailCleanerActions.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cctype>
#include <map>
#include <string>
#include <utility>

namespace EmailCleaner {

using UltraCanvas::Tr;
using UltraCanvas::TrF;
using UltraCanvas::TrN;

namespace {

// "a", "a and b", "a, b and c" - the language's own "and" from the catalogue.
std::string JoinClauses(const std::vector<std::string>& parts) {
    std::string head;
    for (size_t i = 0; i + 1 < parts.size(); ++i) {
        if (i) head += ", ";
        head += parts[i];
    }
    if (parts.empty()) return {};
    return parts.size() == 1 ? parts.front() : TrF("{0} and {1}", head, parts.back());
}

// The category a selection reads as: the one carrying the most messages, with
// the unwanted families winning a tie. This is what the unsubscribe advice is
// judged against, so a tie must not quietly land on the benign side.
MessageCategory DominantCategory(const std::vector<AnalyzedMessage>& messages) {
    std::map<MessageCategory, int> counts;
    for (const AnalyzedMessage& m : messages) counts[m.category] += 1;

    MessageCategory best = MessageCategory::Unclassified;
    int bestCount = -1;
    for (const auto& [category, count] : counts) {
        if (count > bestCount ||
            (count == bestCount && IsUnwanted(category) && !IsUnwanted(best))) {
            best = category;
            bestCount = count;
        }
    }
    return best;
}

} // namespace

// ---- Plan ------------------------------------------------------------------

std::string ActionPlan::Describe() const {
    if (Empty()) return Tr("Nothing selected to do.");

    std::vector<std::string> parts;
    if (willBlock)
        parts.push_back(alreadyBlocked ? TrF("keep {0} blocked", blockPattern) : TrF("block {0}", blockPattern));
    if (willUnsubscribe)
        parts.push_back(TrF("unsubscribe by {0}", ToString(method)));
    if (willDelete)
        parts.push_back(TrN("move {n} message to Trash", "move {n} messages to Trash", MessageCount()));

    std::string out = TrF("{0} for {1}.", JoinClauses(parts), target.Describe());
    if (skippedWanted > 0) {
        out += " " + TrN("{n} message classified as wanted will be left alone.",
                         "{n} messages classified as wanted will be left alone.", skippedWanted);
    }
    return out;
}

ActionPlan ActionPlanner::Plan(const ActionRequest& request,
                               const std::string& accountId) const {
    ActionPlan plan;
    plan.target = request.target;
    if (!request.target.Valid()) {
        plan.warnings.push_back(Tr("No sender or domain selected."));
        return plan;
    }

    // The selection, as a store filter.
    MessageFilter filter;
    filter.accountId = accountId;
    if (request.target.IsDomain()) filter.senderDomain = request.target.domain;
    else                           filter.senderAddr   = request.target.senderAddr;

    std::vector<AnalyzedMessage> messages;
    store_.ListMessages(filter, messages);
    plan.category = DominantCategory(messages);

    // ---- Block -------------------------------------------------------------
    if (request.block) {
        plan.willBlock = true;
        plan.blockPattern = request.target.IsDomain() ? request.target.domain
                                                      : request.target.senderAddr;
        plan.alreadyBlocked =
            store_.IsBlocked(request.target.senderAddr, request.target.domain);
        if (request.target.IsDomain()) {
            plan.warnings.push_back(
                TrF("Blocking the whole of {0} covers every sender under it, including any you still want.",
                    request.target.domain));
        }
    }

    // ---- Unsubscribe -------------------------------------------------------
    if (request.unsubscribe) {
        bool found = false;
        store_.GetUnsubscribeOffer(filter, plan.unsubscribe.mailto,
                                   plan.unsubscribe.mailtoSubject,
                                   plan.unsubscribe.httpUrl,
                                   plan.unsubscribe.oneClick, found);
        plan.method = ChooseMethod(plan.unsubscribe);
        plan.advice = AdviseUnsubscribe(plan.category, plan.unsubscribe);

        // Only the two advice values the app can act on unattended actually
        // schedule the step. Everything else is reported, not performed.
        plan.willUnsubscribe = (plan.advice == UnsubscribeAdvice::Recommended);

        if (plan.advice != UnsubscribeAdvice::Recommended)
            plan.warnings.push_back(DescribeAdvice(plan.advice, plan.category));
        if (plan.advice == UnsubscribeAdvice::NeedsBrowser && !plan.unsubscribe.httpUrl.empty())
            plan.warnings.push_back(TrF("Open by hand: {0}", plan.unsubscribe.httpUrl));
    }

    // ---- Delete ------------------------------------------------------------
    if (request.deleteMail) {
        plan.willDelete = true;
        plan.messages.reserve(messages.size());
        for (const AnalyzedMessage& m : messages) {
            if (request.unwantedOnly && !IsUnwanted(m.category)) {
                ++plan.skippedWanted;
                continue;
            }
            plan.messages.push_back(PlannedMessage{ m.accountId, m.folder, m.uid,
                                                    m.subject, m.category, m.messageId });
        }
        if (plan.messages.empty()) {
            plan.willDelete = false;
            plan.warnings.push_back(Tr("No messages match — nothing would be moved."));
        }

        // Moving mail the analysis thinks is wanted is the mistake worth
        // catching before it happens, not after.
        const int wanted = static_cast<int>(
            std::count_if(plan.messages.begin(), plan.messages.end(),
                          [](const PlannedMessage& m) { return !IsUnwanted(m.category); }));
        if (wanted > 0) {
            plan.warnings.push_back(
                TrN("{n} message is classified as wanted (personal, newsletter or notification) and "
                    "would be moved too.",
                    "{n} messages are classified as wanted (personal, newsletter or notification) and "
                    "would be moved too.", wanted));
        }
    }

    return plan;
}

// ---- Execution -------------------------------------------------------------

std::string ActionOutcome::Describe() const {
    std::vector<std::string> parts;
    if (blocked > 0)      parts.push_back(Tr("blocked the sender"));
    if (unsubscribed > 0) parts.push_back(Tr("sent the unsubscribe request"));
    if (moved > 0)        parts.push_back(TrN("moved {n} message to Trash", "moved {n} messages to Trash", moved));
    if (parts.empty() && failed == 0) return Tr("Nothing to do.");

    std::string out;
    for (size_t i = 0; i < parts.size(); ++i) {
        if (i) out += ", ";
        out += parts[i];
    }
    if (!out.empty()) out[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(out[0])));
    if (failed > 0) {
        if (!out.empty()) out += ". ";
        out += TrN("{n} step failed", "{n} steps failed", failed);
        if (!errors.empty()) out += ": " + errors.front();
    }
    if (!out.empty() && out.back() != '.') out += ".";
    return out;
}

ActionOutcome ActionExecutor::Execute(const ActionPlan& plan) {
    ActionOutcome outcome = ExecuteLocal(plan);
    ExecuteRemote(plan, outcome);
    RecordMoves(outcome);
    return outcome;
}

void ActionExecutor::RecordMoves(ActionOutcome& outcome) {
    if (outcome.movedMessages.empty()) return;
    std::vector<AnalyzedMessage> moved;
    moved.reserve(outcome.movedMessages.size());
    for (const PlannedMessage& m : outcome.movedMessages) {
        AnalyzedMessage row;
        row.accountId = m.accountId;
        row.folder    = m.folder;
        row.uid       = m.uid;
        row.messageId = m.messageId;
        moved.push_back(std::move(row));
    }
    const UltraDbResult r = store_.RecordMovedAway(moved, now);
    if (!r) {
        // The mail did move; only the analysis still shows it until the next
        // re-analyse. Worth saying, not worth calling the action failed.
        outcome.errors.push_back(TrF("the moved messages are still listed here: {0}", r.message));
    }
}

ActionOutcome ActionExecutor::ExecuteLocal(const ActionPlan& plan) {
    ActionOutcome outcome;
    if (plan.Empty()) return outcome;

    // ---- Block: local, and first, so a failure further on still leaves the
    // sender blocked rather than requiring the user to try again.
    if (plan.willBlock && !plan.blockPattern.empty()) {
        BlockEntry entry;
        entry.pattern  = plan.blockPattern;
        entry.isDomain = plan.target.IsDomain();
        entry.reason   = ToString(plan.category);   // the key: shown in the person's language by ReasonLabel
        entry.added    = now;   // 0 unless the caller stamped a clock
        const UltraDbResult r = store_.AddBlock(entry);
        if (r) {
            outcome.blocked = 1;
            store_.ApplyBlocklistToMessages();
        } else {
            outcome.ok = false;
            ++outcome.failed;
            outcome.errors.push_back(TrF("could not block: {0}", r.message));
        }
    }

    return outcome;
}

void ActionExecutor::ExecuteRemote(const ActionPlan& plan, ActionOutcome& outcome) {
    if (plan.Empty()) return;

    // ---- Unsubscribe -------------------------------------------------------
    if (plan.willUnsubscribe) {
        if (!backend_) {
            outcome.ok = false;
            ++outcome.failed;
            outcome.errors.push_back(Tr("no mail connection: cannot unsubscribe"));
        } else {
            std::string error;
            bool sent = false;
            switch (plan.method) {
                case UnsubscribeMethod::OneClickPost:
                    sent = backend_->PostOneClick(plan.unsubscribe.httpUrl, error);
                    break;
                case UnsubscribeMethod::MailTo: {
                    // The account the mail came to is the one that has to ask
                    // to be removed; any of the planned messages names it.
                    const std::string account =
                        plan.messages.empty() ? std::string() : plan.messages.front().accountId;
                    sent = backend_->SendUnsubscribeMail(
                        account, plan.unsubscribe.mailto,
                        plan.unsubscribe.mailtoSubject.empty() ? "unsubscribe"
                                                               : plan.unsubscribe.mailtoSubject,
                        error);
                    break;
                }
                default:
                    error = Tr("no unattended unsubscribe method");
                    break;
            }
            if (sent) {
                outcome.unsubscribed = 1;
            } else {
                outcome.ok = false;
                ++outcome.failed;
                outcome.errors.push_back(TrF("unsubscribe failed: {0}", error));
            }
        }
    }

    // ---- Delete ------------------------------------------------------------
    if (plan.willDelete) {
        if (!backend_) {
            outcome.ok = false;
            ++outcome.failed;
            outcome.errors.push_back(Tr("no mail connection: cannot move messages"));
        } else {
            const int total = plan.MessageCount();
            int done = 0;
            for (const PlannedMessage& m : plan.messages) {
                std::string error;
                if (backend_->MoveToTrash(m.accountId, m.folder, m.uid, error)) {
                    ++outcome.moved;
                    outcome.movedMessages.push_back(m);
                } else {
                    outcome.ok = false;
                    ++outcome.failed;
                    // One line per failure would drown a large run; keep the
                    // first few and the count carries the rest.
                    if (outcome.errors.size() < 5)
                        outcome.errors.push_back(TrF("could not move uid {0}: {1}", std::to_string(m.uid), error));
                }
                if (onProgress) onProgress(++done, total);
            }
        }
    }
}

} // namespace EmailCleaner
