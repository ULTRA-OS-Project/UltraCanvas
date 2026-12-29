// Apps/UltraMail/engine/UltraMailMessageFilter.cpp
// Version: 0.3.1 - Describe in the interface language (Tr / TrF)
// Version: 0.3.0 - CriteriaMatch
// Version: 0.2.0 - NewToday
// Version: 0.1.1 - Payments also takes banks and crypto exchanges
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraMailMessageFilter.h"

#include "UltraLocalisation/UltraLocalisation.h"

#include <cctype>

namespace UltraMail {

using UltraCanvas::TrF;

namespace {

std::string Lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

} // namespace

bool LooksLikePaymentSubject(const std::string& subject) {
    // Lower-cased ASCII stems (UTF-8 subjects keep their non-ASCII bytes, which
    // no stem below contains, so matching stays byte-safe).
    static const char* const kStems[] = {
        // English
        "invoice", "receipt", "payment", "your bill", "billing", "statement of account",
        "order confirmation", "amount due", "paid", "refund", "direct debit",
        // German
        "rechnung", "quittung", "zahlung", "beleg", "lastschrift", "gutschrift",
        "zahlungserinnerung", "mahnung", "bestellbest", "kontoauszug",
        // French / Spanish / Italian / Dutch / Portuguese
        "facture", "paiement", "factura", "recibo", "pago", "fattura", "ricevuta",
        "pagamento", "factuur", "betaling", "betaalbewijs", "fatura",
    };
    const std::string s = Lower(subject);
    for (const char* stem : kStems)
        if (s.find(stem) != std::string::npos) return true;
    return false;
}

bool LooksLikeSocialMedia(const std::string& fromAddr, const std::string& subject) {
    // The sender's domain (after '@', without a trailing '>').
    std::string domain = Lower(fromAddr);
    if (const auto at = domain.rfind('@'); at != std::string::npos) domain = domain.substr(at + 1);
    while (!domain.empty() && (domain.back() == '>' || domain.back() == ' ')) domain.pop_back();

    // Domains of social networks and community / messaging services, matched
    // as the domain itself or a subdomain of it ("mail.instagram.com").
    static const char* const kDomains[] = {
        "facebook.com", "facebookmail.com", "fb.com", "instagram.com", "threads.net",
        "twitter.com", "x.com", "linkedin.com", "xing.com", "tiktok.com", "snapchat.com",
        "pinterest.com", "reddit.com", "redditmail.com", "tumblr.com", "quora.com",
        "discord.com", "discordapp.com", "telegram.org", "whatsapp.com", "signal.org",
        "youtube.com", "twitch.tv", "vk.com", "ok.ru", "weibo.com", "bsky.app",
        "bsky.social", "mastodon.social", "mastodon.online", "joinmastodon.org",
        "meetup.com", "nextdoor.com", "strava.com", "goodreads.com", "flickr.com",
        "deviantart.com", "behance.net", "dribbble.com", "medium.com", "substack.com",
        "patreon.com", "vimeo.com", "soundcloud.com", "clubhouse.com", "tinder.com",
        "badoo.com", "viber.com", "line.me", "wechat.com", "kakao.com",
    };
    for (const char* d : kDomains) {
        const std::string suffix = std::string(".") + d;
        if (domain == d || (domain.size() > suffix.size() &&
                            domain.compare(domain.size() - suffix.size(), suffix.size(), suffix) == 0))
            return true;
    }
    // Self-hosted networks name themselves in the host: a Mastodon, Pleroma,
    // Friendica or Lemmy server ("mastodon.example", "social.example").
    static const char* const kHostWords[] = {
        "mastodon", "pleroma", "friendica", "lemmy", "misskey", "pixelfed", "diaspora",
    };
    for (const char* w : kHostWords)
        if (domain.find(w) != std::string::npos) return true;
    if (domain.rfind("social.", 0) == 0) return true;

    // Notification wording, as these services phrase their subjects.
    static const char* const kPhrases[] = {
        // English
        "commented on your", "replied to your", "liked your", "reacted to your",
        "mentioned you", "tagged you", "new follower", "followed you", "is now following you",
        "started following you", "sent you a message", "friend request",
        "wants to connect", "connection request", "invitation to connect",
        "shared a post", "new post from", "favourited your", "boosted your",
        "retweeted", "reposted your", "you have new notifications", "viewed your profile",
        // German
        "hat deinen beitrag", "hat ihren beitrag", "hat dich erw", "gefällt dein",
        "neue follower", "folgt dir", "freundschaftsanfrage", "kontaktanfrage",
        "hat dir eine nachricht", "hat auf deinen", "hat dein profil",
        // French / Spanish / Italian / Dutch / Portuguese
        "a commenté votre", "vous a mentionné", "nouvel abonné", "demande d'ami",
        "comentó tu", "te mencionó", "nuevo seguidor", "solicitud de amistad",
        "ha commentato", "ti ha menzionato", "nuovo follower", "richiesta di amicizia",
        "heeft gereageerd op", "nieuwe volger", "vriendschapsverzoek",
        "comentou", "novo seguidor", "pedido de amizade",
    };
    const std::string s = Lower(subject);
    for (const char* phrase : kPhrases)
        if (s.find(phrase) != std::string::npos) return true;
    return false;
}

bool FilterMatches(const MessageFilter& filter, const MessageEnvelope& message,
                   const MessageFacts& facts) {
    switch (filter.kind) {
        case MessageFilterKind::All:         return true;
        case MessageFilterKind::SameSender:  return !filter.sender.empty() &&
                                                    Lower(message.fromAddr) == Lower(filter.sender);
        case MessageFilterKind::Unread:      return facts.unread;
        case MessageFilterKind::NeedsAnswer: return facts.needsAnswer;
        case MessageFilterKind::Spam:        return facts.spam;
        case MessageFilterKind::SocialMedia:
            return (facts.brand && (*facts.brand == BrandCategory::Social ||
                                    *facts.brand == BrandCategory::Messaging)) ||
                   LooksLikeSocialMedia(message.fromAddr, message.subject);
        case MessageFilterKind::Payments:
            return (facts.brand && (*facts.brand == BrandCategory::Payment ||
                                    *facts.brand == BrandCategory::Banking ||
                                    *facts.brand == BrandCategory::Crypto)) ||
                   LooksLikePaymentSubject(message.subject);
        case MessageFilterKind::NewToday:    return facts.unread && facts.today;
    }
    return true;
}

std::string Describe(const MessageFilter& filter) {
    using UltraCanvas::Tr;
    switch (filter.kind) {
        case MessageFilterKind::All:         return Tr("All");
        case MessageFilterKind::SameSender:  return TrF("From {0}", filter.sender);
        case MessageFilterKind::Unread:      return Tr("Unread");
        case MessageFilterKind::NeedsAnswer: return Tr("Needs an answer");
        case MessageFilterKind::Spam:        return Tr("Spam");
        case MessageFilterKind::SocialMedia: return Tr("Social media");
        case MessageFilterKind::Payments:    return Tr("Payments & invoices");
        case MessageFilterKind::NewToday:    return Tr("New today");
    }
    return Tr("All");
}

namespace {

// The words of `text` (split at spaces), each of which a field must hold.
template <typename Held>
bool EveryWord(const std::string& text, const Held& held) {
    std::size_t pos = 0;
    while (pos < text.size()) {
        while (pos < text.size() && text[pos] == ' ') ++pos;
        std::size_t end = text.find(' ', pos);
        if (end == std::string::npos) end = text.size();
        if (end > pos && !held(text.substr(pos, end - pos))) return false;
        pos = end;
    }
    return true;
}

} // namespace

bool CriteriaMatch(const MessageCriteria& criteria, const MessageEnvelope& message,
                   const std::string& shownSender, const std::string& shownSubject,
                   const TextContains& contains) {
    if (criteria.dateFrom > 0 && message.date < criteria.dateFrom) return false;
    if (criteria.dateUntil > 0 && message.date >= criteria.dateUntil) return false;
    const auto has = [&](const std::string& text, const std::string& word) {
        return contains ? contains(text, word)
                        : Lower(text).find(Lower(word)) != std::string::npos;
    };
    if (!EveryWord(criteria.address, [&](const std::string& word) {
            if (has(message.fromAddr, word) || has(shownSender, word)) return true;
            for (const std::string& to : message.to)
                if (has(to, word)) return true;
            return false;
        }))
        return false;
    return EveryWord(criteria.subject,
                     [&](const std::string& word) { return has(shownSubject, word); });
}

} // namespace UltraMail
