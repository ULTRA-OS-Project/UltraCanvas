// Apps/UltraMail/engine/UltraMailRecipientComplete.cpp
// Version: 0.3.1 - a name is found in capitals or not in every script, and without its accents
// Version: 0.3.0 - no-reply addresses are never suggested; RecipientAddress; leaveOut
// Version: 0.2.0 - ranked by how often - and how lately - each address is written to
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraMailRecipientComplete.h"

#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cctype>
#include <set>
#include <string_view>

using UltraCanvas::UltraLocalisation;

namespace UltraMail {

namespace {

std::string Trim(const std::string& s) {
    std::size_t b = 0, e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

std::string Lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string BareLower(const std::string& recipient) {
    return Lower(RecipientAddress(recipient));
}

// Whether a word of `text` (split at anything that is not a letter or digit,
// UTF-8 bytes kept whole) starts with `query`, as a search takes both.
bool WordStartsWith(const std::string& text, const std::string& query) {
    std::size_t i = 0;
    while (i < text.size()) {
        if (UltraLocalisation::StartsWithText(std::string_view(text).substr(i), query)) return true;
        while (i < text.size() && (std::isalnum(static_cast<unsigned char>(text[i])) ||
                                   static_cast<unsigned char>(text[i]) >= 0x80))
            ++i;
        while (i < text.size() && !(std::isalnum(static_cast<unsigned char>(text[i])) ||
                                    static_cast<unsigned char>(text[i]) >= 0x80))
            ++i;
    }
    return false;
}

// A display name that reads safely in a comma-separated field: one with a
// comma, quote or angle bracket would split or break it, so the address goes
// in alone.
bool NameFitsField(const std::string& name) {
    return !name.empty() && name.find_first_of(",\"<>") == std::string::npos;
}

} // namespace

bool IsNoReplyAddress(const std::string& address) {
    const std::string bare = Lower(RecipientAddress(address));
    std::string local;
    for (char c : bare.substr(0, bare.find('@'))) {
        if (c != '-' && c != '_' && c != '.') local += c;
    }
    return local.find("noreply") != std::string::npos ||
           local.find("donotreply") != std::string::npos;
}

std::string RecipientAddress(const std::string& recipient) {
    const std::size_t lt = recipient.rfind('<');
    const std::size_t gt = recipient.rfind('>');
    if (lt != std::string::npos && gt != std::string::npos && gt > lt)
        return Trim(recipient.substr(lt + 1, gt - lt - 1));
    return Trim(recipient);
}

std::string RecipientQuery(const std::string& fieldText) {
    const std::size_t comma = fieldText.rfind(',');
    return Trim(comma == std::string::npos ? fieldText : fieldText.substr(comma + 1));
}

std::string CompleteRecipient(const std::string& fieldText, const std::string& recipient) {
    const std::size_t comma = fieldText.rfind(',');
    std::string out = comma == std::string::npos ? std::string() : fieldText.substr(0, comma + 1);
    if (!out.empty()) out += ' ';
    return out + recipient + ", ";
}

std::vector<RecipientSuggestion> SuggestRecipients(
    const std::vector<Contact>& contacts, const std::string& query,
    const std::string& fieldText, std::size_t limit,
    const std::map<std::string, double>* writtenTo,
    const std::function<bool(const std::string& address)>& leaveOut) {
    struct Ranked {
        RecipientSuggestion s;
        double written = 0.0;
        bool starts  = false;
    };
    std::vector<Ranked> found;
    std::vector<RecipientSuggestion> out;
    const std::string q = Trim(query);
    if (q.empty() || limit == 0) return out;

    // The recipients already written (all but the one being typed).
    std::set<std::string> present;
    const std::size_t lastComma = fieldText.rfind(',');
    if (lastComma != std::string::npos) {
        std::size_t start = 0;
        while (start < lastComma) {
            std::size_t comma = fieldText.find(',', start);
            if (comma == std::string::npos || comma > lastComma) comma = lastComma;
            present.insert(BareLower(fieldText.substr(start, comma - start)));
            start = comma + 1;
        }
    }

    std::set<std::string> seen;
    for (const Contact& c : contacts) {
        for (const ContactEmail& e : c.emails) {
            const std::string addr = Lower(Trim(e.address));
            if (addr.empty() || present.count(addr) || seen.count(addr)) continue;
            if (IsNoReplyAddress(addr)) continue;   // nobody reads what is sent there
            if (leaveOut && leaveOut(addr)) continue;
            const bool starts = WordStartsWith(c.displayName, q) || WordStartsWith(c.organization, q) ||
                                UltraLocalisation::StartsWithText(addr, q);
            const bool contains = !starts && (UltraLocalisation::ContainsText(c.displayName, q) ||
                                              UltraLocalisation::ContainsText(addr, q));
            if (!starts && !contains) continue;
            seen.insert(addr);
            Ranked r;
            r.s.address = Trim(e.address);
            const std::string display = Trim(c.displayName);
            r.s.recipient = NameFitsField(display) ? display + " <" + r.s.address + ">"
                                                   : r.s.address;
            r.starts = starts;
            if (writtenTo) {
                const auto it = writtenTo->find(addr);
                if (it != writtenTo->end()) r.written = it->second;
            }
            found.push_back(std::move(r));
        }
    }
    std::stable_sort(found.begin(), found.end(), [](const Ranked& a, const Ranked& b) {
        if (a.written != b.written) return a.written > b.written;
        return a.starts && !b.starts;
    });
    for (auto& r : found) {
        if (out.size() == limit) break;
        out.push_back(std::move(r.s));
    }
    return out;
}

} // namespace UltraMail
