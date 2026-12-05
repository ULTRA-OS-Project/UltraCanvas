// Apps/UltraStoreAdmin/core/Affiliates.cpp
// The affiliate scheme (Affiliates.h).
// Version: 0.4.0 - SyncSales removed with the payment service it read (2026-12-04)
// Version: 0.3.3 - DecimalCents / DecimalFromCents
// Version: 0.3.2 - SyncSales records a subscription's renewals under their own reference
// Version: 0.3.1 - the join and retired pages in the shared frame too
// Version: 0.3.0 - the landing page in the shared frame with the mark
// Version: 0.2.0 - RecordSale with a reference; SyncSales
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "Affiliates.h"

#include "PageFrame.h"

#include "Plugins/QRCode/UltraCanvasQRCode.h"
#include "UltraCanvasPathUtf8.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>

using UltraStore::ErrorCode;

namespace UltraStoreAdmin {

namespace {

// Hundredths of a decimal string; false when it is not one.
bool Cents(const std::string& decimal, int64_t& out) {
    int64_t whole = 0, frac = 0;
    int fracDigits = 0;
    bool point = false, any = false;
    for (char c : decimal) {
        if (c == '.') { if (point) return false; point = true; continue; }
        if (c < '0' || c > '9') return false;
        any = true;
        if (!point) whole = whole * 10 + (c - '0');
        else if (fracDigits < 2) { frac = frac * 10 + (c - '0'); ++fracDigits; }
    }
    if (!any) return false;
    if (fracDigits == 1) frac *= 10;
    out = whole * 100 + frac;
    return true;
}

std::string FromCents(int64_t cents) {
    char buffer[40];
    std::snprintf(buffer, sizeof(buffer), "%lld.%02lld", static_cast<long long>(cents / 100), static_cast<long long>(cents % 100));   // locale-ok: a decimal point, as the catalog writes prices
    return buffer;
}

std::string TrimSlash(std::string s) {
    while (!s.empty() && s.back() == '/') s.pop_back();
    return s;
}

std::string Escape(const std::string& text) {
    std::string out;
    for (char c : text) {
        switch (c) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&quot;"; break;
            default: out += c;
        }
    }
    return out;
}

void Add(std::vector<std::pair<std::string, std::string>>& totals, const std::string& currency, const std::string& amount) {
    for (auto& [cur, sum] : totals) if (cur == currency) { sum = AddDecimals(sum, amount); return; }
    totals.emplace_back(currency, AddDecimals("0", amount));
}

} // namespace

bool DecimalCents(const std::string& decimal, int64_t& cents) { return Cents(decimal, cents); }
std::string DecimalFromCents(int64_t cents) { return FromCents(cents); }

std::string AddDecimals(const std::string& a, const std::string& b) {
    int64_t x = 0, y = 0;
    if (!Cents(a, x)) x = 0;
    if (!Cents(b, y)) y = 0;
    return FromCents(x + y);
}

std::string PercentOf(const std::string& amount, int percent) {
    int64_t cents = 0;
    if (!Cents(amount, cents) || percent <= 0) return "0.00";
    return FromCents((cents * percent + 50) / 100);
}

Result<Credits> CreditsFor(const AdminDatabase& db, const std::string& code, const std::string& amount) {
    using R = Result<Credits>;
    Credits out;
    if (UltraStore::NormalizeCode(code).empty()) return R::Succeed(out);
    const auto record = db.GetCode(code);
    if (!record) return record.error.code == ErrorCode::NotFound ? R::Succeed(out) : R::Failure(record.error.code, record.error.message, record.error.detail);
    const CodeRecord& c = record.Value();
    if (!c.enabled || c.code.kind != UltraStore::CodeKind::Affiliate || c.code.affiliate.empty()) return R::Succeed(out);
    const auto affiliate = db.GetAffiliate(c.code.affiliate);
    if (!affiliate) return R::Succeed(out);
    const Affiliate& a = affiliate.Value();
    if (!a.enabled) return R::Succeed(out);
    out.affiliate = a.id;
    out.affiliateCredit = PercentOf(amount, a.sharePercent);
    // One level up and no further: the recruiter's recruiter earns nothing.
    if (!a.recruitedBy.empty()) {
        if (const auto recruiter = db.GetAffiliate(a.recruitedBy); recruiter && recruiter.Value().enabled) {
            out.recruiter = recruiter.Value().id;
            out.recruiterCredit = PercentOf(amount, recruiter.Value().recruitSharePercent);
        }
    }
    return R::Succeed(out);
}

