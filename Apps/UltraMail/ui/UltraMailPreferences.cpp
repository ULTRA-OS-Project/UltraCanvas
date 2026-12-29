// Apps/UltraMail/ui/UltraMailPreferences.cpp
// Version: 0.22.0 - CheckMailEveryLabel; the choices' labels in the reader's language
// Version: 0.21.0 - spell_auto_correct
// Version: 0.20.0 - spell_check, spell_language, spell_auto_language (the compose window)
// Version: 0.19.0 - warn_stranger_replies
// Version: 0.18.0 - warn_counterfeits, warn_seo_offers
// Version: 0.17.0 - strip_* (Settings > Display > Email warnings)
// Version: 0.16.0 - send_notification (popup / status-bar)
// Version: 0.15.0 - attachments (bottom / right)
// Version: 0.14.0 - warn_loan_offers
// Version: 0.13.0 - switch_on_quiet_sec (alerts wait after the computer was switched on)
// Version: 0.12.0 - folder_tree_content (current / all), account_order
// Version: 0.11.0 - trusted_senders, blocked_senders
// Version: 0.10.0 - warn_* (Settings > Spam/scam warnings)
// Version: 0.9.0 - notify_new_mail (a notification on screen when new mail arrives)
// Version: 0.8.0 - fetch_site_icons (website icons of other senders)
// Version: 0.7.0 - check_mail_every_sec (how often new mail is checked)
// Version: 0.6.0 - list_sort (the message list's order)
// Version: 0.5.0 - needs_answer_max_age_days, needs_answer_only_written_to
// Version: 0.4.0 - link_display (status-bar / tooltip)
// Version: 0.3.0 - folder_tree_width_mode (auto / fixed) and folder_tree_width (px)
// Version: 0.2.0 - remote_images, trusted_image_domains, message_view,
//                  message_text_size
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraMailPreferences.h"
#include "UltraCanvasPathUtf8.h"   // PathFromUtf8
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <string>

using UltraCanvas::Tr;
using UltraCanvas::TrN;

