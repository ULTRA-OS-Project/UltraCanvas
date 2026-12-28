// Apps/UltraMail/engine/UltraMailNewMail.cpp
// See UltraMailNewMail.h.
// Version: 0.2.0 - every text goes through Tr
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraMailNewMail.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include "UltraCanvasNotificationActivation.h"   // EncodeNotificationQuery / DecodeNotificationQuery

#include <algorithm>

using UltraCanvas::Tr;
using UltraCanvas::TrF;
using UltraCanvas::TrN;

namespace UltraMail {

namespace {

constexpr const char* kInbox = "INBOX";

// Newest first: by date, then by UID for mail of the same second.
bool Newer(const MessageEnvelope& a, const MessageEnvelope& b) {
    if (a.date != b.date) return a.date > b.date;
    return a.uid > b.uid;
}

// Empty when the message names no sender.
std::string SenderOf(const MessageEnvelope& m) {
    return m.fromName.empty() ? m.fromAddr : m.fromName;
}

std::string SubjectOf(const MessageEnvelope& m) {
    std::string subject = m.subject;
    // One line: a folded or broken subject would break the notification's
    // layout into several.
    std::replace(subject.begin(), subject.end(), '\n', ' ');
    std::replace(subject.begin(), subject.end(), '\r', ' ');
    return subject.empty() ? Tr("(no subject)") : subject;
}

} // namespace

bool NewMailTracker::IsNew(const MessageEnvelope& m, int64_t inboxMaxUid) {
    if (inboxMaxUid <= 0) return false;                       // the first download: history
    if (m.folder != kInbox) return false;
    if (m.uid <= inboxMaxUid) return false;                   // held before, or a repaired gap
    if (m.flags & (Flag_Seen | Flag_Deleted | Flag_Draft)) return false;
    return true;
}

void NewMailTracker::Begin(const std::string& accountId, int64_t inboxMaxUid) {
    std::lock_guard<std::mutex> lock(mutex_);
    Pending& p = pending_[accountId];
    if (p.active++ == 0) {
        p.watermark = inboxMaxUid;
        p.announce = true;
        p.uids.clear();
        p.summary = NewMailSummary{};
        p.summary.accountId = accountId;
    }
}

void NewMailTracker::Note(const MessageEnvelope& m) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = pending_.find(m.accountId);
    if (it == pending_.end() || it->second.active == 0) return;
    Pending& p = it->second;
    if (!IsNew(m, p.watermark)) return;
    if (!p.uids.insert(m.uid).second) return;
    ++p.summary.count;
    auto& latest = p.summary.latest;
    latest.insert(std::upper_bound(latest.begin(), latest.end(), m, Newer), m);
    if (latest.size() > kNewMailNamed) latest.pop_back();
}

NewMailSummary NewMailTracker::Finish(const std::string& accountId, bool announce) {
    std::lock_guard<std::mutex> lock(mutex_);
    NewMailSummary out;
    out.accountId = accountId;
    auto it = pending_.find(accountId);
    if (it == pending_.end() || it->second.active == 0) return out;
    Pending& p = it->second;
    if (!announce) p.announce = false;
    if (--p.active > 0) return out;
    if (p.announce) out = std::move(p.summary);
    pending_.erase(it);
    return out;
}

NewMailText FormatNewMail(const NewMailSummary& summary, const std::string& accountLabel) {
    NewMailText text;
    if (summary.count <= 0) return text;
    if (summary.count == 1 && !summary.latest.empty()) {
        const MessageEnvelope& m = summary.latest.front();
        const std::string sender = SenderOf(m);
        text.summary = sender.empty() ? Tr("New mail from an unknown sender") : TrF("New mail from {0}", sender);
        text.body = SubjectOf(m);
        if (!accountLabel.empty()) text.body += "\n" + TrF("to {0}", accountLabel);
        return text;
    }
    text.summary = accountLabel.empty()
        ? TrN("{n} new message", "{n} new messages", summary.count)
        : TrF(TrN("{n} new message for {0}", "{n} new messages for {0}", summary.count), accountLabel);
    for (const auto& m : summary.latest) {
        if (!text.body.empty()) text.body += "\n";
        const std::string sender = SenderOf(m);
        text.body += (sender.empty() ? Tr("Unknown sender") : sender) + ": " + SubjectOf(m);
    }
    const int named = static_cast<int>(summary.latest.size());
    if (summary.count > named) text.body += "\n" + TrN("and {n} more", "and {n} more", summary.count - named);
    return text;
}

std::string NewMailLaunch(const NewMailTarget& target) {
    std::vector<std::pair<std::string, std::string>> fields = {{"account", target.accountId}};
    if (!target.folder.empty()) fields.emplace_back("folder", target.folder);
    if (target.uid > 0) fields.emplace_back("uid", std::to_string(target.uid));
    return UltraCanvas::EncodeNotificationQuery(fields);
}

bool ParseNewMailLaunch(const std::string& launch, NewMailTarget& out) {
    const auto fields = UltraCanvas::DecodeNotificationQuery(launch);
    auto account = fields.find("account");
    if (account == fields.end() || account->second.empty()) return false;
    NewMailTarget target;
    target.accountId = account->second;
    if (auto folder = fields.find("folder"); folder != fields.end()) target.folder = folder->second;
    if (auto uid = fields.find("uid"); uid != fields.end()) {
        // Digits only: anything else names no message.
        int64_t value = 0;
        bool digits = !uid->second.empty() && uid->second.size() <= 18;
        for (char c : uid->second) {
            if (c < '0' || c > '9') { digits = false; break; }
            value = value * 10 + (c - '0');
        }
        if (digits) target.uid = value;
    }
    out = target;
    return true;
}

} // namespace UltraMail