Result<SaleRecord> RecordSale(AdminDatabase& db, const std::string& code, const std::string& app,
                              const std::string& amount, const std::string& currency, const std::string& at, const std::string& reference) {
    using R = Result<SaleRecord>;
    int64_t cents = 0;
    if (!Cents(amount, cents)) return R::Failure(ErrorCode::InvalidArgument, "The amount is a decimal such as 29.90", amount);
    if (currency.size() != 3) return R::Failure(ErrorCode::InvalidArgument, "The currency is a 3-letter code", currency);
    const auto credits = CreditsFor(db, code, FromCents(cents));
    if (!credits) return R::Failure(credits.error.code, credits.error.message, credits.error.detail);
    SaleRecord sale;
    sale.at = at;
    sale.code = UltraStore::NormalizeCode(code);
    sale.app = app;
    sale.amount = FromCents(cents);
    sale.currency = currency;
    sale.affiliate = credits.Value().affiliate;
    sale.recruiter = credits.Value().recruiter;
    sale.affiliateCredit = credits.Value().affiliateCredit;
    sale.recruiterCredit = credits.Value().recruiterCredit;
    sale.reference = reference;
    return db.AddSale(sale);
}

Result<std::vector<AffiliateTotals>> AffiliateReport(const AdminDatabase& db) {
    using R = Result<std::vector<AffiliateTotals>>;
    const auto affiliates = db.Affiliates();
    if (!affiliates) return R::Failure(affiliates.error.code, affiliates.error.message, affiliates.error.detail);
    const auto sales = db.Sales();
    if (!sales) return R::Failure(sales.error.code, sales.error.message, sales.error.detail);
    std::vector<AffiliateTotals> out;
    for (const Affiliate& a : affiliates.Value()) {
        AffiliateTotals t;
        t.affiliate = a;
        for (const SaleRecord& s : sales.Value()) {
            if (s.affiliate == a.id) { ++t.ownSales; Add(t.ownCredit, s.currency, s.affiliateCredit); }
            if (s.recruiter == a.id) { ++t.recruitSales; Add(t.recruitCredit, s.currency, s.recruiterCredit); }
        }
        out.push_back(std::move(t));
    }
    return R::Succeed(std::move(out));
}

std::string CodeLink(const std::string& catalogBase, const std::string& code) {
    return TrimSlash(catalogBase) + "/go/" + UltraStore::NormalizeCode(code);
}

std::string JoinLink(const std::string& catalogBase, const std::string& affiliateId) {
    return TrimSlash(catalogBase) + "/join/" + affiliateId;
}

std::string StoreLink(const std::string& code) {
    return "ultrastore://code/" + UltraStore::NormalizeCode(code);
}

Result<void> WriteQrCodeSvg(const std::string& text, const std::string& fileUtf8) {
    const UltraCanvas::QRCodeData data = UltraCanvas::QRCodeUtils::GenerateQRCode(text, UltraCanvas::QRErrorCorrection::Medium);
    if (!data.valid) return Result<void>::Failure(ErrorCode::Internal, "The QR code could not be made", data.errorMessage);
    // Drawn here rather than through the plug-in's exporter, so the file
    // is the same on every platform: one path of all the dark modules, a
    // four-module quiet zone, 10 px a module.
    const int quiet = 4, module = 10;
    const int side = (data.size + 2 * quiet) * module;
    std::string svg = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" + std::to_string(side) + "\" height=\"" + std::to_string(side) +
                      "\" viewBox=\"0 0 " + std::to_string(side) + " " + std::to_string(side) + "\" shape-rendering=\"crispEdges\">\n"
                      "<rect width=\"100%\" height=\"100%\" fill=\"#ffffff\"/>\n<path fill=\"#000000\" d=\"";
    for (int y = 0; y < data.size; ++y) {
        for (int x = 0; x < data.size; ++x) {
            if (!data.IsDark(x, y)) continue;
            svg += "M" + std::to_string((x + quiet) * module) + " " + std::to_string((y + quiet) * module) + "h" + std::to_string(module) +
                   "v" + std::to_string(module) + "h-" + std::to_string(module) + "z";
        }
    }
    svg += "\"/>\n</svg>\n";
    std::ofstream out(UltraCanvas::PathFromUtf8(fileUtf8), std::ios::binary | std::ios::trunc);
    if (!out) return Result<void>::Failure(ErrorCode::IoError, "Cannot write " + fileUtf8);
    out << svg;
    return out ? Result<void>::Succeed() : Result<void>::Failure(ErrorCode::IoError, "Cannot write " + fileUtf8);
}

