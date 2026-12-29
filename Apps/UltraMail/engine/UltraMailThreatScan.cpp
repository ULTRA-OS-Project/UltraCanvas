// Apps/UltraMail/engine/UltraMailThreatScan.cpp
// Version: 0.13.6 - advance-fee-fraud: the "fund placement" letter (a VIP's US$700M to be
//                   received and invested by the reader), a Reply-To at another domain and
//                   thanks for an answer never sent count as its ingredients; 60 with
//                   three (a proven, hijacked mailbox is still a scam)
// Version: 0.13.5 - "Ministry of Justice" is an agency name too ("a Ministry of Justice")
// Version: 0.13.4 - "Department of Justice" is the US one only where the letter says US;
//                   any other is "a Department of Justice"
// Version: 0.13.3 - the agency a letter writes in the name of ("the FBI", "the United
//                   Nations") in the reader's language (AgencyName)
// Version: 0.13.2 - the sender-check tooltips (DMARC, DKIM, SPF, "Not checked", S/MIME and
//                   OpenPGP) in the reader's language: one catalogue sentence each
// Version: 0.13.1 - nothing English is put into a translated reason: the script of a
//                   look-alike name ("Cyrillic"), a wallet's secret ("recovery phrase") and
//                   what joins two sentences or adds a bracket all go through Tr
// Version: 0.13.0 - the reasons in the reader's language (Tr / TrF, lists joined through
//                   Tr); LinkHost; PlainLinkSpans (the links of a line of plain text, to draw them)
// Version: 0.12.1 - SenderLists: a no-reply address with a code per message
//                   ("no-reply-<code>@mail.anthropic.com") is one sender (StableAddress),
//                   and so is "name+tag@..." (the tag dropped)
// Version: 0.12.0 - unsolicited-reply: "Re:" / "Fw:" / "WG:" from a stranger, a mailing
//                   list's post (List-Id) excepted
// Version: 0.11.3 - a proven sender's links to its own organisation under another suffix
//   (paypal.de -> paypal.com: .com/.net/.org or a country's) are its own (SameOrganisation):
//   not foreign domains, not the warning's "button domain", not a link-target mismatch
// Version: 0.11.2 - an attachment is a program when FileAssociations::RunsCodeWhenOpened
//   says so - the question UltraMail asks before opening one - not by a list of its own:
//   scripts (.sh, .py), shortcuts (.url, .desktop), installers (.pkg, .deb, .msix), disk
//   images (.dmg, .vhd) and macOS / Linux programs too, and a name ending in dots or spaces
// Version: 0.11.1 - the S/MIME / OpenPGP pill no longer says UltraMail cannot check
//   signatures: the reading pane checks them (UltraMailSecureMime.h)
// Version: 0.11.0 - fake invoices: attachment-web-page (40 when the mail speaks of an
//                   invoice or a payment), attachment-active-page (the attached page
//                   loads a script, sends a form, moves the browser on), and
//                   sender-company-mismatch (the display name's company has its own
//                   domain, given in the mail, and the mail came from another)
// Version: 0.10.0 - loan-offer-fraud: a loan, credit or project funding offered
//                   by anyone but a proven bank; LargeMoneySum reads "USD/EURO 10M"
// Version: 0.9.0 - SenderLists: trusted senders keep only the findings that catch a
//                  lie or a forgery; blocked senders get blocked-sender
// Version: 0.8.0 - link-domain-lookalike: link targets dressed up as a brand's;
//                  names in look-alike letters of another script, sender and link
// Version: 0.7.0 - sender-domain-lookalike, government-impersonation;
//                  ThreatScanOptions (a kind switched off is dropped)
// Version: 0.6.0 - romance scams (romance-scam) and cryptocurrency (crypto-content,
//                  crypto-wallet-secret, crypto-payment-demand,
//                  crypto-investment-lure); the body's pictures; Codes / Has
// Version: 0.5.3 - ExtractImageHosts reads the parsed page too: <img src>, a
//                  background attribute, and the background images its CSS gives an
//                  element (style attributes and <style> sheets, through the HTMLReader's
//                  cascade) - none from comments, scripts, fonts or the text
// Version: 0.5.2 - ExtractLinks reads an HTML body's links from the parsed page
//                  (HTML::Parser): a[href], area[href], form[action], none from
//                  comments or scripts
// Version: 0.5.1 - link texts, link targets and the body read through the HTMLReader
//                  module (HTML::ExtractPlainText, HTML::DecodeEntities): every
//                  entity, no <style>/<script> text, a word split by <b> whole
// Version: 0.5.0 - mail authentication (ParseAuthenticationResults, VerifiedSenderDomain,
//                  TopHeaderValue): proven senders are not flagged for tracking
//                  links, help-desk reply addresses or many link domains
// Version: 0.4.0 - plain text: mailto: and bare mail addresses are links too
// Version: 0.3.0 - PlainLinkAt: the bare URL at a position of plain text
// Version: 0.2.0 - borrowed-brand-pictures rule (a brand's own pictures over links
//                elsewhere); ExtractImageHosts
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraMailThreatScan.h"

#include "UltraMailResultText.h"   // Quoted
#include "UltraMailSenderBrands.h"
#include "UltraLocalisation/UltraLocalisation.h"   // Tr: the reasons in the reader's language
#include "UltraCanvasRunsCodeWhenOpened.h"   // which attachments are programs

#include "HTMLReader/HTMLDocument.h"       // HTML::ExtractPlainText
#include "HTMLReader/HTMLParser.h"         // HTML::Parser (the links of a page)
#include "HTMLReader/HTMLStyleResolver.h"  // the background images its CSS gives

#include <UltraNet/UltraNetMime.h>

#include <algorithm>
#include <cctype>
#include <map>
#include <mutex>
#include <regex>
#include <cstring>
#include <set>

namespace UltraMail {

using UltraCanvas::Tr;
using UltraCanvas::TrC;
using UltraCanvas::TrF;
using UltraCanvas::TrN;

namespace {

// "a, b and c" in the reader's language: the separators through Tr.
std::string JoinList(const std::vector<std::string>& parts) {
    std::string out;
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (i > 0) out += i + 1 == parts.size() ? TrC("list", " and ") : TrC("list", ", ");
        out += parts[i];
    }
    return out;
}

// Two parts of a reason put together in the reader's language, which may
// close a sentence with another mark than ". " or bracket with other signs.
std::string ThenSentence(const std::string& statement, const std::string& sentence) {
    return TrF("{0}. {1}", statement, sentence);          // "... by a bank" + "Banks do not ..."
}
std::string Bracketed(const std::string& text, const std::string& aside) {
    return TrF("{0} ({1})", text, aside);
}
std::string QuotedAside(const std::string& text, const std::string& quoted) {
    return TrF("{0} (\"{1}\")", text, quoted);
}

// The script of look-alike letters, as BrandImitatedByDomain names it, in the
// reader's language.
std::string ScriptName(const std::string& script) {
    if (script == "Cyrillic")   return TrC("script", "Cyrillic");
    if (script == "Greek")      return TrC("script", "Greek");
    if (script == "accented")   return TrC("script", "accented");
    if (script == "IPA")        return TrC("script", "IPA");
    if (script == "full-width") return TrC("script", "full-width");
    return script;
}

// What a wallet-secret phrase found in a letter ("12-word", "mnemonic",
// "private keys") is, in the reader's language.
std::string WalletSecretName(const std::string& phrase) {
    if (phrase.find("key") != std::string::npos)  return Tr("private key");
    if (phrase.find("seed") != std::string::npos) return Tr("seed phrase");
    return Tr("recovery phrase");
}

// Score thresholds. A rule's weight is its confidence, not its drama: only the
// rules that catch a link actively lying about its destination can reach Scam
// on their own.
constexpr int kScamScore       = 45;
constexpr int kSuspiciousScore = 22;

std::string Lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

std::string Trim(const std::string& s) {
    std::size_t b = 0, e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

bool Contains(const std::string& haystackLower, const std::string& needleLower) {
    return haystackLower.find(needleLower) != std::string::npos;
}

// The schemes a browser reads the way the URL standard's "special" schemes
// are read: any run of '/' and '\' after the colon is the "//" ("https:////
// example.com" and "https:\\example.com" both go to example.com).
bool IsSpecialScheme(const std::string& schemeLower) {
    return schemeLower == "http" || schemeLower == "https" || schemeLower == "ftp" ||
           schemeLower == "ws" || schemeLower == "wss";
}

// Where the authority of `url` starts, or npos when it has none (mailto:,
// tel:, #anchor, a relative path). `outSeparators` gets the '/' and '\' the
// scheme was followed by ("//" when written as usual).
std::size_t AuthorityStart(const std::string& url, std::string* outSeparators = nullptr) {
    if (outSeparators) outSeparators->clear();
    const std::size_t colon = url.find(':');
    if (colon != std::string::npos && colon > 0) {
        const std::string scheme = Lower(url.substr(0, colon));
        bool valid = std::isalpha(static_cast<unsigned char>(scheme[0])) != 0;
        for (char c : scheme)
            valid = valid && (std::isalnum(static_cast<unsigned char>(c)) || c == '+' ||
                              c == '-' || c == '.');
        if (valid) {
            std::size_t p = colon + 1;
            if (IsSpecialScheme(scheme)) {
                while (p < url.size() && (url[p] == '/' || url[p] == '\\')) ++p;
                if (p == colon + 1) return std::string::npos;   // "http:page.html": relative
            } else if (url.compare(colon + 1, 2, "//") == 0) {
                p = colon + 3;
            } else {
                return std::string::npos;
            }
            if (outSeparators) *outSeparators = url.substr(colon + 1, p - colon - 1);
            return p;
        }
    }
    if (Lower(url).compare(0, 4, "www.") == 0) return 0;
    return std::string::npos;
}

// The authority of a URL, split into userinfo and host (port dropped).
void SplitAuthority(const std::string& url, std::string& outUserinfo, std::string& outHost) {
    outUserinfo.clear();
    outHost.clear();
    const std::size_t start = AuthorityStart(url);
    if (start == std::string::npos) return;
    const std::string rest = url.substr(start);
    const std::size_t end = rest.find_first_of("/?#\\");
    std::string authority = (end == std::string::npos) ? rest : rest.substr(0, end);
    const std::size_t at = authority.rfind('@');
    if (at != std::string::npos) {
        outUserinfo = authority.substr(0, at);
        authority = authority.substr(at + 1);
    }
    if (!authority.empty() && authority.front() == '[') {          // IPv6 literal
        const std::size_t close = authority.find(']');
        outHost = Lower(authority.substr(0, close == std::string::npos
                                             ? std::string::npos : close + 1));
        return;
    }
    const std::size_t colon = authority.find(':');
    outHost = Lower(colon == std::string::npos ? authority : authority.substr(0, colon));
}

std::string HostOf(const std::string& url) {
    std::string userinfo, host;
    SplitAuthority(url, userinfo, host);
    return host;
}

// A web address written so that a filter reading it literally finds no host,
// while the browser goes there all the same: "https:////example.ru/",
// "https:\\example.ru", "http:/example.ru". Returns what the scheme is
// followed by ("////"), or "" when it is written as usual.
std::string DisguisedSeparators(const std::string& url) {
    std::string separators;
    if (AuthorityStart(url, &separators) == std::string::npos || separators.empty()) return "";
    if (separators == "//" || HostOf(url).empty()) return "";
    return separators;
}

bool IsIpLiteral(const std::string& host) {
    if (host.size() >= 2 && host.front() == '[' && host.back() == ']') return true;  // IPv6
    int dots = 0;
    for (char c : host) {
        if (c == '.') { ++dots; continue; }
        if (!std::isdigit(static_cast<unsigned char>(c))) return false;
    }
    return dots == 3 && !host.empty();
}

bool HasPunycodeLabel(const std::string& host) {
    std::size_t start = 0;
    while (start < host.size()) {
        const std::size_t dot = host.find('.', start);
        const std::string label = host.substr(start, dot == std::string::npos
                                                      ? std::string::npos : dot - start);
        if (label.compare(0, 4, "xn--") == 0) return true;
        if (dot == std::string::npos) break;
        start = dot + 1;
    }
    return false;
}

bool HasNonAscii(const std::string& s) {
    for (unsigned char c : s) if (c > 0x7F) return true;
    return false;
}

const std::set<std::string>& Shorteners() {
    static const std::set<std::string> s = {
        "bit.ly", "tinyurl.com", "t.co", "goo.gl", "ow.ly", "is.gd", "buff.ly",
        "cutt.ly", "rb.gy", "shorturl.at", "tiny.cc", "rebrand.ly", "bl.ink",
        "t.ly", "s.id", "short.io", "lnkd.in", "qr.ae",
    };
    return s;
}

std::string ExtensionOf(const std::string& filename) {
    const std::size_t dot = filename.rfind('.');
    return dot == std::string::npos ? std::string() : Lower(filename.substr(dot + 1));
}

// Anchor text that is itself an address the reader will read as the target:
// "www.paypal.com", "https://paypal.com/login", "paypal.com". Returns the host
// it claims, or "".
std::string ClaimedHostIn(const std::string& text) {
    const std::string t = Trim(Lower(UltraCanvas::HTML::ExtractPlainText(text)));
    if (t.empty() || t.find(' ') != std::string::npos) return "";
    std::string host = HostOf(t);
    if (!host.empty()) return host;
    // A bare "paypal.com" / "paypal.com/login" with no scheme.
    const std::size_t slash = t.find('/');
    const std::string candidate = slash == std::string::npos ? t : t.substr(0, slash);
    if (candidate.find('@') != std::string::npos) return "";        // an email address
    if (candidate.find('.') == std::string::npos) return "";
    const std::string tld = candidate.substr(candidate.rfind('.') + 1);
    if (tld.size() < 2) return "";
    for (char c : tld) if (!std::isalpha(static_cast<unsigned char>(c))) return "";
    for (char c : candidate)
        if (!std::isalnum(static_cast<unsigned char>(c)) && c != '.' && c != '-') return "";
    return candidate;
}

const std::vector<std::string>& CredentialPhrases() {
    static const std::vector<std::string> v = {
        "verify your account", "verify your identity", "confirm your account",
        "confirm your password", "update your password", "update your payment",
        "update your billing", "your account will be suspended",
        "your account has been suspended", "account has been locked",
        "unusual sign-in", "unusual activity", "unauthorized login",
        "click here to unlock", "re-enter your password", "reenter your password",
        "validate your account", "confirm your identity", "security alert",
        "your payment could not", "payment failed", "billing problem",
        "konto wurde gesperrt", "bestätigen sie ihr konto", "ihr passwort",
        "verifizieren sie", "zahlung fehlgeschlagen",
    };
    return v;
}

// The advance-fee fraud ("Nigeria connection", 419 scam): a stranger offers
// millions from a dead relative's estate, a dormant account or a contract,
// and only needs the reader to pay the taxes or fees to release it. No single
// phrase gives it away, so the rule counts the story's ingredients.
const std::vector<std::string>& DeceasedPhrases() {
    static const std::vector<std::string> v = {
        "deceased", "late husband", "late wife", "late father", "late mother",
        "late client", "next of kin", "inheritance", "inherit", "beneficiary",
        "his estate", "her estate", "the estate of", "died in", "passed away",
        "plane crash", "car accident", "unclaimed", "dormant account",
        "no heir", "without a will", "verstorben", "erbschaft", "nachlass",
        // Money nobody claimed: the "abandoned baggage" variant.
        "abandoned", "no claim", "without claim", "no owner",
    };
    return v;
}

const std::vector<std::string>& FeePhrases() {
    static const std::vector<std::string> v = {
        "pay the tax", "pay the taxes", "taxes", "processing fee", "transfer fee",
        "clearance fee", "release fee", "administrative fee", "legal fee",
        "handling fee", "registration fee", "delivery fee", "stamp duty",
        "small fee", "upfront", "advance payment", "western union", "moneygram",
        "gift card", "bitcoin", "geb\xC3\xBChr", "steuern",
    };
    return v;
}

const std::vector<std::string>& AdvanceFeeStoryPhrases() {
    static const std::vector<std::string> v = {
        "nigeria", "lagos", "abuja", "ghana", "benin", "cote d'ivoire", "togo",
        "barrister", "attorney at law", "central bank", "united nations",
        "strictly confidential", "utmost confidentiality", "top secret",
        "my share", "your share", "percent of the total", "% of the total",
        "foreign partner", "trustworthy partner", "god bless", "dear friend",
        "dear beloved", "compensation fund", "lottery", "you have won",
        "consignment", "diplomat", "secure vault",
        "your own share", "split the fund", "split the funds", "share the funds",
        "50% by 50%", "trust worthy", "trustworthy person", "god fearing", "god-fearing",
        "honest christian", "kindred heart", "stay blessed", "remain blessed", "baggage",
        "luggage", "laugages", "legit and secret", "my private email",
        // The "compensation for scam victims" letter in the FBI's name.
        "atm card", "payment warrant", "release order", "interpol", "monetary fund",
        "monitory funds", "scam victims",
    };
    return v;
}

// The "fund placement" variant: a VIP, a politician or a general of "one of
// the African countries" needs an entrepreneur or fund manager to receive
// US$700M into "any account you may deem safe" and invest it - discussed at
// "a meeting one on one", once the reader has a company and a bank account
// to offer. No estate, no fee yet: the fee comes after the reply.
const std::vector<std::string>& FundPlacementPhrases() {
    static const std::vector<std::string> v = {
        "fund manager", "receive and manage", "manage the sum", "manage the fund",
        "manage the funds", "invest the fund", "invest the funds", "investment partner",
        "deem safe", "deem fit", "transfer of the fund", "transfer of the funds",
        "transfer of this fund", "transfer the funds", "modalities", "top vip",
        "politically exposed", "african countr", "huge fund", "huge funds",
        "operational bank account", "one on one", "fund transfer", "relocate the fund",
        "relocate the funds", "repatriat",
    };
    return v;
}

// A letter that opens by thanking for an answer: "Thanks for your quick
// response" - to a mail the reader never sent. Only counted when the message
// answers nothing (no In-Reply-To, no References).
const std::vector<std::string>& PretendedReplyPhrases() {
    static const std::vector<std::string> v = {
        "thanks for your quick response", "thank you for your quick response",
        "thanks for your response", "thank you for your response",
        "thanks for your reply", "thank you for your reply",
        "thanks for your prompt response", "thank you for your prompt response",
        "thanks for getting back", "thank you for getting back",
        "danke f\xC3\xBCr ihre antwort", "danke f\xC3\xBCr ihre schnelle antwort",
    };
    return v;
}

// ---------------------------------------------------------------------------
// Loan and credit offers
// ---------------------------------------------------------------------------
// "My group renders loan facilities at 3% yearly", "LOAN FUNDING / FINANCING
// OFFER from $5 Million to $10 Billion", "an investor ready to fund viable
// projects at 3% ROI". A bank does not write to strangers offering millions;
// the "lender" asks for a processing fee, an insurance or a transfer charge
// first - and the loan never comes. Matched as words over subject and text.
const std::vector<std::string>& LoanOfferPhrases() {
    static const std::vector<std::string> v = {
        "loan facility", "loan facilities", "loan offer", "loan offers", "loan funding",
        "loan program", "loan programme", "loan programs", "loan services",
        "loan service", "loan lender", "loan lenders", "loan company", "loan firm",
        "credit facility", "credit facilities", "credit loan", "credit loans",
        "credit offer", "financing offer", "funding offer", "finance offer",
        "financial offer", "business loan", "business loans", "personal loan",
        "personal loans", "private loan", "private loans", "private lender",
        "private lenders", "quick loan", "instant loan", "urgent loan", "fast loan",
        "easy loan", "cheap loan", "offer loans",
        "offers loans", "offering loans", "give out loans", "grant loans",
        "need a loan", "need financing", "need funding", "need a credit",
        "financial services and loan", "investment/loan", "loan/investment",
        "fund your project", "fund your business", "finance your project",
        "funding for your project", "funding for your business", "project funding",
        "project financing", "project finance", "debt financing", "equity financing",
        "viable project", "viable projects", "viable business",
        "kreditangebot", "kredit angebot", "privatkredit", "darlehen",
        "finanzierungsangebot", "offre de pr\xC3\xAAt", "pr\xC3\xAAt entre particuliers",
        "pr\xC3\xA9stamo",
    };
    return v;
}

// What the offer promises: a rate, a repayment, a return, no checks.
const std::vector<std::string>& LoanTermsPhrases() {
    static const std::vector<std::string> v = {
        "interest rate", "low interest", "low rate", "reasonable rate", "affordable rate",
        "fixed rate", "per annum", "p.a.", "repayment", "repay", "return on investment",
        "roi", "annual return", "collateral", "no collateral", "guarantor", "no credit check",
        "bad credit", "poor credit", "tenure", "loan term", "duration of the loan",
        "zinssatz", "zinsen", "tilgung", "taux d'int\xC3\xA9r\xC3\xAAt",
    };
    return v;
}

// A rate as these letters quote it: "3% yearly", "2% interest", "3% annual".
std::string LoanRate(const std::string& textLower) {
    static const std::regex rate(
        R"(\d+(?:[.,]\d+)?\s?%\s?(?:yearly|per year|a year|annual\w*|per annum|p\.a\.|interest|apr|rate|repayment|return|roi|j\xC3\xA4hrlich|zins\w*))");
    std::smatch m;
    return std::regex_search(textLower, m, rate) ? m.str() : std::string();
}

// A sum in the millions, as the scam writes it: "$12,500,000", "US$ 4.5
// million", "10.5 million united states dollars", "USD 7,000,000", "USD/EURO 10M". Returns the
// phrase as found (for the reason), or "" when there is none.
std::string LargeMoneySum(const std::string& textLower) {
    static const std::regex digits(
        R"((?:us\s?\$|\$|usd|eur|euro|€|£|gbp)\s?\d{1,3}(?:[,.' ]\d{3}){2,}(?:\.\d+)?)"
        R"(|\d{1,3}(?:[,.' ]\d{3}){2,}(?:\.\d+)?\s?(?:us\s?dollars|usd|dollars|euros?|pounds|\$|€))");
    static const std::regex words(
        R"((?:(?:us\s?\$|\$|usd|euros?|eur|€|£)(?:\s?/\s?(?:usd|euros?|eur))?\s?)?\d+(?:[.,]\d+)?\s?(?:million|billion|m\b|mio)\s?)"
        R"((?:(?:united states |us |u\.s\. |american )?dollars|usd|euros?|pounds|\(?\s?(?:us\s?\$|usd)\)?)?)");
    std::smatch m;
    if (std::regex_search(textLower, m, digits)) return m.str();
    auto it = std::sregex_iterator(textLower.begin(), textLower.end(), words);
    for (; it != std::sregex_iterator(); ++it) {
        const std::string hit = it->str();
        // "2 million" alone is a newspaper headline; with a currency it is an offer.
        const bool currency = Contains(hit, "$") || Contains(hit, "usd") ||
            Contains(hit, "dollar") || Contains(hit, "euro") || Contains(hit, "eur") ||
            Contains(hit, "pound") || Contains(hit, "\xE2\x82\xAC") ||
            Contains(hit, "\xC2\xA3");
        if (currency) return Trim(hit);
    }
    return std::string();
}

const std::string* FirstPhraseIn(const std::string& textLower,
                                 const std::vector<std::string>& phrases) {
    for (const auto& p : phrases) if (Contains(textLower, p)) return &p;
    return nullptr;
}

void Add(ThreatReport& r, int score, const char* code, const std::string& detail) {
    for (const auto& f : r.findings) if (f.code == code) return;   // one of each
    r.findings.push_back({ code, detail, score });
    r.score += score;
}

// Case-insensitive header lookup over a parsed part's header map.
// The sender's own organisation under another suffix: a global company
// sends from its country's domain and links to its main one (paypal.de ->
// paypal.com, amazon.de -> amazon.co.uk). Only for a proven sender - the
// receiving server checked the From domain is theirs, so a forged
// "sparkasse.de" pointing at sparkasse.top is still told - and only to the
// suffixes a company keeps its main site under (.com, .net, .org, a country's
// own, "co.uk" included), not the cheap generic ones (.top, .xyz) a fraudster
// registers the same name under.
bool SameOrganisation(const std::string& senderReg, const std::string& linkReg,
                      bool senderAuthenticated) {
    if (!senderAuthenticated || senderReg.empty() || linkReg.empty()) return false;
    if (senderReg == linkReg) return true;
    const std::string label = BaseLabel(senderReg);
    if (label.empty() || label != BaseLabel(linkReg)) return false;
    const std::string suffix = linkReg.substr(linkReg.find('.') + 1);
    const std::string tld = suffix.substr(suffix.rfind('.') + 1);
    return suffix == "com" || suffix == "net" || suffix == "org" ||
           (tld.size() == 2 && std::isalpha(static_cast<unsigned char>(tld[0])) &&
            std::isalpha(static_cast<unsigned char>(tld[1])));
}

std::string Header(const std::map<std::string, std::string>& headers,
                   const std::string& name) {
    const std::string want = Lower(name);
    for (const auto& h : headers) if (Lower(h.first) == want) return h.second;
    return "";
}

// `phrase` in `textLower` on word boundaries: "honey" is not in "honeymoon",
// "sex" not in "Essex", "your ad" not in "your address". A phrase ending in
// '*' matches as the start of a word ("kiss*": kisses, kisssss).
bool ContainsPhrase(const std::string& textLower, const std::string& phrase) {
    if (phrase.empty()) return false;
    const bool prefix = phrase.back() == '*';
    const std::string p = prefix ? phrase.substr(0, phrase.size() - 1) : phrase;
    auto word = [](char c) { return std::isalnum(static_cast<unsigned char>(c)) != 0; };
    std::size_t pos = 0;
    while ((pos = textLower.find(p, pos)) != std::string::npos) {
        const std::size_t end = pos + p.size();
        const bool leftOk = pos == 0 || !word(p.front()) || !word(textLower[pos - 1]);
        const bool rightOk = prefix || end >= textLower.size() || !word(p.back()) ||
                             !word(textLower[end]);
        if (leftOk && rightOk) return true;
        ++pos;
    }
    return false;
}

const std::string* FirstWordPhraseIn(const std::string& textLower,
                                     const std::vector<std::string>& phrases) {
    for (const auto& p : phrases) if (ContainsPhrase(textLower, p)) return &p;
    return nullptr;
}

// "’" (and "`") read as "'", so "I’m" matches "i'm".
std::string StraightQuotes(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s.compare(i, 3, "\xE2\x80\x99") == 0 || s.compare(i, 3, "\xE2\x80\x98") == 0) {
            out.push_back('\'');
            i += 2;
            continue;
        }
        out.push_back(s[i] == '`' ? '\'' : s[i]);
    }
    return out;
}

