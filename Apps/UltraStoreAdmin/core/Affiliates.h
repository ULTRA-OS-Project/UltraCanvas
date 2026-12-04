// Apps/UltraStoreAdmin/core/Affiliates.h
// The affiliate scheme on the admin database: a partner's codes in the
// catalog, the links and QR codes that carry them, and what a sale credits.
//
// Two tiers and no more. A sale made with an affiliate's code credits that
// affiliate their share of the amount paid; when the affiliate was recruited
// by another, the recruiter is credited their recruit share of the same
// amount - once, one level up. The recruiter's own recruiter gets nothing:
// this is a referral bonus for bringing a partner in, not a pyramid.
//
// A link carries the code so a buyer who scans a partner's QR code lands
// with it: https://<catalog base>/go/<CODE> is a page the publish folder
// carries (a line about the code, and the ultrastore://code/<CODE> link that
// opens the store with it); a future affiliate scans
// https://<catalog base>/join/<affiliate> and names the recruiter when they
// are signed up. The redemption itself - the purchase, the limit on uses,
// the payout - is the payment service's; the admin records sales by hand
// until it exists (RecordSale), so the report and the payouts work from
// day one.
// Version: 0.2.4 - DecimalCents / DecimalFromCents for Finance.h
// Version: 0.2.3 - SyncSales takes the payment's `reference` (a renewal is a sale of its own)
// Version: 0.2.2 - JoinPage and RetiredCodePage in the page frame (PageFrame.h), like CodeLandingPage
// Version: 0.2.1 - JoinPage (the page behind the join link, with the store's contact; closed for a partner switched off), RetiredCodePage
// Version: 0.2.0 - RecordSale with a reference; SyncSales from the payment service
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "AdminDatabase.h"

#include <functional>
#include <string>
#include <vector>

namespace UltraStoreAdmin {

// What a sale credits, by the rule above. The code may be unknown or
// disabled: then nobody is credited and both ids are empty.
struct Credits {
    std::string affiliate, recruiter;
    std::string affiliateCredit = "0.00", recruiterCredit = "0.00";
};
Result<Credits> CreditsFor(const AdminDatabase& db, const std::string& code, const std::string& amount);

// A sale into the ledger with its credits worked out.
Result<SaleRecord> RecordSale(AdminDatabase& db, const std::string& code, const std::string& app,
                              const std::string& amount, const std::string& currency, const std::string& at = {},
                              const std::string& reference = {});

// The sales the payment service reports (GET /v1/sales?since= of the
// earlier Server/UltraStorePay, removed 2026-12-04; the UltraStore portal
// keeps its own sales and affiliates), into the ledger with their credits, each once: the
// sequence reached is kept in the setting payment.sales_seq, and a sale
// whose order is already in the ledger is skipped. The fetch is a function
// (the URL with the bearer token -> the body), UltraNet by default.
using SalesFetcher = std::function<Result<std::string>(const std::string& url, const std::string& token)>;
SalesFetcher UltraNetSalesFetcher();
struct SyncReport {
    size_t recorded = 0, skipped = 0;
    uint64_t sequence = 0;        // the last sequence seen
};
Result<SyncReport> SyncSales(AdminDatabase& db, const std::string& paymentUrl, const std::string& token, const SalesFetcher& fetch = UltraNetSalesFetcher());

// Per affiliate, what the ledger owes: the sales made with their codes and
// their credit, the sales of their recruits and that credit, by currency.
struct AffiliateTotals {
    Affiliate affiliate;
    size_t ownSales = 0, recruitSales = 0;
    std::vector<std::pair<std::string, std::string>> ownCredit;       // currency -> decimal
    std::vector<std::pair<std::string, std::string>> recruitCredit;
};
Result<std::vector<AffiliateTotals>> AffiliateReport(const AdminDatabase& db);

// Hundredths of a decimal string ("29.90" -> 2990); false when it is not one. And back, two places.
bool DecimalCents(const std::string& decimal, int64_t& cents);
std::string DecimalFromCents(int64_t cents);
// The decimal sum of two decimals, two places ("12.30" + "0.7" = "13.00").
std::string AddDecimals(const std::string& a, const std::string& b);
// percent of a decimal, to the cent, half up ("29.90" at 20 -> "5.98").
std::string PercentOf(const std::string& amount, int percent);

// The links. The catalog base is the setting catalog.base_url.
std::string CodeLink(const std::string& catalogBase, const std::string& code);         // https://.../go/<CODE>
std::string JoinLink(const std::string& catalogBase, const std::string& affiliateId);  // https://.../join/<id>
std::string StoreLink(const std::string& code);                                       // ultrastore://code/<CODE>

// The QR code of a text as an SVG file (UTF-8 path).
Result<void> WriteQrCodeSvg(const std::string& text, const std::string& fileUtf8);

// The landing page of a code, for the publish folder's go/<CODE>/index.html:
// what the code gives, the apps, and the link that opens the store with it.
std::string CodeLandingPage(const UltraStore::PromoCode& code, const std::vector<UltraStore::Component>& apps, const std::string& catalogBase);

// The page behind a partner's join link, for the publish folder's
// join/<affiliate>/index.html: what a partner earns, who is inviting, the
// partner id to name when signing up so the recruiter is credited, and the
// store's contact (the setting store.contact) to sign up with. For a
// partner switched off, a page saying the invitation is closed: the
// uploader never deletes on the server, so the page that replaces the
// old one is what makes a stale link harmless.
std::string JoinPage(const Affiliate& recruiter, const std::string& storeContact, const std::string& catalogBase);

// The page that replaces a code's landing page once the code is out of the
// catalog (switched off, or its partner is): "no longer valid", for the
// same reason.
std::string RetiredCodePage(const std::string& code, const std::string& catalogBase);

} // namespace UltraStoreAdmin