std::string CodeLandingPage(const UltraStore::PromoCode& code, const std::vector<UltraStore::Component>& apps, const std::string& catalogBase) {
    std::string what;
    if (code.discountPercent > 0) what = std::to_string(code.discountPercent) + "% off";
    else if (!code.discountAmount.empty()) what = code.discountAmount + (code.currency.empty() ? "" : " " + code.currency) + " off";
    std::string names;
    for (const UltraStore::Component& app : apps) {
        if (!code.AppliesTo(app.id)) continue;
        names += "<li>" + Escape(app.name) + "</li>";
    }
    const std::string store = StoreLink(code.code);
    std::string body = "<p><code>" + Escape(code.code) + "</code></p>\n";
    if (!what.empty()) body += "<p>" + Escape(what) + (names.empty() ? " on every app." : " on:</p>\n<ul>" + names + "</ul>\n<p>");
    else if (!names.empty()) body += "<p>A partner code for:</p>\n<ul>" + names + "</ul>\n<p>";
    else body += "<p>A partner code.";
    if (!code.validUntil.empty()) body += " Valid until " + Escape(code.validUntil) + ".";
    body += "</p>\n<p><a class=\"button\" href=\"" + Escape(store) + "\">Open in UltraStore</a></p>\n"
            "<p class=\"muted\">On a computer with UltraStore, the button opens the store with the code. Otherwise enter the code on the store's Discover page: "
            "the prices show what it takes off for 30 days, and the partner is credited when you buy.</p>\n";
    // The page sits in go/<CODE>/; publish puts the mark in media/ beside go/.
    return FramePage("Code " + code.code, "Your UltraStore code", body, "../../media/",
                     "UltraStore, the ULTRA OS app store. " + Escape(TrimSlash(catalogBase)));
}

namespace {

// The join and retired pages sit in join/<affiliate>/ and go/<CODE>/,
// two levels under the publish folder, like the landing page.
std::string FramedPage(const std::string& title, const std::string& body, const std::string& catalogBase) {
    return FramePage(title, title, body, "../../media/", "UltraStore, the ULTRA OS app store. " + Escape(TrimSlash(catalogBase)));
}

} // namespace

std::string JoinPage(const Affiliate& recruiter, const std::string& storeContact, const std::string& catalogBase) {
    const std::string signUp = storeContact.empty()
        ? "<p>Signing up is done by the store's team; they create your partner code and tell you your share.</p>\n"
        : "<p>To sign up, write to the store's team at <strong>" + Escape(storeContact) + "</strong>; they create your partner code and tell you your share.</p>\n";
    if (!recruiter.enabled) {
        return FramedPage("This invitation is closed",
                             "<p>The partner who shared this link is no longer part of the UltraStore partner programme, so this invitation is no longer active.</p>\n" + signUp,
                             catalogBase);
    }
    std::string body =
        "<p><strong>" + Escape(recruiter.name) + "</strong> invites you to join the UltraStore partner programme.</p>\n"
        "<p>A partner has a code. Buyers enter it in the store or scan the partner's QR code, and every sale made with it "
        "credits the partner a share of the price. A partner who was brought in by another partner earns that one a "
        "recruit share of their sales - once, one level up and no further.</p>\n"
        "<p>When you sign up, name the partner who invited you so they are credited for bringing you in:</p>\n"
        "<p>Partner id <code>" + Escape(recruiter.id) + "</code> (" + Escape(recruiter.name) + ")</p>\n";
    if (!recruiter.contact.empty()) body += "<p class=\"muted\">Questions about the programme go to " + Escape(recruiter.name) + ": " + Escape(recruiter.contact) + "</p>\n";
    body += signUp;
    return FramedPage("Become an UltraStore partner", body, catalogBase);
}

std::string RetiredCodePage(const std::string& code, const std::string& catalogBase) {
    return FramedPage("This code is no longer valid",
                         "<p><code>" + Escape(UltraStore::NormalizeCode(code)) + "</code> is no longer an UltraStore code: it was withdrawn, "
                         "or the partner it belonged to left the programme. The store does not accept it.</p>\n",
                         catalogBase);
}

} // namespace UltraStoreAdmin