bool IsPictureName(const std::string& filename) {
    static const std::set<std::string> ext = {
        "jpg", "jpeg", "png", "gif", "heic", "heif", "webp", "bmp", "tif", "tiff",
    };
    return ext.count(ExtensionOf(filename)) > 0;
}

// ---------------------------------------------------------------------------
// Romance scams
// ---------------------------------------------------------------------------
// A stranger writes a love letter: pet names and talk of fate, a short
// self-introduction (name, age, divorced, a nurse in Russia), how they came
// to write ("I saw your profile", "it is destiny"), a photo or two, and a push
// to answer - often to a private address, or to a site that "only verifies"
// with a bank card. Later mails of the same thread add the assurances ("I am
// for real", a "scan passport") and the request: a ticket, a visa, a laptop
// for the webcam, the rent, Western Union, crypto. No one phrase gives it
// away, so the rule counts kinds of signs; each kind counts once.
struct RomanceSigns {
    const char*              what;      // how the reason names the kind
    std::vector<std::string> phrases;
};

const std::vector<RomanceSigns>& RomanceSignKinds() {
    static const std::vector<RomanceSigns> v = {
        { "pet names", {
            "my dear", "my darling", "darling", "sweetheart", "sweetie", "honey", "my love",
            "dearest", "my sweet", "my angel", "my king", "my queen", "my prince",
            "my princess", "my beloved", "dear one", "join me dear", "kiss*", "xoxo",
            "truly yours", "yours only", "yours forever", "forever yours",
            "mein schatz", "meine liebe", "liebling", "k\xC3\xBCsse", "kuss" } },
        { "talk of love or attraction", {
            "romantic", "romance", "soul mate", "soulmate", "true love", "real love",
            "look for love", "looking for love", "search of love", "search of real love",
            "find love", "find my love", "believe in love", "believes in love",
            "fall in love", "falling in love", "in love with you", "future husband",
            "future wife", "right man", "right woman", "man of my dreams",
            "woman of my dreams", "serious relationship", "long-term relationship",
            "long term relationship", "life partner", "serious intentions",
            "get to know each other", "get to know you better", "single lady",
            "single woman", "single girl", "lonely", "loneliness", "attracted to you",
            "i am attracted", "i'm attracted", "attracted regarding", "drawn to you",
            "heart beat faster", "my heart", "eternal happiness", "everlasting",
            "our journey together", "together forever", "attractive girl",
            "attractive woman", "attractive lady", "young, attractive", "beautiful girl",
            "pretty girl", "hot girl", "handsome", "love to share", "wahre liebe",
            "marriage in future", "make baby", "i am rich", "i'm rich", "im rich",
            "gro\xC3\x9F" "e liebe", "ernsthafte beziehung", "den richtigen mann",
            "partner f\xC3\xBCr" "s leben", "einsam" } },
        { "an offer of sex or a meeting", {
            "hook up", "hookup", "hooking up", "meet up", "meeting up", "escort", "escorts",
            "sexy", "horny", "naughty", "fuck*", "have sex", "sex with", "sex tonight",
            "explicit", "your desires",
            "one night stand", "get laid", "nude*", "pleasant time", "have fun together",
            "please you" } },
        { "a self-introduction", {
            "my name is", "my age is", "years young", "divorced", "never married",
            "never been married", "no kids", "no children", "single mother", "single mom",
            "widow", "about me", "about myself", "i work as", "my character",
            "my hobbies", "cm tall", "blue eyes", "brown eyes", "green eyes",
            "blonde hair", "brown hair", "black hair", "people say that",
            "i work and live in", "mein name ist", "ich bin geschieden",
            "keine kinder", "\xC3\xBC" "ber mich" } },
        { "how they came to write to you", {
            "your profile", "your posting", "your ad", "your advert", "your advertisement",
            "dating site", "dating website", "dating app", "dating service",
            "dating agency", "marriage agency", "on the site", "on this site",
            "found your email", "found your e-mail", "found your address",
            "got your email", "got your e-mail", "got your address",
            "your email address on", "i have information that you",
            "among the millions", "lucky star", "horoscope", "destiny", "it's fate",
            "it is fate", "it was fate", "chance meeting", "by chance",
            "you don't know me", "you do not know me", "you dont know me",
            "are you real", "real deal", "are you genuine", "fake profile",
            "fake profiles", "untrue humans", "tired of fake", "sick of fake",
            "my new friend", "is writing to you", "are you still looking for",
            "still looking for friend", "still looking for a friend",
            "partnervermittlung", "schicksal",
            "dein profil", "ihr profil" } },
        { "a site to sign up on or to be \"verified\" at", {
            "get my number", "my number will be", "my number is on", "login there",
            "log in there", "sign up there", "signup there", "register there",
            "create an account", "require you to signup", "require you to sign up",
            "signup with your", "sign up with your", "they never charge", "won't charge",
            "will not charge", "free to join", "criminal history", "criminal record",
            "background check", "never be too careful", "posted a review", "my review",
            "escorts button", "verify that you are", "verify you are not",
            "to make sure you are not" } },
        { "guilt or pressure to answer", {
            "don't upset", "do not upset", "make her bored", "make me bored",
            "she is bored", "she's bored", "she is waiting", "she's waiting",
            "keep her waiting", "don't make her wait", "keep me waiting",
            "play with my feelings", "playing with my feelings", "no playing",
            "playing fool", "don't play with me", "if you don't trust me",
            "i have been waiting for you" } },
        { "a pretended acquaintance", {
            "see you again", "remember me", "it's me again", "it is me again",
            "emailed each other", "wrote each other", "we talked before",
            "we chatted before",
            "hey again", "heyy again", "heyyy again", "did you get my", "did you see my",
            "did you receive my", "haven't heard from you", "have not heard from you",
            "have not being hearing from you", "not hearing from you", "where are you my",
            "why don't you answer", "why don't you write", "why didn't you answer",
            "why didn't you write", "you forgot me", "have you forgotten me",
            "wo bist du" } },
        { "assurances of being real and honest", {
            "i am for real", "i'm for real", "am for real", "i am real", "i'm real",
            "the real me", "everything about me", "i am honest", "i'm honest",
            "honest to you", "sincere to you", "i am sincere", "i am serious",
            "i'm serious", "not a scammer", "not a fake", "not an escort",
            "not a prostitute", "not here for your money", "not after your money",
            "not asking you for much", "scan passport", "scanned passport",
            "copy of my passport", "my passport", "my id card", "believe in your words" } },
        { "photos", {
            "my photo", "my photos", "my picture", "my pictures", "my pics", "my pic",
            "photo of me", "photos of me", "picture of me", "pictures of me",
            "two pictures", "two photos", "my 2 photos", "my two photos", "my 3 photos",
            "my three photos", "emailing you my", "sending you my", "some photos",
            "some pictures",
            "hope you like them", "hope you like my", "here is my photo", "here is mine",
            "your photo", "your photos", "your picture", "your pictures", "and photos",
            "look through my pictures", "meine fotos", "mein foto", "dein foto" } },
        { "a push to write back", {
            "write back", "write me", "write to me", "answer back", "answer me",
            "reply me", "reply to me", "reply as soon as possible", "please reply",
            "waiting for your", "wait for your", "await your", "awaiting your",
            "earliest response", "soonest reply", "waiting fo u", "waiting for u",
            "waiting to hear from you", "hope to hear from you", "hope to find your email",
            "personal details", "personal email", "personal e-mail", "private email",
            "private e-mail", "my email is", "my e-mail is", "contact me at",
            "write to my", "waiting for your call", "join me", "email me", "e-mail me",
            "give me your email", "give me your new email", "your email addresses",
            "schreib mir",
            "warte auf deine antwort", "antworte mir" } },
        { "a request for money", {
            "send me the money", "send me money", "send the money", "send me some money",
            "send money", "the money for", "western union", "moneygram", "money gram",
            "gift card", "itunes card", "steam card", "google play card", "amazon card",
            "plane ticket", "air ticket", "flight ticket", "ticket to come",
            "travel expenses", "visa fee", "customs fee", "customs", "hospital bill",
            "medical bill", "pay my rent", "rent payment", "housing obligations",
            "assistance with paying", "help me pay", "help me with money", "lend me",
            "loan me", "how much you can send", "how much can you send", "a new laptop",
            "cheap laptop", "buy a laptop", "buy a webcam", "internet cafe",
            "geld schicken", "\xC3\xBC" "berweisen" } },
        { "a hardship or far-away story", {
            "deployed", "peacekeeping", "peace keeping", "military base", "us army",
            "u.s. army", "soldier", "oil rig", "offshore", "widower", "my late wife",
            "my old mother", "sick mother", "my mother is sick", "the war", "war zone",
            "because of war", "my state is not good", "luhansk", "lugansk", "donetsk" } },
    };
    return v;
}

// A kind's name as the reason says it, in the reader's language. Each is
// written out at a Tr of its own so the catalogue lists it (the extraction
// reads literals only); the table keeps the English, which is also the key,
// and a kind added there without a line here is still looked up.
std::string RomanceSignName(const std::string& what) {
    if (what == "pet names") return Tr("pet names");
    if (what == "talk of love or attraction") return Tr("talk of love or attraction");
    if (what == "an offer of sex or a meeting") return Tr("an offer of sex or a meeting");
    if (what == "a self-introduction") return Tr("a self-introduction");
    if (what == "how they came to write to you") return Tr("how they came to write to you");
    if (what == "a site to sign up on or to be \"verified\" at")
        return Tr("a site to sign up on or to be \"verified\" at");
    if (what == "guilt or pressure to answer") return Tr("guilt or pressure to answer");
    if (what == "a pretended acquaintance") return Tr("a pretended acquaintance");
    if (what == "assurances of being real and honest") return Tr("assurances of being real and honest");
    if (what == "photos") return Tr("photos");
    if (what == "a push to write back") return Tr("a push to write back");
    if (what == "a request for money") return Tr("a request for money");
    if (what == "a hardship or far-away story") return Tr("a hardship or far-away story");
    return Tr(what);
}

