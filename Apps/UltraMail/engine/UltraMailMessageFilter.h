// Apps/UltraMail/engine/UltraMailMessageFilter.h
// "Show emails ▸" in the message list's menu: narrow the list to one kind of
// mail - from the same sender, unread, needing an answer, spam, social media,
// payments and invoices. The list computes each message's facts from what it
// already holds (flags, the needs-answer list, the sender badge, the brand
// registry); this decides which messages a filter keeps. Headless.
// Version: 0.3.0 - MessageCriteria: the filter panel's conditions (an address, the
//                  subject, a span of days), which narrow the list together
// Version: 0.2.0 - NewToday (the account bar's first counter, clicked);
//                  MessageFacts::today; MessageFilter ==
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraMailSenderBrands.h"
#include "UltraMailTypes.h"

#include <cstdint>
#include <functional>
#include <optional>
#include <string>

namespace UltraMail {

enum class MessageFilterKind {
    All = 0,        // no filter
    SameSender,     // from MessageFilter::sender
    Unread,
    NeedsAnswer,
    Spam,           // the sender badge says spam or scam
    SocialMedia,    // from a social network or messaging service
    Payments,       // a payment service, bank or crypto exchange, or an invoice /
                    // receipt / payment subject
    NewToday        // unread and dated today - the account bar's "New today"
};

struct MessageFilter {
    MessageFilterKind kind = MessageFilterKind::All;
    std::string sender;      // SameSender: the address (compared case-insensitively)

    bool Active() const { return kind != MessageFilterKind::All; }
    bool operator==(const MessageFilter&) const = default;
};

// What the list knows about one message, beyond its envelope.
struct MessageFacts {
    bool unread = false;
    bool needsAnswer = false;
    bool today = false;                         // dated since local midnight
    bool spam = false;                          // badge class Spam or Scam
    std::optional<BrandCategory> brand;         // the sender's registered service
};

bool FilterMatches(const MessageFilter& filter, const MessageEnvelope& message,
                   const MessageFacts& facts);

// Whether a message looks like a social network's notification even when the
// sender is not in the brand registry: a domain of a social network, a
// messaging or community service (including Mastodon / fediverse servers),
// or a notification subject ("commented on your post", "new follower",
// "mentioned you", "hat deinen Beitrag kommentiert", ...).
bool LooksLikeSocialMedia(const std::string& fromAddr, const std::string& subject);

// Whether a subject reads like an invoice, a receipt, a bill or a payment
// notice (English, German, French, Spanish, Italian, Dutch, Portuguese).
bool LooksLikePaymentSubject(const std::string& subject);

// The filter in words, for the list title: "Unread", "From anna@x.example", ...
std::string Describe(const MessageFilter& filter);

// The filter panel above the list (the funnel beside the search field): the
// conditions a message must meet, all of those that are set. They narrow the
// list together with the "Show emails" kind and the search field.
struct MessageCriteria {
    // Every word occurs in an address of the message - the sender's (or
    // their name) or a recipient's: "anna", "@example.com".
    std::string address;
    // Every word occurs in the subject.
    std::string subject;
    // Dated at or after `dateFrom` and before `dateUntil` (epoch seconds;
    // 0: open at that end). The panel gives the start of its first day and
    // the start of the day after its last, in local time.
    int64_t dateFrom = 0;
    int64_t dateUntil = 0;

    bool Active() const {
        return !address.empty() || !subject.empty() || dateFrom > 0 || dateUntil > 0;
    }
    // How many of the conditions are set (the dates count as one).
    int Count() const {
        return (address.empty() ? 0 : 1) + (subject.empty() ? 0 : 1) +
               (dateFrom > 0 || dateUntil > 0 ? 1 : 0);
    }
    bool operator==(const MessageCriteria&) const = default;
};

// Whether `text` holds `word`, ignoring case. The engine's own compares ASCII
// letters; the list hands in the Unicode one, so "ü" finds "Ü".
using TextContains = std::function<bool(const std::string& text, const std::string& word)>;

// Whether a message meets every condition set. `shownSender` and
// `shownSubject` are the sender's name and the subject as the row shows them
// (decoded); the envelope gives the addresses and the date.
bool CriteriaMatch(const MessageCriteria& criteria, const MessageEnvelope& message,
                   const std::string& shownSender, const std::string& shownSubject,
                   const TextContains& contains = {});

} // namespace UltraMail