namespace UltraMail {

namespace {

std::string Trim(const std::string& s) {
    std::size_t b = 0, e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

// "true"/"1"/"yes"/"on" (case-insensitive) → true; anything else → false.
bool ParseBool(const std::string& v) {
    std::string t = Trim(v);
    for (char& c : t) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return t == "true" || t == "1" || t == "yes" || t == "on";
}

} // namespace

bool Preferences::Load(const std::string& path) {
    std::ifstream file(UltraCanvas::PathFromUtf8(path));
    if (!file.is_open()) return false;   // absent file: caller keeps defaults

    std::string line;
    while (std::getline(file, line)) {
        // Strip comments and blank lines; split on the first '='.
        const std::string trimmed = Trim(line);
        if (trimmed.empty() || trimmed[0] == '#' || trimmed[0] == ';' ||
            trimmed[0] == '[') {
            continue;   // comments and any [section] headers are ignored
        }
        const std::size_t eq = trimmed.find('=');
        if (eq == std::string::npos) continue;
        const std::string key   = Trim(trimmed.substr(0, eq));
        const std::string value = trimmed.substr(eq + 1);
        if (key == "reading_pane")       showReadingPane  = ParseBool(value);
        if (key == "fetch_sender_icons") fetchSenderIcons = ParseBool(value);
        if (key == "notify_new_mail")    notifyNewMail    = ParseBool(value);
        if (key == "fetch_site_icons")   fetchSiteIcons   = ParseBool(value);
        if (key == "warn_phishing")       scamWarnings.phishing      = ParseBool(value);
        if (key == "warn_romance")        scamWarnings.romance       = ParseBool(value);
        if (key == "warn_advance_fee")    scamWarnings.advanceFee    = ParseBool(value);
        if (key == "warn_loan_offers")    scamWarnings.loanOffers    = ParseBool(value);
        if (key == "warn_government")     scamWarnings.government    = ParseBool(value);
        if (key == "warn_crypto_scams")   scamWarnings.cryptoScams   = ParseBool(value);
        if (key == "warn_crypto_caution") scamWarnings.cryptoCaution = ParseBool(value);
        if (key == "warn_attachments")    scamWarnings.attachments   = ParseBool(value);
        if (key == "warn_spam_flag")      scamWarnings.spamFlag      = ParseBool(value);
        if (key == "warn_counterfeits")   scamWarnings.counterfeits  = ParseBool(value);
        if (key == "warn_seo_offers")     scamWarnings.seoOffers     = ParseBool(value);
        if (key == "warn_stranger_replies") scamWarnings.strangerReplies = ParseBool(value);
        if (key == "strip_phishing")       warningStrip.phishing      = ParseBool(value);
        if (key == "strip_scam")           warningStrip.scam          = ParseBool(value);
        if (key == "strip_romance")        warningStrip.romance       = ParseBool(value);
        if (key == "strip_loan")           warningStrip.loan          = ParseBool(value);
        if (key == "strip_crypto_scam")    warningStrip.cryptoScam    = ParseBool(value);
        if (key == "strip_crypto_caution") warningStrip.cryptoCaution = ParseBool(value);
        if (key == "strip_suspicious")     warningStrip.suspicious    = ParseBool(value);
        if (key == "trusted_senders" || key == "blocked_senders") {
            // Comma-separated addresses; a blocked "@example.com" is a domain.
            const bool blockList = key == "blocked_senders";
            std::set<std::string>& list = blockList ? senderLists.blocked : senderLists.trusted;
            std::size_t start = 0;
            while (start <= value.size()) {
                std::size_t comma = value.find(',', start);
                if (comma == std::string::npos) comma = value.size();
                const std::string entry =
                    SenderLists::Entry(value.substr(start, comma - start), blockList);
                if (!entry.empty()) list.insert(entry);
                start = comma + 1;
            }
        }
        if (key == "remote_images") {
            const std::string v = Trim(value);
            remoteImages = v == "always" ? RemoteImagePolicy::LoadAlways
                         : v == "never"  ? RemoteImagePolicy::LoadNever
                                         : RemoteImagePolicy::LoadTrusted;
        }
        if (key == "message_view") showHtml = Trim(value) != "plain";
        if (key == "message_text_size") {
            try { messageTextSize = std::clamp(std::stoi(Trim(value)), 9, 24); }
            catch (...) { /* keeps the default */ }
        }
        // The width is kept while the tree fits its names, so switching back
        // to a fixed width finds the number last chosen.
        if (key == "folder_tree_width_mode")
            folderTreeWidthMode = Trim(value) == "fixed" ? FolderTreeWidthMode::FixedWidth
                                                         : FolderTreeWidthMode::FitToText;
        if (key == "folder_tree_width") {
            try {
                folderTreeWidth = std::clamp(std::stoi(Trim(value)), kFolderTreeMinWidth,
                                             kFolderTreeMaxWidth);
            }
            catch (...) { /* keeps the default */ }
        }
        if (key == "attachments")
            attachmentPlacement = Trim(value) == "right" ? AttachmentPlacement::Right
                                                         : AttachmentPlacement::Bottom;
        if (key == "folder_tree_content")
            folderTreeContent = Trim(value) == "current" ? FolderTreeContent::CurrentAccount
                                                         : FolderTreeContent::AllAccounts;
        if (key == "account_order") {
            accountOrder.clear();
            std::size_t start = 0;
            while (start <= value.size()) {
                std::size_t comma = value.find(',', start);
                if (comma == std::string::npos) comma = value.size();
                std::string id = Trim(value.substr(start, comma - start));
                if (!id.empty() &&
                    std::find(accountOrder.begin(), accountOrder.end(), id) == accountOrder.end())
                    accountOrder.push_back(id);
                start = comma + 1;
            }
        }
        if (key == "send_notification")
            sendNotification = Trim(value) == "status-bar" ? SendNotification::StatusBar
                                                           : SendNotification::Popup;
        if (key == "spell_check")         spellCheck        = ParseBool(value);
        if (key == "spell_language")      spellLanguage     = Trim(value);
        if (key == "spell_auto_language") spellAutoLanguage = ParseBool(value);
        if (key == "spell_auto_correct")  spellAutoCorrect  = ParseBool(value);
        if (key == "link_display")
            linkDisplay = Trim(value) == "tooltip" ? LinkDisplay::Tooltip
                                                   : LinkDisplay::StatusBar;
        if (key == "needs_answer_max_age_days") {
            try { needsAnswerMaxAgeDays = std::clamp(std::stoi(Trim(value)), 0, 3650); }
            catch (...) { /* keeps the default */ }
        }
        if (key == "needs_answer_only_written_to") needsAnswerOnlyWrittenTo = ParseBool(value);
        if (key == "list_sort") listSort = MessageSort::FromString(value);
        if (key == "check_mail_every_sec") {
            try { checkMailEverySec = NearestCheckMailChoice(std::stoi(Trim(value))); }
            catch (...) { /* keeps the default */ }
        }
        if (key == "switch_on_quiet_sec") {
            try { switchOnQuietSec = NearestSwitchOnQuietChoice(std::stoi(Trim(value))); }
            catch (...) { /* keeps the default */ }
        }
        if (key == "trusted_image_domains") {
            std::size_t start = 0;
            while (start <= value.size()) {
                std::size_t comma = value.find(',', start);
                if (comma == std::string::npos) comma = value.size();
                std::string domain = NormalizeDomain(value.substr(start, comma - start));
                if (!domain.empty()) trustedImageDomains.insert(domain);
                start = comma + 1;
            }
        }
        if (key == "remote_images_from") {
            // Comma-separated addresses.
            std::size_t start = 0;
            while (start <= value.size()) {
                std::size_t comma = value.find(',', start);
                if (comma == std::string::npos) comma = value.size();
                std::string addr = Trim(value.substr(start, comma - start));
                for (char& c : addr) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                if (!addr.empty()) remoteImageSenders.insert(addr);
                start = comma + 1;
            }
        }
    }
    return true;
}

void Preferences::OrderAccounts(std::vector<Account>& accounts) const {
    if (accountOrder.empty()) return;
    auto rank = [this](const Account& a) {
        const auto it = std::find(accountOrder.begin(), accountOrder.end(), a.accountId);
        return static_cast<std::size_t>(it - accountOrder.begin());   // unnamed: size()
    };
    std::stable_sort(accounts.begin(), accounts.end(),
                     [&](const Account& a, const Account& b) { return rank(a) < rank(b); });
}

bool Preferences::Save(const std::string& path) const {
    std::ofstream file(UltraCanvas::PathFromUtf8(path), std::ios::trunc);
    if (!file.is_open()) return false;
    file << "# UltraMail preferences — view options remembered between runs.\n";
    file << "reading_pane = " << (showReadingPane ? "true" : "false") << "\n";
    file << "fetch_sender_icons = " << (fetchSenderIcons ? "true" : "false") << "\n";
    file << "fetch_site_icons = " << (fetchSiteIcons ? "true" : "false") << "\n";
    file << "remote_images_from = ";
    bool first = true;
    for (const auto& addr : remoteImageSenders) {
        file << (first ? "" : ", ") << addr;
        first = false;
    }
    file << "\n";
    file << "remote_images = "
         << (remoteImages == RemoteImagePolicy::LoadAlways ? "always"
             : remoteImages == RemoteImagePolicy::LoadNever ? "never" : "trusted") << "\n";
    file << "trusted_image_domains = ";
    first = true;
    for (const auto& domain : trustedImageDomains) {
        file << (first ? "" : ", ") << domain;
        first = false;
    }
    file << "\n";
    file << "message_view = " << (showHtml ? "html" : "plain") << "\n";
    file << "message_text_size = " << messageTextSize << "\n";
    file << "folder_tree_width_mode = "
         << (folderTreeWidthMode == FolderTreeWidthMode::FixedWidth ? "fixed" : "auto") << "\n";
    file << "folder_tree_width = " << folderTreeWidth << "\n";
    file << "attachments = "
         << (attachmentPlacement == AttachmentPlacement::Right ? "right" : "bottom") << "\n";
    file << "folder_tree_content = "
         << (folderTreeContent == FolderTreeContent::CurrentAccount ? "current" : "all") << "\n";
    file << "account_order = ";
    for (std::size_t i = 0; i < accountOrder.size(); ++i)
        file << (i ? ", " : "") << accountOrder[i];
    file << "\n";
    file << "link_display = "
         << (linkDisplay == LinkDisplay::Tooltip ? "tooltip" : "status-bar") << "\n";
    file << "needs_answer_max_age_days = " << needsAnswerMaxAgeDays << "\n";
    file << "needs_answer_only_written_to = " << (needsAnswerOnlyWrittenTo ? "true" : "false") << "\n";
    file << "list_sort = " << listSort.ToString() << "\n";
    file << "check_mail_every_sec = " << checkMailEverySec << "\n";
    file << "switch_on_quiet_sec = " << switchOnQuietSec << "\n";
    file << "notify_new_mail = " << (notifyNewMail ? "true" : "false") << "\n";
    file << "send_notification = "
         << (sendNotification == SendNotification::StatusBar ? "status-bar" : "popup") << "\n";
    auto flag = [&file](const char* key, bool on) {
        file << key << " = " << (on ? "true" : "false") << "\n";
    };
    flag("spell_check", spellCheck);
    file << "spell_language = " << spellLanguage << "\n";
    flag("spell_auto_language", spellAutoLanguage);
    flag("spell_auto_correct", spellAutoCorrect);
    flag("warn_phishing",       scamWarnings.phishing);
    flag("warn_romance",        scamWarnings.romance);
    flag("warn_advance_fee",    scamWarnings.advanceFee);
    flag("warn_loan_offers",    scamWarnings.loanOffers);
    flag("warn_government",     scamWarnings.government);
    flag("warn_crypto_scams",   scamWarnings.cryptoScams);
    flag("warn_crypto_caution", scamWarnings.cryptoCaution);
    flag("warn_attachments",    scamWarnings.attachments);
    flag("warn_spam_flag",      scamWarnings.spamFlag);
    flag("warn_counterfeits",   scamWarnings.counterfeits);
    flag("warn_seo_offers",     scamWarnings.seoOffers);
    flag("warn_stranger_replies", scamWarnings.strangerReplies);
    flag("strip_phishing",       warningStrip.phishing);
    flag("strip_scam",           warningStrip.scam);
    flag("strip_romance",        warningStrip.romance);
    flag("strip_loan",           warningStrip.loan);
    flag("strip_crypto_scam",    warningStrip.cryptoScam);
    flag("strip_crypto_caution", warningStrip.cryptoCaution);
    flag("strip_suspicious",     warningStrip.suspicious);
    auto list = [&file](const char* key, const std::set<std::string>& entries) {
        file << key << " = ";
        bool firstEntry = true;
        for (const auto& e : entries) {
            file << (firstEntry ? "" : ", ") << e;
            firstEntry = false;
        }
        file << "\n";
    };
    list("trusted_senders", senderLists.trusted);
    list("blocked_senders", senderLists.blocked);
    return static_cast<bool>(file);
}

const std::vector<int>& Preferences::CheckMailChoices() {
    static const std::vector<int> choices = { 20, 30, 40, 50, 60, 120, 180, 240, 300, 600 };
    return choices;
}

int Preferences::NearestCheckMailChoice(int seconds) {
    int best = kDefaultCheckMailSec;
    long long bestDistance = -1;
    for (int choice : CheckMailChoices()) {
        const long long distance = std::llabs(static_cast<long long>(seconds) - choice);
        if (bestDistance < 0 || distance < bestDistance) {   // the shorter on a tie
            best = choice;
            bestDistance = distance;
        }
    }
    return best;
}

std::string Preferences::CheckMailLabel(int seconds) {
    if (seconds >= 60 && seconds % 60 == 0) return TrN("{n} minute", "{n} minutes", seconds / 60);
    return TrN("{n} second", "{n} seconds", seconds);
}

std::string Preferences::CheckMailEveryLabel(int seconds) {
    if (seconds >= 60 && seconds % 60 == 0) return TrN("Every {n} minute", "Every {n} minutes", seconds / 60);
    return TrN("Every {n} second", "Every {n} seconds", seconds);
}

const std::vector<int>& Preferences::SwitchOnQuietChoices() {
    static const std::vector<int> choices = { 0, 30, 60, 120, 180, 300, 600 };
    return choices;
}

int Preferences::NearestSwitchOnQuietChoice(int seconds) {
    int best = kDefaultSwitchOnQuietSec;
    long long bestDistance = -1;
    for (int choice : SwitchOnQuietChoices()) {
        const long long distance = std::llabs(static_cast<long long>(seconds) - choice);
        if (bestDistance < 0 || distance < bestDistance) {   // the shorter on a tie
            best = choice;
            bestDistance = distance;
        }
    }
    return best;
}

std::string Preferences::SwitchOnQuietLabel(int seconds) {
    return seconds <= 0 ? Tr("Off") : CheckMailLabel(seconds);
}

std::string Preferences::NormalizeDomain(const std::string& text) {
    std::string d = Trim(text);
    for (char& c : d) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (std::size_t scheme = d.find("://"); scheme != std::string::npos) d = d.substr(scheme + 3);
    else if (d.rfind("//", 0) == 0) d = d.substr(2);   // protocol-relative "//cdn.example.com/x"
    // user@host in a URL, or an address: the part after the '@', before any path.
    if (std::size_t at = d.rfind('@'); at != std::string::npos) d = d.substr(at + 1);
    if (std::size_t cut = d.find_first_of("/?#:"); cut != std::string::npos) d = d.substr(0, cut);
    if (d.rfind("*.", 0) == 0) d = d.substr(2);
    if (d.rfind("www.", 0) == 0) d = d.substr(4);
    while (!d.empty() && d.front() == '.') d.erase(d.begin());
    while (!d.empty() && d.back() == '.') d.pop_back();
    if (d.find('.') == std::string::npos) return std::string();   // not a domain
    for (char c : d) {
        if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '.' ||
              static_cast<unsigned char>(c) >= 0x80))
            return std::string();
    }
    return d;
}

bool Preferences::DomainMatches(const std::string& host, const std::string& domain) {
    if (host.empty() || domain.empty() || host.size() < domain.size()) return false;
    if (host.compare(host.size() - domain.size(), domain.size(), domain) != 0) return false;
    return host.size() == domain.size() || host[host.size() - domain.size() - 1] == '.';
}

bool Preferences::IsTrustedDomain(const std::string& host) const {
    const std::string h = NormalizeDomain(host);
    for (const auto& domain : trustedImageDomains)
        if (DomainMatches(h, domain)) return true;
    return false;
}

} // namespace UltraMail