// The countries the "bride" letters write from, as "I live in Russia".
const std::vector<std::string>& RomanceHomeCountries() {
    static const std::vector<std::string> v = {
        "russia", "ukraine", "belarus", "kazakhstan", "moldova", "kyrgyzstan",
        "uzbekistan", "philippines", "russland",
    };
    return v;
}

// A job application introduces its writer too, with a photo, and asks for an
// answer - and is not a love letter.
const std::vector<std::string>& JobApplicationPhrases() {
    static const std::vector<std::string> v = {
        "curriculum vitae", "my cv", "my resume", "my r\xC3\xA9sum\xC3\xA9", "cover letter",
        "vacancy", "vacancies", "job posting", "job application", "job offer",
        "job interview", "apply for the", "application for the", "advertised position",
        "the position of", "bewerbung", "lebenslauf", "stellenanzeige",
    };
    return v;
}

// How a domain imitates a brand, for a reason: "imitates Facebook:
// \"faceebook\" is Facebook's name misspelt".
std::string DescribeLookalike(const DomainLookalike& l) {
    const std::string& name = l.brand->name;
    switch (l.kind) {
        case LookalikeKind::Misspelt:
            return TrF("imitates {0}: \"{1}\" is {0}'s name misspelt", name, l.worn);
        case LookalikeKind::OwnDomain:
            return TrF("puts {0}'s own domain ({1}) in front of an unrelated one", name, l.worn);
        case LookalikeKind::Homograph: {
            std::vector<std::string> scripts;
            for (const std::string& script : l.scripts) scripts.push_back(ScriptName(script));
            return TrF("reads \"{0}\" - {1}'s name written with {2} letters that look like Latin ones",
                       l.unicode, name, scripts.empty() ? l.letters : JoinList(scripts));
        }
        default:
            return TrF("wears {0}'s name (\"{1}\") padded with other words", name, l.worn);
    }
}

// ---------------------------------------------------------------------------
// Government agencies and international organisations
// ---------------------------------------------------------------------------
// The names the "compensation for scam victims", "your ATM card" and "warrant
// for your arrest" letters write in. None of these bodies writes to a private
// person out of the blue about money or an arrest - least of all from an
// address that is not theirs.
struct Agency {
    const char*              name;      // as the reason says it
    std::vector<std::string> claims;    // lowercase, matched as words
    std::vector<std::string> domains;   // its own, beyond the government suffixes
};

const std::vector<Agency>& Agencies() {
    static const std::vector<Agency> v = {
        { "the FBI", { "fbi", "federal bureau of investigation" }, { "fbi.gov", "ic3.gov" } },
        { "Interpol", { "interpol" }, { "interpol.int" } },
        { "the IMF", { "imf", "international monetary fund", "international monitory fund",
                       "international monitory funds" }, { "imf.org" } },
        { "the United Nations", { "united nations" }, { "un.org" } },
        { "the World Bank", { "world bank" }, { "worldbank.org" } },
        { "Europol", { "europol" }, { "europa.eu" } },
        { "the CIA", { "central intelligence agency" }, { "cia.gov" } },
        { "Homeland Security", { "homeland security" }, { "dhs.gov" } },
        { "the US Department of Justice",
          { "us department of justice", "u.s. department of justice",
            "united states department of justice", "usdoj" },
          { "justice.gov", "usdoj.gov" } },
        { "the US Treasury", { "department of the treasury", "us treasury", "u.s. treasury",
                               "treasury department" }, { "treasury.gov" } },
        { "the Federal Reserve", { "federal reserve" }, { "federalreserve.gov" } },
        { "the Secret Service", { "secret service" }, { "secretservice.gov" } },
        { "the IRS", { "irs", "internal revenue service" }, { "irs.gov" } },
        { "the European Central Bank", { "european central bank" }, { "ecb.europa.eu" } },
        { "the European Commission", { "european commission" }, { "europa.eu" } },
        { "the Bundeskriminalamt", { "bundeskriminalamt", "bka" }, { "bka.de" } },
        { "the Bundespolizei", { "bundespolizei" }, { "bundespolizei.de" } },
        { "Scotland Yard", { "scotland yard", "metropolitan police" }, { "met.police.uk" } },
        { "the National Crime Agency", { "national crime agency" },
          { "nationalcrimeagency.gov.uk" } },
        { "the Central Bank of Nigeria", { "central bank of nigeria" }, { "cbn.gov.ng" } },
        { "ECOWAS", { "ecowas" }, { "ecowas.int" } },
        // Any other country's - after the US one, so that the country a letter
        // names is the one the reason names.
        { "a Department of Justice", { "department of justice" }, {} },
        { "a Ministry of Justice", { "ministry of justice" }, {} },
    };
    return v;
}

// An agency's name in the reader's language, in the form that follows "in the
// name of" - with the article where the language wants one ("the FBI").
std::string AgencyName(const Agency& agency) {
    const std::string name = agency.name;
    if (name == "the FBI") return TrC("agency", "the FBI");
    if (name == "Interpol") return TrC("agency", "Interpol");
    if (name == "the IMF") return TrC("agency", "the IMF");
    if (name == "the United Nations") return TrC("agency", "the United Nations");
    if (name == "the World Bank") return TrC("agency", "the World Bank");
    if (name == "Europol") return TrC("agency", "Europol");
    if (name == "the CIA") return TrC("agency", "the CIA");
    if (name == "Homeland Security") return TrC("agency", "Homeland Security");
    if (name == "the US Department of Justice") return TrC("agency", "the US Department of Justice");
    if (name == "the US Treasury") return TrC("agency", "the US Treasury");
    if (name == "the Federal Reserve") return TrC("agency", "the Federal Reserve");
    if (name == "the Secret Service") return TrC("agency", "the Secret Service");
    if (name == "the IRS") return TrC("agency", "the IRS");
    if (name == "the European Central Bank") return TrC("agency", "the European Central Bank");
    if (name == "the European Commission") return TrC("agency", "the European Commission");
    if (name == "the Bundeskriminalamt") return TrC("agency", "the Bundeskriminalamt");
    if (name == "the Bundespolizei") return TrC("agency", "the Bundespolizei");
    if (name == "Scotland Yard") return TrC("agency", "Scotland Yard");
    if (name == "the National Crime Agency") return TrC("agency", "the National Crime Agency");
    if (name == "the Central Bank of Nigeria") return TrC("agency", "the Central Bank of Nigeria");
    if (name == "ECOWAS") return TrC("agency", "ECOWAS");
    if (name == "a Department of Justice") return TrC("agency", "a Department of Justice");
    if (name == "a Ministry of Justice") return TrC("agency", "a Ministry of Justice");
    return name;
}

// A government's own domain: .gov, .mil, .int, a country's gov.xx / gob.xx /
// gouv.xx / govt.xx / go.xx / gv.xx, and the federal and EU domains that do
// not say so in their suffix (bund.de, admin.ch, gv.at, gc.ca, europa.eu,
// police.uk).
bool IsGovernmentDomain(const std::string& domainIn) {
    const std::string d = "." + Lower(domainIn);
    auto endsWith = [&d](const std::string& tail) {
        return d.size() >= tail.size() && d.compare(d.size() - tail.size(), tail.size(), tail) == 0;
    };
    for (const char* tail : { ".gov", ".mil", ".int", ".bund.de", ".admin.ch", ".gv.at",
                              ".gc.ca", ".canada.ca", ".europa.eu", ".police.uk",
                              ".gouv.fr" })
        if (endsWith(tail)) return true;
    const std::size_t last = d.rfind('.');
    const std::size_t prev = last == 0 ? std::string::npos : d.rfind('.', last - 1);
    if (prev == std::string::npos || d.size() - last - 1 != 2) return false;
    const std::string second = d.substr(prev + 1, last - prev - 1);
    for (const char* s : { "gov", "gob", "gouv", "govt", "go", "gv", "mil", "police" })
        if (second == s) return true;
    return false;
}

// What makes a mention of an agency a letter in its name: it addresses the
// reader about their money, their case or their arrest.
const std::vector<std::string>& OfficialLetterPhrases() {
    static const std::vector<std::string> v = {
        "attention beneficiary", "dear beneficiary", "beneficiary", "your payment",
        "your fund", "your funds", "atm card", "compensation", "scam victim",
        "scam victims", "arrest warrant", "warrant of arrest", "warrant for your arrest",
        "you will be arrested", "legal action against you", "pay the fine", "pay a fine",
        "your case", "case number", "this office", "our office", "we the", "hereby",
        "officially", "haftbefehl", "ihre zahlung", "aktenzeichen",
    };
    return v;
}

// ---------------------------------------------------------------------------
// Cryptocurrency
// ---------------------------------------------------------------------------
const std::vector<std::string>& CryptoTerms() {
    static const std::vector<std::string> v = {
        "bitcoin", "bitcoins", "btc", "ethereum", "usdt", "crypto", "cryptocurrency",
        "cryptocurrencies", "crypto currency", "crypto-currency", "cryptocoin",
        "blockchain", "altcoin", "altcoins", "dogecoin", "litecoin", "solana", "xrp",
        "binance", "coinbase", "metamask", "trust wallet", "crypto wallet",
        "bitcoin wallet", "wallet address", "seed phrase", "recovery phrase", "nft",
        "nfts", "defi", "krypto", "kryptow\xC3\xA4hrung",
        "kryptow\xC3\xA4hrungen", "kryptowaehrung",
    };
    return v;
}

// What a crypto "investment" promises: profit without risk, a platform, a
// balance waiting to be withdrawn, something free to claim.
const std::vector<std::string>& CryptoProfitPhrases() {
    static const std::vector<std::string> v = {
        "guaranteed profit", "guaranteed profits", "guaranteed return",
        "guaranteed returns", "guaranteed income", "double your", "triple your",
        "daily profit", "daily profits", "daily return", "daily returns", "weekly profit",
        "monthly profit", "risk-free", "risk free", "no risk", "passive income",
        "earn up to", "investment opportunity", "investment platform",
        "trading platform", "trading account", "trading bot", "your profit",
        "your profits", "your earnings", "withdraw your", "withdrawal fee",
        "account balance", "your balance", "has been credited", "claim your", "airdrop",
        "giveaway", "free bitcoin", "free btc", "free crypto", "mining contract",
        "cloud mining", "account manager", "investment advisor", "insider",
        "garantierte rendite", "gewinn garantiert",
    };
    return v;
}

// The secrets that own a wallet. Whoever has one of them has the coins.
const std::vector<std::string>& WalletSecretPhrases() {
    static const std::vector<std::string> v = {
        "seed phrase", "recovery phrase", "secret phrase", "secret recovery phrase",
        "mnemonic phrase", "mnemonic", "private key", "private keys", "12-word",
        "24-word", "12 word", "24 word", "backup phrase", "wallet phrase",
    };
    return v;
}

// A sentence of `textLower` that asks for a wallet's secret - not one that
// warns never to give it away. Returns the secret named, or "".
std::string WalletSecretRequest(const std::string& textLower) {
    static const std::vector<std::string> asks = {
        "enter", "confirm", "verify", "validate", "provide", "submit", "send us",
        "send your", "share your", "import", "synchronize", "synchronise", "sync",
        "type in", "fill in", "re-enter", "update", "reactivate",
    };
    static const std::vector<std::string> negations = {
        "never", "not", "don't", "do not", "no one", "nobody", "won't", "nie",
        "niemals", "nicht",
    };
    std::size_t start = 0;
    while (start < textLower.size()) {
        std::size_t end = textLower.find_first_of(".!?;\n", start);
        if (end == std::string::npos) end = textLower.size();
        const std::string sentence = textLower.substr(start, end - start);
        if (const std::string* secret = FirstWordPhraseIn(sentence, WalletSecretPhrases()))
            if (FirstWordPhraseIn(sentence, asks) && !FirstWordPhraseIn(sentence, negations))
                return *secret;
        start = end + 1;
    }
    return std::string();
}

// A wallet address in `text` (case kept: Base58 tells 0/O and l/I apart):
// Bitcoin (bc1…, or 1…/3… of 26-35 characters), Ethereum (0x + 40 hex) or
// TRON (T…). "" when there is none.
std::string CryptoWalletAddress(const std::string& text) {
    static const std::regex bech32(R"(\b[bB][cC]1[ac-hj-np-zAC-HJ-NP-Z02-9]{25,87}\b)");
    static const std::regex ethereum(R"(\b0x[0-9a-fA-F]{40}\b)");
    static const std::regex base58(R"(\b[13T][1-9A-HJ-NP-Za-km-z]{25,34}\b)");
    // Not a part of a link: a token after "?token=" or "/" is not an address.
    auto inLink = [&text](std::ptrdiff_t at) {
        return at > 0 && std::string("/=?&#:%").find(text[at - 1]) != std::string::npos;
    };
    for (const std::regex* re : { &bech32, &ethereum })
        for (auto it = std::sregex_iterator(text.begin(), text.end(), *re);
             it != std::sregex_iterator(); ++it)
            if (!inLink(it->position())) return it->str();
    // A Base58 address mixes capitals, small letters and digits; a word or a
    // long number does not.
    for (auto it = std::sregex_iterator(text.begin(), text.end(), base58);
         it != std::sregex_iterator(); ++it) {
        if (inLink(it->position())) continue;
        const std::string hit = it->str();
        bool upper = false, lower = false, digit = false;
        for (std::size_t i = 1; i < hit.size(); ++i) {
            const unsigned char c = static_cast<unsigned char>(hit[i]);
            upper = upper || std::isupper(c);
            lower = lower || std::islower(c);
            digit = digit || std::isdigit(c);
        }
        if (upper && lower && digit) return hit;
    }
    return std::string();
}

// ---------------------------------------------------------------------------
// Fake invoices
// ---------------------------------------------------------------------------
// "Mahnung 2608144 - the attached invoice is overdue", with the "invoice" an
// .html file: opened, it is a page in the browser - a sign-in form dressed as
// the invoice viewer, or a script fetched from a hacked site - outside
// everything the mail reader guards. Invoices come as PDFs.
const std::vector<std::string>& InvoicePhrases() {
    static const std::vector<std::string> v = {
        "invoice", "invoices", "payment reminder", "reminder of payment", "overdue",
        "past due", "payment due", "outstanding balance", "outstanding amount",
        "outstanding invoice", "outstanding payment", "remittance", "payment advice",
        "proof of payment", "payment confirmation", "payment receipt", "receipt",
        "purchase order", "statement of account", "rechnung", "rechnungen",
        "mahnung", "zahlungserinnerung", "zahlungsaufforderung", "letzte mahnung",
        "zur zahlung f\xC3\xA4llig", "offene rechnung", "offenen betrag", "zahlungsavis",
        "facture", "factura", "fattura", "faktura",
    };
    return v;
}

// Web pages, by file name: what opens in the browser rather than a viewer.
bool IsWebPageName(const std::string& filename) {
    static const std::set<std::string> ext = {
        "htm", "html", "shtml", "xhtml", "xht", "mht", "mhtml",
    };
    return ext.count(ExtensionOf(filename)) > 0;
}

// What an attached page does once opened that a document never needs to:
// load a program from a website, send what is typed into it somewhere, move
// the browser on, show another site inside it, or run a script that decodes
// or writes a hidden page. The first such thing, said for the reason; ""
// when it does none of them.
std::string ActivePageBehaviour(const std::string& page) {
    auto where = [](const std::string& target) {
        std::string url = Trim(target);
        if (url.compare(0, 2, "//") == 0) url = "https:" + url;
        const std::string host = HostOf(url);
        return host.empty() ? Tr("another site") : host;
    };
    auto web = [](const std::string& target) {
        const std::string t = Lower(Trim(target));
        return t.compare(0, 7, "http://") == 0 || t.compare(0, 8, "https://") == 0 ||
               t.compare(0, 2, "//") == 0;
    };
    // The calls that turn a page into a program: where it sends the browser,
    // what it decodes, what it writes, what it fetches.
    auto scripted = [](const std::string& codeIn) -> const char* {
        const std::string code = Lower(codeIn);
        for (const char* call : { "location", "atob(", "unescape(", "eval(", "fromcharcode",
                                  "document.write", "fetch(", "xmlhttprequest", ".submit(",
                                  "window.open(" })
            if (Contains(code, call)) return call;
        return nullptr;
    };
    UltraCanvas::HTML::Parser parser;
    UltraCanvas::HTML::Document document = parser.Parse(page);
    if (!document.root) return std::string();
    std::string found;
    document.root->ForEachElement([&](UltraCanvas::HTML::Node& e) {
        const std::string tag = Lower(e.tag);
        if (tag == "script") {
            const std::string src = e.GetAttribute("src");
            if (!Trim(src).empty())
                found = TrF("loads a program (a script) from {0} when it is opened", where(src));
            else if (const char* call = scripted(e.TextContent()))
                found = TrF("runs a script that rewrites the page or sends the browser "
                            "elsewhere (\"{0}\")", call);
        } else if (tag == "form") {
            const std::string action = e.GetAttribute("action");
            found = web(action) ? TrF("has a form that sends what is typed into it to {0}", where(action))
                                : Tr("has a form to type into");
        } else if (tag == "meta" && Lower(Trim(e.GetAttribute("http-equiv"))) == "refresh" &&
                   Contains(Lower(e.GetAttribute("content")), "url=")) {
            const std::string content = e.GetAttribute("content");
            found = TrF("sends the browser on to {0}",
                        where(content.substr(Lower(content).find("url=") + 4)));
        } else if ((tag == "iframe" || tag == "frame" || tag == "embed") &&
                   web(e.GetAttribute("src"))) {
            found = TrF("shows a page of {0} inside it", where(e.GetAttribute("src")));
        } else if (tag == "object" && web(e.GetAttribute("data"))) {
            found = TrF("shows a page of {0} inside it", where(e.GetAttribute("data")));
        } else {
            // onload="location.href=…" and the like.
            for (const auto& attribute : e.attributes)
                if (Lower(attribute.first).compare(0, 2, "on") == 0)
                    if (const char* call = scripted(attribute.second)) {
                        found = TrF("runs a script that rewrites the page or sends the browser "
                                    "elsewhere (\"{0}\")", call);
                        break;
                    }
        }
        return found.empty();
    });
    return found;
}

// The display name's words, lowercased: "Luka Deveric | BUG Rohrreinigung
// <x@example.com>" -> luka, deveric, bug, rohrreinigung.
std::vector<std::string> DisplayNameWords(const std::string& fromName) {
    std::string name = fromName;
    if (const std::size_t lt = name.find('<'); lt != std::string::npos) name = name.substr(0, lt);
    std::vector<std::string> words;
    std::string word;
    for (std::size_t i = 0; i <= name.size(); ++i) {
        const unsigned char c = i < name.size() ? static_cast<unsigned char>(name[i]) : ' ';
        if (std::isalnum(c)) {
            word += static_cast<char>(std::tolower(c));
        } else {
            if (word.size() >= 2) words.push_back(word);
            word.clear();
        }
    }
    return words;
}

// Whether a domain's name (`label`: "bug-rohrreinigung" of
// bug-rohrreinigung.de) is the company in the display name: each part of it
// one of the name's words, or the name's words run together
// ("bugrohrreinigung"), or one long word of it ("rohrreinigung").
bool LabelIsDisplayName(const std::string& label, const std::vector<std::string>& words) {
    if (label.size() < 5 || words.empty()) return false;
    std::vector<std::string> parts;
    std::string part;
    for (std::size_t i = 0; i <= label.size(); ++i) {
        if (i == label.size() || label[i] == '-') {
            if (!part.empty()) parts.push_back(part);
            part.clear();
        } else {
            part += label[i];
        }
    }
    auto isWord = [&words](const std::string& p) {
        return std::find(words.begin(), words.end(), p) != words.end();
    };
    if (parts.size() >= 2 && std::all_of(parts.begin(), parts.end(), isWord)) return true;
    std::string squashed;
    for (const auto& p : parts) squashed += p;
    if (squashed.size() >= 6 && isWord(squashed)) return true;
    for (std::size_t i = 0; i < words.size(); ++i) {
        std::string run = words[i];
        for (std::size_t j = i + 1; j < words.size() && j < i + 3; ++j) {
            run += words[j];
            if (run == squashed) return true;
        }
    }
    return false;
}

// ---------------------------------------------------------------------------
// Counterfeit luxury goods
// ---------------------------------------------------------------------------
// "Rolex Watches Starting at Just $250", "Louis Vuitton bags from 89 EUR",
// "1:1 replica watches, AAA quality". No genuine Rolex costs $250: what the
// shop sells is a fake, or nothing at all - it takes the payment and the card
// details. A brand counts by a name nothing else is called ("omega" alone is
// a fatty acid, "hermes" a parcel service), with the price below which no
// genuine article of it is sold.
struct LuxuryBrand {
    const char*              name;        // as the reason names it
    std::vector<std::string> phrases;     // matched as words, lower case
    const char*              domainWord;  // in its own domains: rolex.com
    int                      floor;       // no genuine one costs less ($, €, £)
};

const std::vector<LuxuryBrand>& LuxuryBrands() {
    static const std::vector<LuxuryBrand> v = {
        { "Rolex", { "rolex", "rolexes" }, "rolex", 2000 },
        { "Patek Philippe", { "patek philippe", "patek" }, "patek", 5000 },
        { "Audemars Piguet", { "audemars piguet", "audemars" }, "audemarspiguet", 5000 },
        { "Richard Mille", { "richard mille" }, "richardmille", 10000 },
        { "Vacheron Constantin", { "vacheron constantin", "vacheron" }, "vacheron", 5000 },
        { "Hublot", { "hublot" }, "hublot", 2000 },
        { "Omega", { "omega seamaster", "omega speedmaster", "omega constellation",
                     "omega watch*" }, "omega", 1000 },
        { "Cartier", { "cartier" }, "cartier", 1000 },
        { "Breitling", { "breitling" }, "breitling", 1000 },
        { "Panerai", { "panerai" }, "panerai", 1000 },
        { "IWC", { "iwc schaffhausen", "iwc watch*", "iwc portugieser" }, "iwc", 1000 },
        { "Jaeger-LeCoultre", { "jaeger-lecoultre", "jaeger lecoultre" }, "jaeger", 2000 },
        { "TAG Heuer", { "tag heuer" }, "tagheuer", 500 },
        { "Louis Vuitton", { "louis vuitton" }, "louisvuitton", 500 },
        { "Herm\xC3\xA8s", { "birkin", "hermes kelly", "herm\xC3\xA8s kelly", "hermes bag*",
                             "herm\xC3\xA8s bag*" }, "hermes", 2000 },
        { "Chanel", { "chanel bag*", "chanel handbag*", "chanel flap*" }, "chanel", 1000 },
    };
    return v;
}

// What only a counterfeit calls itself.
const std::vector<std::string>& ReplicaPhrases() {
    static const std::vector<std::string> v = {
        "replica", "replicas", "1:1 copy", "1:1 copies", "1:1 quality", "aaa quality",
        "aaa+ quality", "aaa grade", "knockoff", "knockoffs", "knock-off", "knock-offs",
        "super clone", "superclone", "swiss clone", "clone watch*", "mirror quality",
        "imitation watch*", "imitation bag*", "fake watch*", "fake bag*",
        "high quality copies", "high-quality copies", "replik*", "nachbau",
    };
    return v;
}

// Words that sell: the price is an offer, not a news item about one.
const std::vector<std::string>& SalesPhrases() {
    static const std::vector<std::string> v = {
        "starting at", "starting from", "from", "only", "just", "sale", "% off",
        "discount*", "shop*", "order*", "buy", "price*", "deal*", "offer*", "ab nur", "nur",
    };
    return v;
}

// The lowest price in the text - "$250", "US$ 1,250", "199 €", "89 EUR",
// "£75.99" - as a whole amount, and the text it was written as; -1 when none.
long long LowestPrice(const std::string& textLower, std::string* written) {
    static const std::regex before(
        R"((?:\$|\xE2\x82\xAC|\xC2\xA3|usd|eur|euro|gbp)\s?(\d+(?:[,.]\d{3})*)(?:[.,]\d{1,2})?(?!\d))");
    static const std::regex after(
        R"((\d+(?:[,.]\d{3})*)(?:[.,]\d{1,2})?\s?(?:\$|\xE2\x82\xAC|\xC2\xA3|usd\b|eur\b|euros?\b|gbp\b|dollars?\b))");
    long long lowest = -1;
    for (const std::regex* re : { &before, &after }) {
        for (auto it = std::sregex_iterator(textLower.begin(), textLower.end(), *re);
             it != std::sregex_iterator(); ++it) {
            std::string digits;
            for (char c : (*it)[1].str()) if (std::isdigit(static_cast<unsigned char>(c))) digits += c;
            if (digits.empty() || digits.size() > 12) continue;
            const long long value = std::stoll(digits);
            if (value < 20) continue;   // "$0 shipping", "$5 off"
            if (lowest < 0 || value < lowest) {
                lowest = value;
                if (written) *written = Trim(it->str());
            }
        }
    }
    return lowest;
}

// ---------------------------------------------------------------------------
// Unsolicited SEO offers
// ---------------------------------------------------------------------------
// "I noticed a small SEO issue on your website ... I've put together a quick
// audit report. Would you like me to share it?" - from a stranger's free
// mailbox, as a "Re:" to a mail never sent. Three things together: search
// engines, the reader's own website, and an offer. "seo" counts only as
// "SEO" (seo-solicitation): written small it is a name as well.
const std::vector<std::string>& SeoPhrases() {
    static const std::vector<std::string> v = {
        "seo", "search engine optimization", "search engine optimisation",
        "search engine ranking*", "google ranking*", "ranking on google",
        "rank higher", "rank on the first page", "first page of google",
        "page 1 of google", "top of google", "google search results",
        "search results", "organic traffic", "backlink*", "domain authority",
        "suchmaschinenoptimierung", "google-ranking*",
    };
    return v;
}

const std::vector<std::string>& ReaderWebsitePhrases() {
    static const std::vector<std::string> v = {
        "your website", "your web site", "your site", "your webpage", "your web page",
        "your homepage", "your domain", "your online presence", "your business online",
        "ihre website", "ihre webseite", "ihre homepage", "deine website",
    };
    return v;
}

const std::vector<std::string>& PitchPhrases() {
    static const std::vector<std::string> v = {
        "audit", "report", "screenshot", "proposal", "quote", "free analysis",
        "would you like", "would you be interested", "are you interested",
        "interested in", "can i send", "may i send", "shall i send", "share it",
        "let me know", "looking forward to your response", "following up",
        "follow up", "packages", "affordable", "our services", "my services",
        "analyse", "analysis", "angebot", "kostenlos",
    };
    return v;
}

// ---------------------------------------------------------------------------
// Replies and forwards from strangers
// ---------------------------------------------------------------------------
// The reply or forward prefix a subject starts with ("re", "fw", "wg" ...),
// lowercased, or "" when it starts with none. The tags a mail server or a
// virus scanner puts in front ("*** VIRUS ***", "[SPAM]", "[EXTERNAL]") are
// read past: "*** VIRUS ***WG: Rechnung" is a forward.
std::string ReplyPrefixOf(const std::string& subject) {
    static const std::vector<std::string> prefixes = {
        // reply: English, German, Dutch / Scandinavian, Polish, Italian, French
        // and Finnish
        "re", "aw", "antw", "sv", "odp", "rif", "vs",
        // forward: English, German, French, Spanish / Portuguese, Dutch, Finnish
        "fw", "fwd", "wg", "tr", "rv", "enc", "doorst", "vl",
    };
    std::string s = Trim(subject);
    for (bool skipped = true; skipped && !s.empty();) {
        skipped = false;
        if (s.compare(0, 3, "***") == 0) {   // "*** VIRUS ***", "***SPAM***"
            const std::size_t end = s.find("***", 3);
            if (end == std::string::npos) break;
            s = Trim(s.substr(end + 3));
            skipped = true;
        } else if (s.front() == '[') {       // "[SPAM]", "[EXTERNAL]"
            const std::size_t end = s.find(']');
            if (end == std::string::npos || end > 40) break;
            s = Trim(s.substr(end + 1));
            skipped = true;
        }
    }
    const std::size_t colon = s.find(':');
    if (colon == std::string::npos || colon == 0 || colon > 8) return std::string();
    std::string word = Lower(s.substr(0, colon));
    // "Re[2]:", "RE (3):" - a count of replies.
    if (const std::size_t open = word.find_first_of("[( "); open != std::string::npos)
        word = Trim(word.substr(0, open));
    for (const std::string& p : prefixes)
        if (word == p) return p;
    return std::string();
}

bool IsForwardPrefix(const std::string& prefix) {
    return prefix == "fw" || prefix == "fwd" || prefix == "wg" || prefix == "tr" ||
           prefix == "rv" || prefix == "enc" || prefix == "doorst" || prefix == "vl";
}

// The domains of the Message-IDs an In-Reply-To or References header names
// ("<abc@kemink-fleisch.de>" -> "kemink-fleisch.de"), lowercased.
std::vector<std::string> MessageIdDomains(const std::string& header) {
    std::vector<std::string> out;
    std::size_t pos = 0;
    while ((pos = header.find('<', pos)) != std::string::npos) {
        const std::size_t end = header.find('>', pos);
        if (end == std::string::npos) break;
        const std::string id = header.substr(pos + 1, end - pos - 1);
        const std::size_t at = id.rfind('@');
        if (at != std::string::npos && at + 1 < id.size()) out.push_back(Lower(Trim(id.substr(at + 1))));
        pos = end + 1;
    }
    return out;
}

} // namespace

// ---------------------------------------------------------------------------
// Level names (stored in the database, so they must stay stable)
// ---------------------------------------------------------------------------
std::string ToString(ThreatLevel level) {
    switch (level) {
        case ThreatLevel::Unscanned:     return "unscanned";
        case ThreatLevel::Clean:         return "clean";
        case ThreatLevel::Advertisement: return "advertisement";
        case ThreatLevel::Suspicious:    return "suspicious";
        case ThreatLevel::Scam:          return "scam";
    }
    return "unscanned";
}

ThreatLevel ThreatLevelFromString(const std::string& s) {
    const std::string v = Lower(s);
    if (v == "clean")         return ThreatLevel::Clean;
    if (v == "advertisement") return ThreatLevel::Advertisement;
    if (v == "suspicious")    return ThreatLevel::Suspicious;
    if (v == "scam")          return ThreatLevel::Scam;
    return ThreatLevel::Unscanned;
}

std::string ThreatReport::Summary() const {
    std::string out;
    for (const auto& f : findings) {
        if (!out.empty()) out.push_back('\n');
        out += "\xE2\x80\xA2 ";   // "• "
        out += f.detail;
    }
    return out;
}

std::string ThreatReport::Codes() const {
    std::string out;
    for (const auto& f : findings) {
        if (!out.empty()) out.push_back(',');
        out += f.code;
    }
    return out;
}

bool ThreatReport::Has(const std::string& code) const {
    for (const auto& f : findings) if (f.code == code) return true;
    return false;
}

bool FindingEnabled(const ThreatScanOptions& o, const std::string& code) {
    if (code == "romance-scam")             return o.romance;
    if (code == "government-impersonation") return o.government;
    if (code == "advance-fee-fraud" || code == "reply-elsewhere") return o.advanceFee;
    if (code == "loan-offer-fraud")         return o.loanOffers;
    if (code == "crypto-content")           return o.cryptoCaution;
    if (code.compare(0, 7, "crypto-") == 0) return o.cryptoScams;
    if (code.compare(0, 11, "attachment-") == 0) return o.attachments;
    if (code == "spam-flag")                return o.spamFlag;
    if (code == "counterfeit-goods")        return o.counterfeits;
    if (code == "seo-solicitation")         return o.seoOffers;
    if (code == "unsolicited-reply")        return o.strangerReplies;
    static const std::set<std::string> phishing = {
        "auth-failure", "brand-impersonation", "sender-domain-lookalike",
        "borrowed-brand-pictures", "link-userinfo", "link-ip-host", "link-punycode",
        "link-nonascii-host", "link-shortener", "link-target-mismatch",
        "link-brand-mismatch", "link-brand-lookalike", "link-domain-lookalike",
        "link-disguised-address", "insecure-login-link",
        "many-foreign-domains", "credential-request", "reply-to-mismatch",
        "sender-company-mismatch",
    };
    if (phishing.count(code)) return o.phishing;
    return true;
}

namespace {
std::mutex         g_optionsMutex;
ThreatScanOptions  g_options;
} // namespace

void SetThreatScanOptions(const ThreatScanOptions& options) {
    std::lock_guard<std::mutex> lock(g_optionsMutex);
    g_options = options;
}

namespace {
std::mutex  g_listsMutex;
SenderLists g_lists;
} // namespace

std::string SenderLists::Normalize(const std::string& address) {
    return StableAddress(Bare(address));
}

std::string SenderLists::Bare(const std::string& address) {
    std::string a = address;
    if (const std::size_t lt = a.find('<'); lt != std::string::npos) {
        const std::size_t gt = a.find('>', lt);
        a = a.substr(lt + 1, gt == std::string::npos ? std::string::npos : gt - lt - 1);
    }
    return Lower(Trim(a));
}

std::string SenderLists::StableAddress(const std::string& bareAddress) {
    // "no-reply-REjD6rPynU0gNGG4w2exEQ@mail.anthropic.com": a new code in
    // every message, the same sender. The no-reply word as written, its
    // separator and code dropped: "no-reply@mail.anthropic.com".
    const std::size_t at = bareAddress.rfind('@');
    if (at == std::string::npos || at == 0) return bareAddress;
    std::string local = bareAddress.substr(0, at);
    // "name+code@shop.example": a tag on the mailbox (sub-addressing), the
    // same sender whatever follows the "+".
    if (const std::size_t plus = local.find('+'); plus != std::string::npos && plus > 0)
        return local.substr(0, plus) + bareAddress.substr(at);
    static const char* const words[] = {
        "do-not-reply", "do_not_reply", "donotreply", "no-reply", "no_reply", "noreply",
    };
    for (const char* w : words) {
        const std::size_t n = std::strlen(w);
        if (local.size() > n + 1 && local.compare(0, n, w) == 0 &&
            std::strchr("-_.+", local[n]) != nullptr)
            return local.substr(0, n) + bareAddress.substr(at);
    }
    return bareAddress;
}

std::string SenderLists::Entry(const std::string& typed, bool blockList) {
    std::string e = Normalize(typed);
    if (e.find_first_of(" \t,;") != std::string::npos) return std::string();
    if (blockList && e.find('@') == std::string::npos) e = "@" + e;   // a bare domain
    const std::size_t at = e.find('@');
    if (at == std::string::npos || e.find('@', at + 1) != std::string::npos) return std::string();
    const std::string domain = e.substr(at + 1);
    if (domain.find('.') == std::string::npos || domain.front() == '.' || domain.back() == '.')
        return std::string();
    if (at == 0 && !blockList) return std::string();   // trust is per address
    return e;
}

bool SenderLists::Trusts(const std::string& address) const {
    const std::string a = Normalize(address);
    // (or an entry made with a message's own code, before StableAddress)
    return !a.empty() && (trusted.count(a) > 0 || trusted.count(Bare(address)) > 0);
}

std::string SenderLists::BlockedBy(const std::string& address) const {
    const std::string a = Normalize(address);
    if (a.empty()) return std::string();
    if (blocked.count(a)) return a;
    if (const std::string bare = Bare(address); blocked.count(bare)) return bare;
    // The domain, and each domain above it: mail.shop.example, shop.example.
    const std::size_t at = a.rfind('@');
    std::string domain = at == std::string::npos ? std::string() : a.substr(at + 1);
    while (domain.find('.') != std::string::npos) {
        if (blocked.count("@" + domain)) return "@" + domain;
        domain = domain.substr(domain.find('.') + 1);
    }
    return std::string();
}

void SetSenderLists(const SenderLists& lists) {
    std::lock_guard<std::mutex> lock(g_listsMutex);
    g_lists = lists;
}

SenderLists GetSenderLists() {
    std::lock_guard<std::mutex> lock(g_listsMutex);
    return g_lists;
}

bool FindingKeptForTrustedSender(const std::string& code) {
    static const std::set<std::string> kept = {
        "auth-failure", "link-target-mismatch", "link-userinfo", "link-ip-host",
        "link-punycode", "link-nonascii-host", "link-brand-mismatch",
        "link-brand-lookalike", "link-domain-lookalike", "link-disguised-address",
        "attachment-disguised-executable", "attachment-active-page",
        "crypto-wallet-secret",
    };
    return kept.count(code) > 0;
}

ThreatScanOptions GetThreatScanOptions() {
    std::lock_guard<std::mutex> lock(g_optionsMutex);
    return g_options;
}

bool FindingOnlyFromStrangers(const std::string& code) {
    return code == "seo-solicitation" || code == "unsolicited-reply";
}

bool HasFindingCode(const std::string& codes, const std::string& code) {
    if (code.empty()) return false;
    std::size_t start = 0;
    while (start <= codes.size()) {
        std::size_t end = codes.find(',', start);
        if (end == std::string::npos) end = codes.size();
        if (codes.compare(start, end - start, code) == 0 && end - start == code.size())
            return true;
        start = end + 1;
    }
    return false;
}

// ---------------------------------------------------------------------------
// Link extraction
// ---------------------------------------------------------------------------
std::vector<std::string> ExtractImageHosts(const std::string& body) {
    std::vector<std::string> hosts;
    auto add = [&hosts](const std::string& source) {
        const std::string url = Trim(source);
        const std::string lower = Lower(url.substr(0, 8));
        if (lower.compare(0, 7, "http://") != 0 && lower.compare(0, 8, "https://") != 0) return;
        const std::string host = HostOf(url);
        if (!host.empty() && std::find(hosts.begin(), hosts.end(), host) == hosts.end())
            hosts.push_back(host);
    };
    UltraCanvas::HTML::Parser parser;
    UltraCanvas::HTML::Document document = parser.Parse(body);
    if (!document.root) return hosts;
    // The cascade gives each element the background images its style
    // attribute and the page's <style> sheets set - url() values a search of
    // the source cannot tell from a font's or a rule that matches nothing.
    UltraCanvas::HTML::StyleResolver resolver;
    for (const std::string& css : document.styleSheets) resolver.AddStyleSheet(css);
    resolver.Resolve(document);
    document.root->ForEachElement([&](UltraCanvas::HTML::Node& element) {
        if (element.tag == "img"
            || (element.tag == "input" && Lower(Trim(element.GetAttribute("type"))) == "image")) {
            add(element.GetAttribute("src"));
        }
        if (element.HasAttribute("background")) add(element.GetAttribute("background"));
        for (const std::string& image : resolver.StyleOf(&element).backgroundImages) add(image);
        return true;
    });
    return hosts;
}

// A bare mail address around the '@' at `at`: [start, end), or false when
// the text there is not one ("name@example.com" - a local part, and a domain
// with a dot and a top-level part of two letters or more).
static bool MailAddressAt(const std::string& s, std::size_t at, std::size_t& start,
                          std::size_t& end) {
    auto localChar = [](unsigned char c) {
        return std::isalnum(c) || c == '.' || c == '_' || c == '%' || c == '+' || c == '-';
    };
    auto domainChar = [](unsigned char c) { return std::isalnum(c) || c == '.' || c == '-'; };
    start = at;
    while (start > 0 && localChar(static_cast<unsigned char>(s[start - 1]))) --start;
    while (start < at && s[start] == '.') ++start;   // "...name" in running text
    end = at + 1;
    while (end < s.size() && domainChar(static_cast<unsigned char>(s[end]))) ++end;
    while (end > at + 1 && (s[end - 1] == '.' || s[end - 1] == '-')) --end;
    if (start == at || end == at + 1 || s[at + 1] == '.') return false;
    const std::string domain = s.substr(at + 1, end - at - 1);
    const std::size_t dot = domain.rfind('.');
    if (dot == std::string::npos || domain.size() - dot - 1 < 2) return false;
    for (std::size_t i = dot + 1; i < domain.size(); ++i)
        if (!std::isalpha(static_cast<unsigned char>(domain[i]))) return false;
    return true;
}

// The next link in plain text from byte `from`: a web address (http://,
// https://, www.), a mailto: address or a bare mail address, at [start, end).
// `href` is what it opens - "mailto:name@example.com" for a bare address -
// or empty when the text there turned out not to be a link. False when there
// is nothing more.
static bool NextPlainLink(const std::string& s, std::size_t from, std::size_t& start,
                          std::size_t& end, std::string& href) {
    start = std::string::npos;
    for (const char* proto : { "http://", "https://", "www.", "mailto:" }) {
        const std::size_t p = s.find(proto, from);
        if (p != std::string::npos && (start == std::string::npos || p < start))
            start = p;
    }
    // A bare address that starts before the first such link wins.
    for (std::size_t at = s.find('@', from); at != std::string::npos &&
             (start == std::string::npos || at < start);
         at = s.find('@', at + 1)) {
        std::size_t a = 0, b = 0;
        if (MailAddressAt(s, at, a, b) && a >= from && (start == std::string::npos || a < start)) {
            start = a;
            end = b;
            href = "mailto:" + s.substr(a, b - a);
            return true;
        }
    }
    if (start == std::string::npos) return false;
    end = start;
    while (end < s.size() && !std::isspace(static_cast<unsigned char>(s[end])) &&
           s[end] != '<' && s[end] != '>' && s[end] != '"' && s[end] != '\'')
        ++end;
    // Trailing sentence punctuation is not part of the link.
    while (end > start && std::string(".,;:!?)]").find(s[end - 1]) != std::string::npos)
        --end;
    href = s.substr(start, end - start);
    const bool mailto = href.compare(0, 7, "mailto:") == 0;
    if (mailto ? href.find('@') == std::string::npos : HostOf(href).empty()) href.clear();
    return true;
}

std::string PlainLinkAt(const std::string& text, std::size_t offset) {
    std::size_t i = 0, start = 0, end = 0;
    std::string href;
    while (i < text.size() && NextPlainLink(text, i, start, end, href)) {
        if (start > offset) break;
        if (offset < end) return href;
        i = end > start ? end : start + 1;
    }
    return std::string();
}

std::string LinkHost(const std::string& url) { return HostOf(url); }

std::vector<std::pair<std::size_t, std::size_t>> PlainLinkSpans(const std::string& text) {
    std::vector<std::pair<std::size_t, std::size_t>> spans;
    std::size_t i = 0, start = 0, end = 0;
    std::string href;
    while (i < text.size() && NextPlainLink(text, i, start, end, href)) {
        if (!href.empty() && end > start) spans.emplace_back(start, end);
        i = end > start ? end : start + 1;
    }
    return spans;
}

std::vector<MessageLink> ExtractLinks(const std::string& body, bool isHtml) {
    std::vector<MessageLink> links;
    if (body.empty()) return links;

    if (!isHtml) {
        std::size_t i = 0, start = 0, end = 0;
        std::string href;
        while (i < body.size() && NextPlainLink(body, i, start, end, href)) {
            if (!href.empty()) {
                MessageLink link;
                link.href = href;
                link.host = HostOf(href);   // "" for a mail address, as for HTML's mailto:
                links.push_back(link);
            }
            i = end > start ? end : start + 1;
        }
        return links;
    }

    // HTML: the elements that navigate - <a href>, <area href>, <form action> -
    // from the parsed page, in document order. The parser decodes the
    // attribute values; a link's text is what it shows (a word dressed up with
    // <b> stays whole, a "button" table's cells a space apart). Comments,
    // <script> and <style> hold no links.
    UltraCanvas::HTML::Parser parser;
    UltraCanvas::HTML::ParseOptions options;
    options.keepWhitespaceNodes = true;   // "Click <b>here</b>": the space between
    UltraCanvas::HTML::Document document = parser.Parse(body, options);
    if (!document.root) return links;
    document.root->ForEachElement([&](UltraCanvas::HTML::Node& element) {
        const bool anchor = element.tag == "a" || element.tag == "area";
        if (!anchor && element.tag != "form") return true;
        const std::string href = Trim(element.GetAttribute(anchor ? "href" : "action"));
        if (href.empty()) return true;
        MessageLink link;
        link.href = href;
        if (element.tag == "a") link.text = UltraCanvas::HTML::ExtractPlainText(element);
        link.host = HostOf(href);
        links.push_back(link);
        return true;
    });
    return links;
}

// ---------------------------------------------------------------------------
// The scan
// ---------------------------------------------------------------------------
ThreatReport ScanMessage(const ScanInput& input) {
    ThreatReport report;
    report.level = ThreatLevel::Clean;

    const std::string senderDomain = DomainOfAddress(
        input.fromAddr.empty() ? input.fromName : input.fromAddr);
    const std::string senderReg    = RegistrableDomain(senderDomain);
    const SenderBrand* senderBrand = BrandForDomain(senderDomain);

    const std::string bodyLower = Lower(input.bodyIsHtml ? UltraCanvas::HTML::ExtractPlainText(input.body)
                                                         : input.body);
    const auto links = ExtractLinks(input.body, input.bodyIsHtml);

    // ---- Bulk / marketing markers -----------------------------------------
    const std::string precedence = Lower(input.precedence);
    const std::string autoSubmitted = Lower(Trim(input.autoSubmitted));
    report.bulk = !input.listUnsubscribe.empty() || precedence == "bulk" ||
                  precedence == "list" || precedence == "junk" ||
                  (!autoSubmitted.empty() && autoSubmitted != "no");

    // ---- Server-side spam verdicts ----------------------------------------
    if (Lower(Trim(input.spamFlag)) == "yes" ||
        Lower(input.spamStatus).compare(0, 4, "yes,") == 0 ||
        Lower(Trim(input.spamStatus)) == "yes") {
        Add(report, 40, "spam-flag",
            Tr("The receiving server already marked this message as spam."));
    }

    // ---- Authentication results -------------------------------------------
    // The receiving server's verdict on the From domain. A proven domain is
    // the sender's own - not a promise that the mail is harmless (a fraudster
    // can sign for a domain of their own), but it does mean the things a
    // genuine sender's mail service does are not signs of forgery: links
    // through its click tracker, a reply address at its help desk, links to
    // many sites.
    const AuthResults auth = ParseAuthenticationResults(input.authResults);
    report.verifiedDomain = VerifiedSenderDomain(auth, senderDomain, &report.verifiedBy);
    const bool authenticated = !report.verifiedDomain.empty();
    // A registry brand's own domain, proven: the mail really is the brand's.
    const bool verifiedBrand = authenticated && senderBrand != nullptr;
    bool dkimFailed = false;
    for (const auto& sig : auth.dkim) dkimFailed = dkimFailed || sig.first == "fail";
    // A failure counts when DMARC says so, or - with no DMARC result - when
    // SPF or a signature failed and nothing passed: forwarded mail fails SPF
    // and a second, foreign signature may fail while the sender's own passes.
    if (auth.dmarc == "fail" ||
        (auth.dmarc.empty() && !authenticated && (auth.spf == "fail" || dkimFailed))) {
        Add(report, 30, "auth-failure",
            Tr("The sending domain failed its own SPF/DKIM/DMARC checks, so the "
               "From address may be forged."));
    } else if (authenticated) {
        report.score -= 10;   // the From address is at least genuinely theirs
    }

    // ---- The sender claims a brand its address does not belong to ---------
    const SenderBrand* claimed = BrandNamedIn(input.fromName);
    if (!claimed) claimed = BrandNamedIn(input.subject);
    if (claimed && !DomainBelongsToBrand(senderDomain, *claimed)) {
        const bool fromMailbox = IsPersonalMailboxDomain(senderDomain);
        Add(report, fromMailbox ? 55 : 40, "brand-impersonation",
            TrF("The message presents itself as {0}, but it was sent from {1}, which is not {0}.",
                claimed->name, senderDomain.empty() ? Tr("an address with no domain") : senderDomain));
    }

    // ---- A sender domain dressed up as a brand's ---------------------------
    // The From address itself pretends: "faceebookinbox.biz",
    // "paypal-secure-login.com", "amaz0n-billing.com",
    // "paypal.com.account-check.ru" (BrandImitatedByDomain). A domain can sign
    // its own mail, so a proven look-alike is still a look-alike.
    {
        const DomainLookalike lookalike = BrandImitatedByDomain(senderDomain);
        if (lookalike.brand) {
            Add(report, lookalike.kind == LookalikeKind::Name ? 45 : 50,
                "sender-domain-lookalike",
                TrF("The sender's domain {0} {1}, but it is not one of {2}'s domains.",
                    senderDomain, DescribeLookalike(lookalike), lookalike.brand->name));
        }
    }

    // ---- Pictures borrowed from a brand the mail is not from --------------
    // The message's pictures come from a site its display name (or subject)
    // names - gotinder.com for "Tinder" - but it was sent from elsewhere and
    // none of its links go to that site: the look of a well-known service
    // dressed over links to somewhere else. Needs no brand table.
    if (input.bodyIsHtml) {
        std::vector<std::string> nameWords;
        {
            const std::string names = Lower(input.fromName + " " + input.subject);
            std::string word;
            for (std::size_t i = 0; i <= names.size(); ++i) {
                const char c = i < names.size() ? names[i] : ' ';
                if (std::isalnum(static_cast<unsigned char>(c))) word += c;
                else {
                    if (word.size() >= 4) nameWords.push_back(word);
                    word.clear();
                }
            }
        }
        std::set<std::string> linkRegs;
        for (const auto& link : links)
            if (!link.host.empty()) linkRegs.insert(RegistrableDomain(link.host));
        const std::string senderLower = Lower(senderReg);
        // Without a word of a name to find, no picture can be borrowed: the
        // page is not parsed again for it.
        const std::vector<std::string> imageHosts =
            nameWords.empty() ? std::vector<std::string>() : ExtractImageHosts(input.body);
        for (const std::string& imageHost : imageHosts) {
            const std::string imageReg = RegistrableDomain(imageHost);
            if (imageReg.empty() || imageReg == senderReg || linkRegs.count(imageReg)) continue;
            const std::string label = imageReg.substr(0, imageReg.find('.'));
            std::string named;
            for (const std::string& w : nameWords)
                if (label.find(w) != std::string::npos && senderLower.find(w) == std::string::npos) {
                    named = w;
                    break;
                }
            if (named.empty()) continue;
            const std::string where = linkRegs.empty() ? Tr("nowhere on that site")
                                                       : *linkRegs.begin();
            Add(report, 30, "borrowed-brand-pictures",
                TrF("The message shows pictures from {0} (the \"{1}\" it names) but was sent "
                    "from {2}, and its links go to {3}, not to {0}.",
                    imageReg, named, senderDomain.empty() ? Tr("an unknown address") : senderDomain,
                    where));
            break;
        }
    }

    // ---- Link rules --------------------------------------------------------
    std::set<std::string> foreignDomains;
    std::set<std::string> lookalikeHostsChecked;   // once per host, not per link
    for (const auto& link : links) {
        if (link.host.empty()) continue;
        const std::string linkReg = RegistrableDomain(link.host);
        const bool ownDomain = !senderReg.empty() &&
            (linkReg == senderReg || SameOrganisation(senderReg, linkReg, authenticated));
        if (!ownDomain) foreignDomains.insert(linkReg);

        // A target hidden behind userinfo: http://paypal.com@203.0.113.9/…
        std::string userinfo, host;
        SplitAuthority(link.href, userinfo, host);
        if (!userinfo.empty() && userinfo.find('.') != std::string::npos) {
            Add(report, 45, "link-userinfo",
                TrF("A link is written as \"{0}\": everything before the @ is ignored by the "
                    "browser, which goes to {1}.", userinfo + "@" + host, host));
        }

        // "https:////shop.example.ru/": the browser goes to shop.example.ru,
        // a filter reading the address as written finds no site at all. No
        // mail program writes an address like that; a spammer hiding one does.
        const std::string disguised = DisguisedSeparators(link.href);
        if (!disguised.empty()) {
            const std::size_t colon = link.href.find(':');
            Add(report, 25, "link-disguised-address",
                TrF("A link is written \"{0}\" instead of \"{1}\": the browser still goes to "
                    "{2}, but a spam filter reading the address as written finds no site to check.",
                    link.href.substr(0, colon + 1) + disguised + link.host,
                    link.href.substr(0, colon + 1) + "//" + link.host, link.host));
        }

        if (IsIpLiteral(link.host)) {
            Add(report, 35, "link-ip-host",
                TrF("A link points straight at the numeric address {0} instead of a named site.",
                    link.host));
        }
        if (HasPunycodeLabel(link.host)) {
            Add(report, 25, "link-punycode",
                TrF("A link uses a punycode host ({0}), which can be drawn to look like a "
                    "familiar name.", link.host));
        }
        if (HasNonAscii(link.host)) {
            Add(report, 25, "link-nonascii-host",
                Tr("A link's host contains non-Latin characters that can imitate ordinary letters."));
        }
        if (Shorteners().count(linkReg)) {
            Add(report, 12, "link-shortener",
                TrF("A link is hidden behind the shortener {0}, so its real destination cannot "
                    "be seen.", linkReg));
        }

        // The anchor text names one address and the link goes to another -
        // unless the address named is the proven sender's own, and the link
        // goes through its mail service's click tracker.
        const std::string claimedHost = ClaimedHostIn(link.text);
        if (!claimedHost.empty()) {
            const std::string claimedReg = RegistrableDomain(claimedHost);
            if (!claimedReg.empty() && claimedReg != linkReg && !ownDomain &&
                !(authenticated && claimedReg == senderReg)) {
                Add(report, 50, "link-target-mismatch",
                    TrF("A link reads \"{0}\" but actually goes to {1}.", claimedHost, link.host));
            }
        }

        // A button or link that names a brand and goes somewhere else entirely
        // (the brand itself, proven, links where it likes).
        if (!link.text.empty() && !verifiedBrand) {
            const SenderBrand* linkBrand = BrandNamedIn(link.text);
            if (linkBrand && !DomainBelongsToBrand(link.host, *linkBrand) &&
                !(senderBrand && senderBrand->id == linkBrand->id)) {
                Add(report, 20, "link-brand-mismatch",
                    TrF("A link labelled \"{0}\" does not go to {1} but to {2}.", Trim(link.text),
                        linkBrand->name, link.host));
            }
        }

        // A link to a domain dressed up as a brand's - "faceebook-login.com",
        // "paypa1.com", "pаypal.com" in Cyrillic letters (BrandImitatedByDomain,
        // as for the sender). The sender's own domain is the sender rule's.
        if (!ownDomain && !report.Has("link-domain-lookalike") &&
            lookalikeHostsChecked.insert(link.host).second) {
            const DomainLookalike l = BrandImitatedByDomain(link.host);
            if (l.brand) {
                Add(report, l.kind == LookalikeKind::Name ? 40 : 50, "link-domain-lookalike",
                    link.text.empty()
                        ? TrF("A link goes to {0}, which {1} - not one of {2}'s domains.",
                              link.host, DescribeLookalike(l), l.brand->name)
                        : TrF("A link labelled \"{0}\" goes to {1}, which {2} - not one of {3}'s "
                              "domains.", Trim(link.text), link.host, DescribeLookalike(l),
                              l.brand->name));
            }
        }

        // A brand's name worn as a subdomain: apple-id.verify.example.ru.
        const std::string hostPrefix = link.host.size() > linkReg.size()
            ? link.host.substr(0, link.host.size() - linkReg.size() - 1) : std::string();
        if (!hostPrefix.empty()) {
            std::string spaced = hostPrefix;
            for (char& c : spaced) if (c == '-' || c == '.') c = ' ';
            const SenderBrand* worn = BrandNamedIn(spaced);
            if (worn && !DomainBelongsToBrand(link.host, *worn)) {
                Add(report, 40, "link-brand-lookalike",
                    TrF("A link wears {0}'s name in front of an unrelated domain ({1}).",
                        worn->name, link.host));
            }
        }

        // A login form or sign-in link over plain HTTP.
        if (Lower(link.href).compare(0, 7, "http://") == 0) {
            const std::string hrefLower = Lower(link.href);
            for (const char* word : { "login", "signin", "sign-in", "account", "verify",
                                      "password", "secure", "update" }) {
                if (Contains(hrefLower, word)) {
                    Add(report, 20, "insecure-login-link",
                        Tr("A sign-in link is unencrypted (http://), so anything typed on that "
                           "page travels in the clear."));
                    break;
                }
            }
        }
    }

    if (!authenticated && foreignDomains.size() >= 5) {
        Add(report, 8, "many-foreign-domains",
            TrF("The message links to {0} different domains, none of them the sender's.",
                foreignDomains.size()));
    }

    // ---- Language that asks for credentials, plus a link off-domain -------
    // Not from a proven registry brand: the bank itself asking to update
    // account details is the bank.
    if (!foreignDomains.empty() && !verifiedBrand) {
        for (const auto& phrase : CredentialPhrases()) {
            if (Contains(bodyLower, phrase)) {
                Add(report, 30, "credential-request",
                    TrF("The message asks the reader to confirm account or payment details "
                        "(\"{0}\") and links away from the sender's own domain.", phrase));
                break;
            }
        }
    }

    // ---- Advance-fee fraud ("Nigeria connection" / 419) --------------------
    {
        const std::string story = Lower(input.subject) + "\n" + bodyLower;
        const std::string sum = LargeMoneySum(story);
        if (!sum.empty()) {
            const std::string* deceased = FirstPhraseIn(story, DeceasedPhrases());
            const std::string* fee      = FirstPhraseIn(story, FeePhrases());
            const std::string* setting  = FirstPhraseIn(story, AdvanceFeeStoryPhrases());
            const std::string* placement = FirstPhraseIn(story, FundPlacementPhrases());
            // Replies routed to another domain than the one it came from - a
            // hijacked mailbox sends, the fraudster's own reads the answers
            // ("no-reply@innink.co.uk", Reply-To info@teamtrack.co.tz). Proven
            // or not: the From domain being genuine is the hijack.
            std::string replyDomain;
            if (!input.replyTo.empty() && !senderReg.empty()) {
                const std::string replyReg = RegistrableDomain(DomainOfAddress(input.replyTo));
                if (!replyReg.empty() && replyReg != senderReg)
                    replyDomain = DomainOfAddress(Lower(input.replyTo));
            }
            const std::string* pretended =
                Trim(input.inReplyTo).empty() && Trim(input.references).empty()
                    ? FirstPhraseIn(story, PretendedReplyPhrases()) : nullptr;
            const int parts = (deceased ? 1 : 0) + (fee ? 1 : 0) + (setting ? 1 : 0) +
                              (placement ? 1 : 0) + (!replyDomain.empty() ? 1 : 0) +
                              (pretended ? 1 : 0);
            // The headers alone (a Reply-To elsewhere, a thank-you) are no
            // story: one ingredient of the letter itself is needed.
            const bool told = deceased || fee || setting || placement;
            if (told) {
                std::vector<std::string> extras;
                if (deceased) extras.push_back(TrF("a dead relative, an estate or money nobody claimed (\"{0}\")", *deceased));
                if (fee)      extras.push_back(TrF("taxes or fees to be paid first (\"{0}\")", *fee));
                if (setting)  extras.push_back(Quoted(*setting));
                if (placement) extras.push_back(TrF("money to be moved into the reader's account or invested by them (\"{0}\")", *placement));
                if (!replyDomain.empty()) extras.push_back(TrF("replies that go to another domain ({0})", replyDomain));
                if (pretended) extras.push_back(TrF("thanks for an answer the reader never sent (\"{0}\")", *pretended));
                const std::string why = TrF("{0} {1}",
                    TrF("The message promises a large sum of money (\"{0}\") and mentions {1}.", sum,
                        JoinList(extras)),
                    Tr("That is the pattern of an advance-fee (\"Nigeria connection\") scam: "
                       "the money never exists, the fees you pay are the theft."));
                // Money plus one ingredient is worth a second look; money plus
                // two (an estate *and* a fee, say) is the scam itself; three
                // are it even from a mailbox that proved its domain (taken
                // over: the proof's -10 must not make it a second look).
                Add(report, parts >= 3 ? 60 : parts >= 2 ? 50 : 25, "advance-fee-fraud", why);
            }
        }
    }

    // ---- Loan and credit offers ---------------------------------------------
    // A loan, a credit line or "funding for your project" offered out of the
    // blue: unless a bank proved it wrote the mail, it is advance-fee fraud
    // dressed as a lender. With a rate, a repayment or a sum named it is the
    // scam itself; the bare offer from an unproven sender is worth a second
    // look. A sender that proved its own domain (a lender's newsletter, a
    // colleague) is only asked a second look, and its bulk mail not at all;
    // so is a bank's own address that nothing proved (the server may not
    // have checked).
    {
        const std::string offerText = StraightQuotes(Lower(input.subject) + "\n" + bodyLower);
        const bool bankDomain = senderBrand && senderBrand->category == BrandCategory::Banking;
        const bool provenBank = verifiedBrand && bankDomain;
        const bool freeSender = IsPersonalMailboxDomain(senderDomain);
        const bool ownDomain = (authenticated && !freeSender) || bankDomain;
        const std::string* offer = FirstWordPhraseIn(offerText, LoanOfferPhrases());
        if (offer && !provenBank && !IsGovernmentDomain(senderDomain) &&
            !(report.bulk && ownDomain)) {
            std::string terms = LoanRate(offerText);
            if (terms.empty())
                if (const std::string* t = FirstWordPhraseIn(offerText, LoanTermsPhrases())) terms = *t;
            const std::string sum = LargeMoneySum(offerText);
            const std::string* fee = FirstPhraseIn(offerText, FeePhrases());
            const bool specific = !terms.empty() || !sum.empty();
            const int weight = ownDomain ? (specific ? 25 : 0) : (specific ? 50 : 30);
            if (weight > 0) {
                std::vector<std::string> extras;
                if (!sum.empty())   extras.push_back(TrF("a large sum (\"{0}\")", sum));
                if (!terms.empty()) extras.push_back(TrF("its terms (\"{0}\")", terms));
                if (fee)            extras.push_back(TrF("a fee (\"{0}\")", *fee));
                const std::string from =
                    freeSender ? TrF("it came from a free mailbox ({0})", senderDomain) : senderDomain;
                std::string why =
                    extras.empty()
                        ? TrF("The message offers a loan, credit or funding (\"{0}\"), but it was "
                              "not sent by a bank", *offer)
                        : TrF("The message offers a loan, credit or funding (\"{0}\") and names {1}, "
                              "but it was not sent by a bank", *offer, JoinList(extras));
                if (!from.empty()) why = freeSender ? TrF("{0} - {1}", why, from) : Bracketed(why, from);
                why = ThenSentence(why, Tr("Banks do not offer loans to strangers by email; the \"lender\" asks "
                                 "for a processing fee, an insurance or a transfer charge first, and "
                                 "the loan never comes."));
                Add(report, weight, "loan-offer-fraud", why);
            }
        }
    }

    // ---- Counterfeit luxury goods -----------------------------------------
    // A Rolex for $250, "1:1 replica" Louis Vuitton bags: a fake, or nothing
    // at all once paid. Not from the brand's own domain. A domain proven to
    // be the sender's own, sending its bulk mail, is a shop with a name to
    // lose: a low price alone is only a hint there (an Omega strap, a used
    // Cartier box), a "replica" never is.
    {
        const std::string text = StraightQuotes(Lower(input.subject) + "\n" + bodyLower);
        const LuxuryBrand* brand = nullptr;
        for (const LuxuryBrand& b : LuxuryBrands()) {
            if (FirstWordPhraseIn(text, b.phrases)) { brand = &b; break; }
        }
        std::string senderLabel = senderReg.substr(0, senderReg.find('.'));
        senderLabel.erase(std::remove(senderLabel.begin(), senderLabel.end(), '-'), senderLabel.end());
        if (brand && !Contains(senderLabel, brand->domainWord)) {
            const std::string* replica = FirstWordPhraseIn(text, ReplicaPhrases());
            std::string price;
            const long long lowest = LowestPrice(text, &price);
            const bool cheap = lowest >= 0 && lowest < brand->floor &&
                               FirstWordPhraseIn(text, SalesPhrases()) != nullptr;
            if (replica || cheap) {
                int weight = replica && cheap ? 45 : replica ? 40 : 30;
                if (!replica && authenticated && report.bulk) weight = 15;
                std::string floor = std::to_string(brand->floor);
                for (int i = static_cast<int>(floor.size()) - 3; i > 0; i -= 3)
                    floor.insert(static_cast<std::size_t>(i), ",");
                std::string why =
                    cheap && replica
                        ? TrF("The message sells {0} for {1}, when a genuine one costs {2} dollars or "
                              "euros at the very least, and calls it \"{3}\"", brand->name, price,
                              floor, *replica)
                    : cheap
                        ? TrF("The message sells {0} for {1}, when a genuine one costs {2} dollars or "
                              "euros at the very least", brand->name, price, floor)
                        : TrF("The message sells {0} and calls it \"{1}\"", brand->name, *replica);
                why = ThenSentence(why, Tr("Luxury watches and bags sold at such prices are counterfeit, or "
                                 "never arrive: the shop keeps the payment and the card details."));
                Add(report, weight, "counterfeit-goods", why);
            }
        }
    }

    // ---- Unsolicited SEO offers -------------------------------------------
    // A stranger who "noticed an SEO issue on your website" sells search
    // engine services. Not from a proven registry brand (a search console's
    // own notices), and a proven domain's bulk mail - a newsletter the reader
    // signed up for - is only a hint. A known contact's mail is spared by the
    // badge, which knows the address book (FindingOnlyFromStrangers).
    {
        const std::string text = StraightQuotes(Lower(input.subject) + "\n" + bodyLower);
        // "seo" alone counts written "SEO": in lower case it is also a name
        // (Seo-yeon, Mr Seo), and a friend called Seo may mention a website.
        const std::string* seo = FirstWordPhraseIn(text, SeoPhrases());
        if (seo && *seo == "seo") {
            const std::string* other = nullptr;
            for (const auto& p : SeoPhrases())
                if (p != "seo" && ContainsPhrase(text, p)) { other = &p; break; }
            const std::string bodyText = input.bodyIsHtml
                ? UltraCanvas::HTML::ExtractPlainText(input.body) : input.body;
            if (other) seo = other;
            else if (!ContainsPhrase(input.subject + "\n" + bodyText, "SEO")) seo = nullptr;
        }
        const std::string* site = FirstWordPhraseIn(text, ReaderWebsitePhrases());
        const std::string* pitch = FirstWordPhraseIn(text, PitchPhrases());
        if (seo && site && pitch && !verifiedBrand) {
            const bool freeSender = IsPersonalMailboxDomain(senderDomain);
            // "Re: Following up" with nothing it replies to.
            const std::string subject = Lower(Trim(input.subject));
            const bool fakeReply = (subject.compare(0, 3, "re:") == 0 ||
                                    subject.compare(0, 3, "aw:") == 0) &&
                                   Trim(input.inReplyTo).empty() && Trim(input.references).empty();
            int weight = freeSender ? 35 : authenticated ? 22 : 30;
            if (authenticated && report.bulk && !freeSender) weight = 10;
            if (fakeReply) weight += 10;
            weight = std::min(weight, 40);   // spam, not a scam: alone it stays below 45
            const std::string seoWord = *seo == "seo" ? std::string("SEO") : *seo;
            std::string why = TrF("The message offers search engine services (\"{0}\") for {1}",
                                  seoWord, *site);
            if (freeSender) why += TrF(", from a free mailbox ({0})", senderDomain);
            if (fakeReply)
                why += TrF(", and calls itself a reply (\"{0}\") to a message that was never sent",
                           Trim(input.subject));
            why = ThenSentence(why, Tr("Unsolicited SEO offers are sent to every address on a list; the "
                             "\"audit\" or \"report\" is the sales pitch, and an answer only "
                             "confirms the address for more."));
            Add(report, weight, "seo-solicitation", why);
        }
    }

    // ---- Replies and forwards from strangers ------------------------------
    // "WG: Rechnung 373115", "Re: Riscos Cloverleaf sales": a forward of an
    // invoice from someone the reader never wrote to, a "reply" to a sales
    // mail the reader never answered. A genuine reply comes from someone the
    // reader wrote to - who is in the address book, since UltraMail adds the
    // people the reader writes to - so this counts only for strangers: the
    // badge spares a contact (FindingOnlyFromStrangers), and "Add to contacts"
    // in the warning strip says the reader knows the sender. Not for a
    // mailing list's post (List-Id), nor a proven registry brand's (a help
    // desk answering a ticket). Stronger when the "reply" names no message it
    // answers, or a thread of another company's: the sender was never in it.
    if (const std::string prefix = ReplyPrefixOf(input.subject);
        !prefix.empty() && Trim(input.listId).empty() && !verifiedBrand &&
        // an SEO pitch's fake "Re:" is counted there already
        !(input.options.seoOffers && report.Has("seo-solicitation"))) {
        const bool forward = IsForwardPrefix(prefix);
        std::vector<std::string> thread = MessageIdDomains(input.inReplyTo);
        for (std::string& d : MessageIdDomains(input.references))
            if (std::find(thread.begin(), thread.end(), d) == thread.end()) thread.push_back(std::move(d));
        const bool noThread = Trim(input.inReplyTo).empty() && Trim(input.references).empty();
        std::string otherCompany;   // a thread only of another domain's messages
        if (!thread.empty() && !senderReg.empty()) {
            bool senderInThread = false;
            for (const std::string& d : thread)
                senderInThread = senderInThread || RegistrableDomain(d) == senderReg;
            if (!senderInThread) otherCompany = thread.front();
        }
        int weight = 30;
        if (noThread || !otherCompany.empty()) weight += 10;
        // A "reply" with an unsubscribe link: a mailing tool's sequence, not a person.
        if (report.bulk) weight += 5;
        // An invoice forwarded by a stranger: the classic fake ("please pay by
        // the 15th") with the payment details or a "document" changed.
        const std::string text = StraightQuotes(Lower(input.subject) + "\n" + bodyLower);
        static const std::vector<std::string> invoice = {
            "invoice*", "rechnung*", "facture*", "factura*", "fattura*", "factuur*",
            "payment due", "zahlung*", "overdue", "remittance",
        };
        const std::string* bill = FirstWordPhraseIn(text, invoice);
        if (bill) weight += 5;
        weight = std::min(weight, 40);   // alone, below a scam's 45
        const std::string subject = Trim(input.subject);
        std::string why = forward
            ? TrF("The message is a forward (\"{0}\") from a sender you have never written to", subject)
            : TrF("The message calls itself a reply (\"{0}\") from a sender you have never written to",
                  subject);
        if (noThread)
            why += forward ? Tr(", and names no message it forwards")
                           : Tr(", to a message that was never sent");
        else if (!otherCompany.empty())
            why += TrF(", in a conversation of {0} that {1} was never part of", otherCompany,
                       senderDomain.empty() ? Tr("the sender") : senderDomain);
        if (report.bulk) why += Tr(", sent by a mailing tool (it has an unsubscribe link)");
        if (bill) {
            std::string word = *bill;
            if (word.back() == '*') word.pop_back();
            why += TrF("; it is about a bill (\"{0}\")", word);
        }
        why = ThenSentence(why, Tr("A \"Re:\" or \"Fw:\" from a stranger is a common trick to look like an "
                         "ongoing conversation. If you know the sender, add them to your contacts."));
        Add(report, weight, "unsolicited-reply", why);
    }

    // ---- Government agencies and international organisations -------------
    // A letter in the FBI's, Interpol's or the IMF's name from an address that
    // is not theirs. In the sender's name or domain it is a claim on its own
    // ("FBI <director@fbi-atm-center.example>"); in the subject or the text it
    // counts when it addresses the reader about money, a case or an arrest -
    // a news item about the FBI does not. Not for a newsletter from a domain
    // of its own, and not where the brand table already said so.
    bool agencyDomain = IsGovernmentDomain(senderDomain);   // one agency may name another
    for (const Agency& agency : Agencies())
        for (const auto& d : agency.domains)
            agencyDomain = agencyDomain || RegistrableDomain(senderDomain) == RegistrableDomain(d);
    if (!(input.options.phishing && report.Has("brand-impersonation")) && !agencyDomain &&
        !(report.bulk && !IsPersonalMailboxDomain(senderDomain))) {
        std::string who = input.fromName.empty() ? input.fromAddr : input.fromName;
        if (const std::size_t lt = who.find('<'); lt != std::string::npos) who = who.substr(0, lt);
        std::string domainWords = senderDomain;
        for (char& c : domainWords) if (c == '.' || c == '-' || c == '_') c = ' ';
        const std::string named = Lower(who) + " " + domainWords;
        const std::string letterText = Lower(input.subject) + "\n" + bodyLower;
        for (const Agency& agency : Agencies()) {
            const std::string from = senderDomain.empty() ? Tr("an address with no domain")
                                                          : senderDomain;
            if (const std::string* claim = FirstWordPhraseIn(named, agency.claims)) {
                Add(report, 45, "government-impersonation",
                    TrF("The message presents itself as {0} (\"{1}\"), but it was sent from {2}, "
                        "which is not a government address.", AgencyName(agency), *claim, from));
                break;
            }
            const std::string* claim = FirstWordPhraseIn(letterText, agency.claims);
            const std::string* letter = claim ? FirstWordPhraseIn(letterText, OfficialLetterPhrases())
                                              : nullptr;
            if (claim && letter) {
                Add(report, 30, "government-impersonation",
                    TrF("The message speaks in the name of {0} about your money, a case or an "
                        "arrest (\"{1}\"), but it was sent from {2}, which is not a government "
                        "address. Agencies do not announce payments, compensation or arrests by "
                        "email.", AgencyName(agency), *letter, from));
                break;
            }
        }
    }

    // ---- Reply-To pointing somewhere else ---------------------------------
    // A proven sender's replies may well go to its help desk's domain.
    if (!authenticated && !input.replyTo.empty() && !senderReg.empty()) {
        const std::string replyReg = RegistrableDomain(DomainOfAddress(input.replyTo));
        if (!replyReg.empty() && replyReg != senderReg) {
            Add(report, 15, "reply-to-mismatch",
                TrF("Replies would not go back to {0} but to {1}.", senderReg, replyReg));
        }
    }

    // ---- The display name's company has a domain of its own ----------------
    // "Luka Deveric | BUG Rohrreinigung <no-reply@danpetersonmusic.net>" whose
    // text says "write to fibu@bug-rohrreinigung.de": the company the name
    // gives has its own domain - the mail says so itself - yet the mail came
    // from an unrelated one, a hijacked mailbox or a throwaway domain. Not for
    // a free mailbox (someone writing from home about their firm), not for
    // "ACME via Stripe", and not when the sender's domain carries the
    // company's name. A proven sender domain only adds a hint: an invoicing
    // service sends in its customers' names from its own.
    std::string senderName = input.fromName;
    if (const std::size_t lt = senderName.find('<'); lt != std::string::npos)
        senderName = senderName.substr(0, lt);
    senderName = Trim(senderName);
    if (senderName.size() >= 2 && senderName.front() == '"' && senderName.back() == '"')
        senderName = Trim(senderName.substr(1, senderName.size() - 2));
    if (!senderReg.empty() && !IsPersonalMailboxDomain(senderDomain) && !verifiedBrand &&
        senderName.find('@') == std::string::npos && !ContainsPhrase(Lower(senderName), "via")) {
        const std::vector<std::string> nameWords = DisplayNameWords(senderName);
        std::vector<std::pair<std::string, std::string>> named;   // registrable domain, as shown
        for (const auto& link : links) {
            if (!link.host.empty()) named.emplace_back(RegistrableDomain(link.host), link.host);
            else if (Lower(link.href).compare(0, 7, "mailto:") == 0)
                named.emplace_back(RegistrableDomain(DomainOfAddress(link.href.substr(7))),
                                   Trim(link.href.substr(7)));
        }
        for (std::size_t at = bodyLower.find('@'); at != std::string::npos;
             at = bodyLower.find('@', at + 1)) {
            std::size_t a = 0, b = 0;
            if (!MailAddressAt(bodyLower, at, a, b)) continue;
            const std::string address = bodyLower.substr(a, b - a);
            named.emplace_back(RegistrableDomain(DomainOfAddress(address)), address);
        }
        const std::string senderLabel = senderReg.substr(0, senderReg.find('.'));
        for (const auto& [reg, shown] : named) {
            if (reg.empty() || reg == senderReg) continue;
            const std::string label = reg.substr(0, reg.find('.'));
            if (Contains(senderLabel, label) || Contains(label, senderLabel)) continue;
            if (!LabelIsDisplayName(label, nameWords)) continue;
            Add(report, authenticated ? 12 : 25, "sender-company-mismatch",
                TrF("The sender calls itself \"{0}\", whose own domain the message gives ({1}), "
                    "but it was sent from {2}, which has nothing to do with it - a stolen or "
                    "made-up mailbox writing in a company's name.", senderName, shown, senderDomain));
            break;
        }
    }

    // ---- Answers asked for at another address ------------------------------
    // "Please find my contact email address for us to proceed: (x@yahoo.com)"
    // - the advance-fee and romance letters move the conversation to a free
    // mailbox other than the one they were sent from (which the provider may
    // already have closed). An address of a company domain in a signature is
    // not this, and neither is the sender repeating their own.
    if (!verifiedBrand) {
        std::string from = Lower(input.fromAddr);
        if (const std::size_t lt = from.find('<'); lt != std::string::npos) {
            const std::size_t gt = from.find('>', lt);
            from = from.substr(lt + 1, gt == std::string::npos ? std::string::npos : gt - lt - 1);
        }
        from = Trim(from);
        static const std::vector<std::string> invitations = {
            "contact me", "contact email", "write me", "write to me", "reply to",
            "email me", "e-mail me", "my email", "my e-mail", "my private email",
            "my personal email", "reach me", "get back to me", "send your reply",
            "to proceed", "private email", "kontaktieren sie mich", "schreib mir",
            "meine e-mail",
        };
        const std::string* invitation = FirstWordPhraseIn(bodyLower, invitations);
        for (std::size_t at = bodyLower.find('@'); invitation && at != std::string::npos;
             at = bodyLower.find('@', at + 1)) {
            std::size_t a = 0, b = 0;
            if (!MailAddressAt(bodyLower, at, a, b)) continue;
            const std::string address = bodyLower.substr(a, b - a);
            if (address == from || !IsPersonalMailboxDomain(DomainOfAddress(address))) continue;
            Add(report, 15, "reply-elsewhere",
                from.empty()
                    ? TrF("The message asks for answers at another address ({0}), a free mailbox "
                          "that is not the one it was sent from.", address)
                    : TrF("The message asks for answers at another address ({0}), a free mailbox "
                          "that is not the one it was sent from ({1}).", address, from));
            break;
        }
    }

    // ---- Attachments that execute -----------------------------------------
    for (const auto& name : input.attachmentNames) {
        const std::string ext = ExtensionOf(name);
        const std::string stem = name.substr(0, name.size() - (ext.empty() ? 0 : ext.size() + 1));
        const std::string inner = ExtensionOf(stem);
        const bool looksLikeDocument =
            inner == "pdf" || inner == "doc" || inner == "docx" || inner == "xls" ||
            inner == "xlsx" || inner == "jpg" || inner == "png" || inner == "txt" ||
            inner == "zip" || inner == "rtf" || inner == "csv";

        // A program, script, installer, shortcut or disk image - the same
        // question UltraMail asks before it will open an attachment.
        if (UltraCanvas::FileAssociations::RunsCodeWhenOpened(name)) {
            // A program sent as a program is a reason to be careful; a program
            // dressed as an invoice is the attack itself, so only the disguise
            // is weighted as one. (A colleague really does send the odd .jar.)
            if (looksLikeDocument)
                Add(report, 55, "attachment-disguised-executable",
                    TrF("The attachment \"{0}\" is a program wearing a document's name: "
                        "everything before the final \".{1}\" is decoration.", name, ext));
            else
                Add(report, 40, "attachment-executable",
                    TrF("The attachment \"{0}\" is a program, not a document.", name));
            continue;
        }
        // "invoice.pdf.zip" is not executable by itself, but two extensions on
        // an attachment are still worth saying out loud.
        if (!inner.empty() && !ext.empty() && inner.size() <= 4 && looksLikeDocument) {
            Add(report, 25, "attachment-double-extension",
                TrF("The attachment \"{0}\" carries two extensions, which is how a program "
                    "is made to look like a document.", name));
        }
    }

    // ---- Web pages attached ------------------------------------------------
    // An .html "invoice" opens in the browser, outside the mail reader: the
    // fake sign-in page or the script it fetches is the attack. A web page
    // sent as an attachment is worth a second look; one sent as the invoice,
    // the reminder or the receipt a mail speaks of is how the fake invoice
    // works; and a page that loads a program, sends a form or moves the
    // browser on is the attack itself (an SVG picture can do the same).
    {
        std::string pageName;
        for (const auto& name : input.attachmentNames)
            if (IsWebPageName(name)) { pageName = name; break; }
        for (const auto& page : input.attachedPages)
            if (pageName.empty() && !IsPictureName(page.name) &&
                ExtensionOf(page.name) != "svg")
                pageName = page.name.empty() ? std::string("(no name)") : page.name;
        if (!pageName.empty()) {
            const std::string about = StraightQuotes(Lower(input.subject + "\n" + pageName) +
                                                     "\n" + bodyLower);
            const std::string* invoice = FirstWordPhraseIn(about, InvoicePhrases());
            if (!invoice) {
                // "Rg-2608144", "Inv_4471.html": an invoice's number as the file name.
                static const std::regex number(R"(\b(?:rg|re|inv|rech)[-_ .]?\d{4,})");
                std::smatch m;
                const std::string nameLower = Lower(pageName);
                if (std::regex_search(nameLower, m, number)) invoice = &pageName;
            }
            Add(report, invoice ? 40 : 25, "attachment-web-page",
                TrF("The attachment \"{0}\" is a web page: it opens in your browser, outside "
                    "the mail program, where it can show a fake sign-in form or load anything "
                    "from the internet.", pageName) +
                (invoice ? " " + TrF("The message presents it as an invoice or a payment demand "
                                     "(\"{0}\") - real invoices come as PDF documents, not as web "
                                     "pages.", invoice == &pageName ? pageName : *invoice)
                         : std::string()));
        }
        for (const auto& page : input.attachedPages) {
            const std::string behaviour = ActivePageBehaviour(page.content);
            if (behaviour.empty()) continue;
            Add(report, 50, "attachment-active-page",
                TrF("The attached page \"{0}\" {1}. A document has no reason to; a page that "
                    "does is built to steal what you type or to install something.",
                    page.name.empty() ? Tr("(no name)") : page.name, behaviour));
            break;
        }
    }

    // ---- Romance scams -----------------------------------------------------
    // A stranger's love letter (RomanceSignKinds): it needs both something
    // romantic (pet names, love, sex, a guilt trip) and something only a
    // stranger writes (an introduction, how they "found" you, a site to sign
    // up on, assurances of being real) - a partner's "my dear, here are the
    // photos, write back" has the first and not the second. Not a proven
    // brand's mail (a dating service writing about matches), not a newsletter
    // from a domain of its own, not a job application, and not a long mail,
    // which these never are.
    const bool freeMailbox = IsPersonalMailboxDomain(senderDomain);
    const std::string letter = StraightQuotes(Lower(input.subject) + "\n" + bodyLower);
    const std::string* cryptoTerm = FirstWordPhraseIn(letter, CryptoTerms());
    if (!verifiedBrand && !(report.bulk && !freeMailbox) && letter.size() < 60000 &&
        !FirstWordPhraseIn(letter, JobApplicationPhrases())) {
        enum Kind { kPetNames, kLove, kSex, kIntro, kContact, kSite, kPressure,
                    kAcquaintance, kSincerity, kPhotos, kReply, kMoney, kStory };
        const auto& kinds = RomanceSignKinds();
        std::vector<std::string> found(kinds.size());
        for (std::size_t k = 0; k < kinds.size(); ++k)
            if (const std::string* p = FirstWordPhraseIn(letter, kinds[k].phrases))
                found[k] = *p;
        if (found[kIntro].empty()) {
            // "I'm 31 years old", "ich bin 30 Jahre", "I live in Russia".
            // "I'm single", "Im lawyer", "I am a nurse".
            static const std::regex age(
                R"(\b(?:i am|i'm|im|ich bin)\s+(?:a\s+)?\d{2}\s?(?:years?|yrs|jahre)\b)");
            static const std::regex status(
                R"(\b(?:i am|i'm|im)\s+(?:an?\s+)?(?:single|divorced|nurse|doctor|lawyer|)"
                R"(engineer|teacher|soldier|surgeon|widow|widower|businessman|businesswoman)\b)");
            std::smatch m;
            if (std::regex_search(letter, m, age) || std::regex_search(letter, m, status))
                found[kIntro] = m.str();
            for (const std::string& country : RomanceHomeCountries()) {
                if (!found[kIntro].empty()) break;
                for (const char* lead : { "i live in ", "i am from ", "i'm from ", "living in ",
                                          "ich lebe in ", "ich komme aus " })
                    if (ContainsPhrase(letter, lead + country)) {
                        found[kIntro] = lead + country;
                        break;
                    }
            }
        }
        if (found[kPressure].empty()) {
            // A screen name speaking of herself: "don't upset Shui98 or make her bored".
            static const std::regex screenName(
                R"((?:^|\s)([a-z]{3,}_?\d{2,4})(?=[\s,.!?]|$)[^.!?\n]{0,30}?\b(?:her|she)\b)");
            std::smatch m;
            if (std::regex_search(letter, m, screenName)) found[kPressure] = Trim(m.str());
        }
        if (found[kMoney].empty() && cryptoTerm) found[kMoney] = *cryptoTerm;

        const bool romantic = !found[kPetNames].empty() || !found[kLove].empty() ||
                              !found[kSex].empty() || !found[kPressure].empty();
        const bool stranger = !found[kIntro].empty() || !found[kContact].empty() ||
                              !found[kSite].empty() || !found[kPressure].empty() ||
                              !found[kSincerity].empty();

        // The photo these letters nearly always carry.
        std::vector<std::string> photos;
        for (const auto& name : input.attachmentNames)
            if (IsPictureName(name)) photos.push_back(name);
        for (const auto& name : input.pictureNames) photos.push_back(name);

        int signs = (photos.empty() ? 0 : 1) + (freeMailbox ? 1 : 0);
        for (const auto& f : found) if (!f.empty()) ++signs;
        if (romantic && stranger && signs >= 3) {
            std::vector<std::string> parts;
            for (std::size_t k = 0; k < kinds.size(); ++k)
                if (!found[k].empty())
                    parts.push_back(QuotedAside(RomanceSignName(kinds[k].what), found[k]));
            std::string why = TrF("The message reads like a romance scam: {0}", JoinList(parts));
            if (!photos.empty()) {
                const std::string attached =
                    TrN(", with a photo attached", ", with {n} photos attached",
                        static_cast<long long>(photos.size()));
                why += photos.front().empty() ? attached : QuotedAside(attached, photos.front());
            }
            if (freeMailbox) why += TrF(", sent from a free mailbox ({0})", senderDomain);
            why = ThenSentence(why, Tr("Romance scammers write to strangers with a made-up profile and "
                             "someone else's photos, and once they are trusted they ask for money "
                             "- a ticket, a visa, the rent, a laptop, crypto."));
            Add(report, signs >= 5 ? 50 : signs == 4 ? 35 : 22, "romance-scam", why);
        }
    }

    // ---- Cryptocurrency ----------------------------------------------------
    // Any mail about crypto gets a word of caution: a payment cannot be called
    // back. Three patterns are scams outright - asking for a wallet's recovery
    // phrase, an address to pay into (blackmail, fake invoices), and profit
    // promised on an "investment". A proven exchange writing about its own
    // service is spared the last two (a deposit address, "your balance").
    if (cryptoTerm) {
        Add(report, verifiedBrand ? 0 : 10, "crypto-content",
            TrF("The message is about cryptocurrency (\"{0}\"). A crypto payment cannot be "
                "called back: whoever receives it keeps it.", *cryptoTerm));
        const std::string secret = WalletSecretRequest(letter);
        if (!secret.empty()) {
            Add(report, 50, "crypto-wallet-secret",
                TrF("The message asks for a crypto wallet's {0}. No genuine wallet, exchange or "
                    "help desk ever asks for it: whoever has it owns the wallet and everything in "
                    "it.", WalletSecretName(secret)));
        }
        if (!verifiedBrand) {
            const std::string address =
                CryptoWalletAddress(input.bodyIsHtml ? UltraCanvas::HTML::ExtractPlainText(input.body)
                                                 : input.body);
            if (!address.empty()) {
                Add(report, 40, "crypto-payment-demand",
                    TrF("The message gives a crypto wallet address to pay into ({0}). Blackmail "
                        "(\"I recorded you through your camera\") and fake invoices ask for payment "
                        "this way, because it cannot be traced or reversed.", address));
            }
            std::string lure;
            if (const std::string* p = FirstWordPhraseIn(letter, CryptoProfitPhrases())) {
                lure = *p;
            } else {
                static const std::regex percent(
                    R"(\d+(?:[.,]\d+)?\s?%\s?(?:daily|per day|a day|weekly|per week|a week|monthly|per month|a month|returns?|roi|profit))");
                std::smatch m;
                if (std::regex_search(letter, m, percent)) lure = m.str();
            }
            if (!lure.empty()) {
                Add(report, 35, "crypto-investment-lure",
                    TrF("The message pairs cryptocurrency with a promise of profit (\"{0}\"). No "
                        "genuine investment guarantees a return; the \"platforms\" strangers "
                        "recommend show made-up gains and keep what is paid in.", lure));
            }
        }
    }

    // ---- The reader's own lists ----------------------------------------------
    // A blocked sender's mail is marked as spam: the reader said so. (Their
    // mail stays where it is - UltraMail labels, it does not move.)
    if (!input.senderBlockedBy.empty()) {
        Add(report, 30, "blocked-sender",
            input.senderBlockedBy.front() == '@'
                ? TrF("You blocked everything from {0}, so its mail is marked as spam.",
                      input.senderBlockedBy.substr(1))
                : TrF("You blocked {0}, so their mail is marked as spam.", input.senderBlockedBy));
    }

    // Settings > Spam/scam warnings: a kind switched off is not reported; and
    // for a sender the reader trusts, only what catches a lie or a forgery.
    for (auto it = report.findings.begin(); it != report.findings.end();) {
        if (FindingEnabled(input.options, it->code) &&
            (!input.senderTrusted || FindingKeptForTrustedSender(it->code))) {
            ++it;
            continue;
        }
        report.score -= it->score;
        it = report.findings.erase(it);
    }

    if (report.score < 0) report.score = 0;
    if (report.score >= kScamScore)            report.level = ThreatLevel::Scam;
    else if (report.score >= kSuspiciousScore) report.level = ThreatLevel::Suspicious;
    else if (report.bulk)                      report.level = ThreatLevel::Advertisement;
    else                                       report.level = ThreatLevel::Clean;
    return report;
}

namespace {

// The scan's view of a raw RFC 5322 message; false when it does not parse.
bool BuildScanInput(const std::string& rawMessage, ScanInput& in) {
    if (rawMessage.empty()) return false;
    UltraNetMimeMessage msg;
    if (!UltraNet_MimeParse(rawMessage, msg)) return false;

    in.subject         = msg.subject;
    in.fromName        = msg.from;
    in.fromAddr        = msg.from;
    in.replyTo         = Header(msg.root.headers, "Reply-To");
    in.listUnsubscribe = Header(msg.root.headers, "List-Unsubscribe");
    in.precedence      = Header(msg.root.headers, "Precedence");
    in.autoSubmitted   = Header(msg.root.headers, "Auto-Submitted");
    in.inReplyTo       = Header(msg.root.headers, "In-Reply-To");
    in.references      = Header(msg.root.headers, "References");
    in.listId          = Header(msg.root.headers, "List-Id");
    in.spamFlag        = Header(msg.root.headers, "X-Spam-Flag");
    in.spamStatus      = Header(msg.root.headers, "X-Spam-Status");
    // The topmost: the parsed headers keep the last of a repeated header,
    // and the bottom-most Authentication-Results may be anyone's.
    in.authResults     = TopHeaderValue(rawMessage, "Authentication-Results");
    in.options         = GetThreatScanOptions();
    {
        const SenderLists lists = GetSenderLists();
        in.senderTrusted   = lists.Trusts(msg.from);
        in.senderBlockedBy = lists.BlockedBy(msg.from);
    }

    std::string body;
    bool isHtml = false;
    if (UltraNet_MimeGetDisplayBody(msg, body, isHtml)) {
        in.body       = std::move(body);
        in.bodyIsHtml = isHtml;
    }

    // The attachments, and the body's own pictures (cid:) - with the image
    // attachments a picture's file name does not show.
    std::vector<UltraNetMimeAttachmentView> atts;
    UltraNet_MimeCollectAttachments(msg, atts, /*includeInline=*/true);
    for (const auto& a : atts) {
        const std::string type = Lower(a.mediaType);
        const bool image = type.rfind("image/", 0) == 0;
        if (!a.isInline) in.attachmentNames.push_back(a.filename);
        if (image && (a.isInline || !IsPictureName(a.filename)))
            in.pictureNames.push_back(a.filename);
        // A web page, by name or by type, and an SVG picture (which can carry
        // a script as well): what it would do once opened is read, up to a
        // size no genuine page in a mail reaches.
        const bool page = IsWebPageName(a.filename) || ExtensionOf(a.filename) == "svg" ||
                          type == "text/html" || type == "application/xhtml+xml" ||
                          type == "image/svg+xml";
        constexpr std::size_t kMaxPageBytes = 4 * 1024 * 1024;
        if (page && !a.isInline && a.data.size() <= kMaxPageBytes)
            in.attachedPages.push_back({ a.filename, std::string(a.data.begin(), a.data.end()) });
    }
    return true;
}

} // namespace

// ---------------------------------------------------------------------------
// Mail authentication
// ---------------------------------------------------------------------------
std::string TopHeaderValue(const std::string& raw, const std::string& name) {
    const std::string want = Lower(name) + ":";
    std::size_t pos = 0;
    while (pos < raw.size()) {
        std::size_t end = raw.find('\n', pos);
        if (end == std::string::npos) end = raw.size();
        std::string line = raw.substr(pos, end - pos);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) break;   // the end of the header block
        if (Lower(line.substr(0, want.size())) == want) {
            std::string value = line.substr(want.size());
            // Folded: the lines that follow and begin with white space.
            for (std::size_t next = end + 1; next < raw.size();) {
                if (raw[next] != ' ' && raw[next] != '\t') break;
                std::size_t stop = raw.find('\n', next);
                if (stop == std::string::npos) stop = raw.size();
                std::string more = raw.substr(next, stop - next);
                if (!more.empty() && more.back() == '\r') more.pop_back();
                value += " " + Trim(more);
                next = stop + 1;
            }
            return Trim(value);
        }
        pos = end + 1;
    }
    return "";
}

namespace {

// `s` split at `sep` outside double quotes.
std::vector<std::string> SplitOutsideQuotes(const std::string& s, char sep) {
    std::vector<std::string> parts;
    std::string current;
    bool quoted = false;
    for (std::size_t i = 0; i < s.size(); ++i) {
        const char c = s[i];
        if (quoted && c == '\\' && i + 1 < s.size()) { current += c; current += s[++i]; continue; }
        if (c == '"') quoted = !quoted;
        if (!quoted && (sep == ' ' ? std::isspace(static_cast<unsigned char>(c)) != 0 : c == sep)) {
            if (!Trim(current).empty()) parts.push_back(Trim(current));
            current.clear();
            continue;
        }
        current += c;
    }
    if (!Trim(current).empty()) parts.push_back(Trim(current));
    return parts;
}

std::string Unquote(const std::string& s) {
    if (s.size() < 2 || s.front() != '"' || s.back() != '"') return s;
    std::string out;
    for (std::size_t i = 1; i + 1 < s.size(); ++i) {
        if (s[i] == '\\' && i + 2 < s.size()) ++i;
        out += s[i];
    }
    return out;
}

} // namespace

AuthResults ParseAuthenticationResults(const std::string& value) {
    AuthResults out;
    // Comments out - "(p=REJECT sp=REJECT dis=NONE)", "(google.com: domain
    // of ... designates ...)" - nested ones too; quoted strings kept.
    std::string clean;
    int depth = 0;
    bool quoted = false;
    for (std::size_t i = 0; i < value.size(); ++i) {
        const char c = value[i];
        if (depth > 0) {
            if (c == '\\') ++i;
            else if (c == '(') ++depth;
            else if (c == ')') --depth;
            continue;
        }
        if (quoted) {
            clean += c;
            if (c == '\\' && i + 1 < value.size()) clean += value[++i];
            else if (c == '"') quoted = false;
            continue;
        }
        if (c == '(') { ++depth; clean += ' '; continue; }
        if (c == '"') quoted = true;
        clean += c;
    }

    // The authserv-id, then one result per ';'.
    const std::vector<std::string> parts = SplitOutsideQuotes(clean, ';');
    if (parts.empty()) return out;
    const std::vector<std::string> head = SplitOutsideQuotes(parts[0], ' ');
    if (!head.empty()) out.authservId = Lower(head[0]);
    for (std::size_t p = 1; p < parts.size(); ++p) {
        const std::vector<std::string> tokens = SplitOutsideQuotes(parts[p], ' ');
        if (tokens.empty()) continue;
        const std::size_t eq = tokens[0].find('=');
        if (eq == std::string::npos) continue;   // "none": nothing was checked
        std::string method = Lower(Trim(tokens[0].substr(0, eq)));
        method = method.substr(0, method.find('/'));   // "dkim/1" -> "dkim"
        const std::string result = Lower(Trim(tokens[0].substr(eq + 1)));
        std::map<std::string, std::string> props;
        for (std::size_t t = 1; t < tokens.size(); ++t) {
            const std::size_t at = tokens[t].find('=');
            if (at == std::string::npos) continue;
            props.emplace(Lower(tokens[t].substr(0, at)), Unquote(tokens[t].substr(at + 1)));
        }
        auto prop = [&props](const char* key) {
            const auto it = props.find(key);
            return it == props.end() ? std::string() : Lower(Trim(it->second));
        };
        auto domainOf = [](const std::string& s) {
            const std::size_t at = s.rfind('@');
            return at == std::string::npos ? s : s.substr(at + 1);
        };
        if (method == "dmarc" && out.dmarc.empty()) {
            out.dmarc     = result;
            out.dmarcFrom = domainOf(prop("header.from"));
        } else if (method == "spf" && out.spf.empty()) {
            out.spf       = result;
            out.spfDomain = domainOf(prop("smtp.mailfrom"));
        } else if (method == "dkim") {
            std::string signer = prop("header.d");
            if (signer.empty()) signer = domainOf(prop("header.i"));
            out.dkim.emplace_back(result, signer);
        }
    }
    return out;
}

std::string VerifiedSenderDomain(const AuthResults& auth, const std::string& fromDomain,
                                 std::string* method) {
    const std::string from = Lower(Trim(fromDomain));
    const std::string fromReg = RegistrableDomain(from);
    if (fromReg.empty() || auth.dmarc == "fail") return "";
    const bool dmarc = auth.dmarc == "pass" &&
                       (auth.dmarcFrom.empty() || RegistrableDomain(auth.dmarcFrom) == fromReg);
    bool dkim = false;
    for (const auto& sig : auth.dkim)
        if (sig.first == "pass" && !sig.second.empty() && RegistrableDomain(sig.second) == fromReg)
            dkim = true;
    if (!dmarc && !dkim) return "";
    if (method) *method = dkim && dmarc ? "DKIM signature and DMARC" : dkim ? "DKIM signature" : "DMARC";
    return from;
}

// `method` is kept with the message (the store's verdict), so it stays in
// English there; this puts it into the reader's language where it is shown.
std::string VerifiedByName(const std::string& method) {
    if (method == "DKIM signature and DMARC") return Tr("DKIM signature and DMARC");
    if (method == "DKIM signature")           return Tr("DKIM signature");
    return method;
}

namespace {

std::string StateWord(const std::string& result) {
    if (result == "pass") return Tr("passed");
    if (result == "fail") return Tr("failed");
    if (result == "softfail") return Tr("soft fail (not authorised, but the domain does not insist)");
    if (result == "neutral") return Tr("neutral (the domain makes no statement)");
    if (result == "none") return Tr("none (the domain publishes no record)");
    if (result == "temperror") return Tr("temporary error (the check could not be completed)");
    if (result == "permerror") return Tr("error (the domain's record is broken)");
    if (result == "policy") return Tr("not accepted by the receiving server's policy");
    return result;
}

AuthCheckState StateOf(const std::string& result) {
    if (result == "pass") return AuthCheckState::Passed;
    if (result == "fail") return AuthCheckState::Failed;
    return AuthCheckState::Neutral;
}

// The first line of a check's tooltip: "DKIM: passed".
std::string CheckVerdict(const std::string& check, const std::string& verdict) {
    return TrF("{0}: {1}", check, verdict);
}

} // namespace

// Every sentence of a tooltip is one catalogue entry with the domain in it,
// so a language can put the domain where its grammar wants it.
std::vector<AuthCheck> DescribeAuthentication(const AuthResults& auth,
                                              const std::string& fromDomain) {
    std::vector<AuthCheck> checks;
    const std::string from    = Lower(Trim(fromDomain));
    const std::string fromReg = RegistrableDomain(from);
    const std::string fromName = from.empty() ? Tr("the sender's domain") : from;
    const std::string checkedBy = auth.authservId.empty()
        ? Tr("Checked by the receiving server when the message arrived.")
        : TrF("Checked by {0} when the message arrived.", auth.authservId);

    if (!auth.dmarc.empty()) {
        AuthCheck c;
        c.label = "DMARC";
        c.state = StateOf(auth.dmarc);
        const std::string domain = auth.dmarcFrom.empty() ? fromName : auth.dmarcFrom;
        c.tooltip = CheckVerdict("DMARC", StateWord(auth.dmarc)) + "\n";
        if (auth.dmarc == "pass")
            c.tooltip += TrF("The message meets {0}'s own rules for mail with its From address: "
                             "a DKIM signature or SPF check of {0} passed. The From address is "
                             "genuine - the strongest of the three checks.", domain);
        else if (auth.dmarc == "fail")
            c.tooltip += TrF("The message does not meet {0}'s own rules for mail with its From "
                             "address: neither a signature nor the delivering server belongs to "
                             "{0}. The From address is likely forged.", domain);
        else
            c.tooltip += TrF("No verdict on whether {0} sent this message.", domain);
        c.tooltip += "\n" + checkedBy;
        checks.push_back(c);
    }

    if (!auth.dkim.empty()) {
        AuthCheck c;
        c.label = "DKIM";
        bool ownPass = false, anyPass = false, anyFail = false;
        for (const auto& sig : auth.dkim) {
            const bool own = !sig.second.empty() && RegistrableDomain(sig.second) == fromReg;
            if (sig.first == "pass") { anyPass = true; ownPass = ownPass || own; }
            if (sig.first == "fail") anyFail = true;
        }
        c.state = anyPass ? AuthCheckState::Passed
                : anyFail ? AuthCheckState::Failed : AuthCheckState::Neutral;
        c.tooltip = CheckVerdict("DKIM", anyPass ? Tr("passed") : anyFail ? Tr("failed")
                                                                          : Tr("no verdict"));
        for (const auto& sig : auth.dkim) {
            const std::string signer = sig.second.empty() ? Tr("an unnamed domain") : sig.second;
            const bool own = !sig.second.empty() && RegistrableDomain(sig.second) == fromReg;
            const std::string state = StateWord(sig.first);
            c.tooltip += "\n";
            if (sig.first == "pass")
                c.tooltip += own
                    ? TrF("- Signature of {0}: {1} - the message comes from {0} and was not "
                          "changed on the way.", signer, state)
                    : TrF("- Signature of {0}: {1} - {0} (a mail service) sent it; that says "
                          "nothing about the From address.", signer, state);
            else if (sig.first == "fail")
                c.tooltip += TrF("- Signature of {0}: {1} - the message was changed on the way, "
                                 "or the signature is forged.", signer, state);
            else
                c.tooltip += TrF("- Signature of {0}: {1}", signer, state);
        }
        if (anyPass && !ownPass)
            c.tooltip += "\n" + TrF("No signature is {0}'s own.", fromName);
        c.tooltip += "\n" + checkedBy;
        checks.push_back(c);
    }

    if (!auth.spf.empty()) {
        AuthCheck c;
        c.label = "SPF";
        c.state = StateOf(auth.spf);
        const std::string domain = auth.spfDomain.empty() ? Tr("the envelope sender's domain")
                                                          : auth.spfDomain;
        c.tooltip = CheckVerdict("SPF", StateWord(auth.spf)) + "\n";
        if (auth.spf == "pass")
            c.tooltip += TrF("The server that delivered the message is one {0} allows to send "
                             "its mail.", domain);
        else if (auth.spf == "fail")
            c.tooltip += TrF("The server that delivered the message is not one {0} allows to "
                             "send its mail. Forwarded mail fails this check too.", domain);
        else
            c.tooltip += TrF("No clear answer whether {0} allows the server that delivered the "
                             "message.", domain);
        if (!auth.spfDomain.empty() && RegistrableDomain(auth.spfDomain) != fromReg)
            c.tooltip += "\n" + TrF("({0} is the envelope sender, often a mail service - not "
                                    "necessarily the From address.)", auth.spfDomain);
        c.tooltip += "\n" + checkedBy;
        checks.push_back(c);
    }

    if (checks.empty()) {
        AuthCheck c;
        c.label = Tr("Not checked");
        c.state = AuthCheckState::Neutral;
        c.tooltip = TrF("The receiving server recorded no sender checks (DKIM, SPF, DMARC) for "
                        "this message, so whether {0} really sent it cannot be told from here. "
                        "Not a warning: many mail servers do not record them.", fromName);
        checks.push_back(c);
    }
    return checks;
}

std::string MessageSignatureKind(const std::string& rawMessage) {
    const std::string type = Lower(TopHeaderValue(rawMessage, "Content-Type"));
    if (Contains(type, "multipart/signed")) {
        if (Contains(type, "pkcs7-signature")) return "S/MIME";
        if (Contains(type, "pgp-signature"))   return "OpenPGP";
    }
    if (Contains(type, "application/pkcs7-mime") || Contains(type, "application/x-pkcs7-mime"))
        if (Contains(type, "signed-data")) return "S/MIME";
    return "";
}

std::vector<AuthCheck> DescribeMessageAuthentication(const std::string& rawMessage) {
    const std::string from = DomainOfAddress(TopHeaderValue(rawMessage, "From"));
    std::vector<AuthCheck> checks = DescribeAuthentication(
        ParseAuthenticationResults(TopHeaderValue(rawMessage, "Authentication-Results")), from);
    const std::string kind = MessageSignatureKind(rawMessage);
    if (!kind.empty()) {
        AuthCheck c;
        c.label = kind;
        c.state = AuthCheckState::Neutral;
        c.tooltip =
            (kind == "S/MIME"
                 ? Tr("S/MIME: the author signed this message with a personal certificate.")
                 : Tr("OpenPGP: the author signed this message with an OpenPGP key.")) +
            "\n" +
            Tr("This is what the headers say, not yet a check: until the signature is checked "
               "against the message (the reading pane does that when it opens it), it says "
               "nothing on its own - anyone can attach one.");
        checks.push_back(c);
    }
    return checks;
}

ThreatReport ScanRawMessage(const std::string& rawMessage) {
    ScanInput in;
    if (!BuildScanInput(rawMessage, in)) return ThreatReport{};
    return ScanMessage(in);
}

DomainMismatch FindDomainMismatch(const ScanInput& input) {
    DomainMismatch out;
    const std::string senderDomain = DomainOfAddress(
        input.fromAddr.empty() ? input.fromName : input.fromAddr);
    const std::string senderReg = RegistrableDomain(senderDomain);
    if (senderReg.empty()) return out;
    // A proven sender's links to its own organisation under another suffix
    // (paypal.de -> paypal.com) are its own, not a button leading away.
    const bool authenticated =
        !VerifiedSenderDomain(ParseAuthenticationResults(input.authResults), senderDomain).empty();

    const MessageLink* button   = nullptr;   // off-domain, with text
    const MessageLink* footer   = nullptr;   // off-domain "unsubscribe" link
    const MessageLink* bareLink = nullptr;   // off-domain, no text
    const auto links = ExtractLinks(input.body, input.bodyIsHtml);   // outlives the picks
    for (const auto& link : links) {
        if (link.host.empty()) continue;
        const std::string linkReg = RegistrableDomain(link.host);
        if (linkReg.empty() || SameOrganisation(senderReg, linkReg, authenticated) ||
            linkReg == senderReg) continue;
        const std::string text = Trim(link.text);
        if (text.empty()) {
            if (!bareLink) bareLink = &link;
        } else if (Contains(Lower(text), "unsubscribe")) {
            if (!footer) footer = &link;
        } else if (!button) {
            button = &link;
        }
    }
    if (!button) button = footer;
    const MessageLink* pick = button ? button : bareLink;
    if (!pick) return out;

    out.found        = true;
    out.senderDomain = senderDomain;
    out.linkDomain   = pick->host;
    out.linkText     = Trim(pick->text);
    out.isButton     = button != nullptr;
    return out;
}

DomainMismatch FindDomainMismatchInRaw(const std::string& rawMessage) {
    ScanInput in;
    if (!BuildScanInput(rawMessage, in)) return DomainMismatch{};
    return FindDomainMismatch(in);
}

} // namespace UltraMail
