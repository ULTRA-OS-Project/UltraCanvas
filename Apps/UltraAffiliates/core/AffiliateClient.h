// Apps/UltraAffiliates/core/AffiliateClient.h
// The client side of UltraAffiliates - the affiliate programme of the ULTRA OS
// store: somebody shares a link to a paid app, and earns a share of what is
// bought through it. The service is part of the UltraStore portal
// (Server/UltraStorePortal, its README's "Affiliates", under
// <store root>/v1/affiliates/); this is what the UltraAffiliates app speaks to
// it with.
//
// The programme's terms are anyone's to read. Everything else is the signed-in
// person's, and takes the token of their UltraAccount session
// (Apps/UltraAccount/core), which every application on the machine shares; the
// sign-in has to carry the scope `affiliate` ("insufficient_scope" when it
// is from before that was asked for - signing in once more is enough).
//
// Amounts are UltraCanvas::Money, exact; percentages stay the text the
// service sends ("12.5"), days are "YYYY-MM-DD" or empty.
//
// The HTTP call is UltraAccount's (a function the caller may hand in), so a
// test answers from a map and nothing here touches the network in a test.
//
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once
#ifndef ULTRAAFFILIATES_AFFILIATECLIENT_H
#define ULTRAAFFILIATES_AFFILIATECLIENT_H

#include "UltraAccountClient.h"

#include "UltraCanvasMoney.h"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace UltraAffiliates {

using UltraAccount::Error;
using UltraAccount::HttpCall;
using UltraAccount::HttpReply;
using UltraAccount::Result;
using UltraCanvas::Money;

// The store the project runs: the root its affiliate links start with.
inline constexpr const char* kDefaultStoreUrl = "https://store.ultraos.eu";
// The longest a campaign's name in a link is.
inline constexpr size_t kCampaignMost = 32;

// ----- the programme's terms -----
struct Programme {
    std::string basePercent, superPercent, holdbackPercent;   // "10", "2.5"
    // What every sale of the project's own software and hardware earns in
    // all; empty where the store pays the base for them as for the rest.
    std::string ownSoftwarePercent, ownHardwarePercent;
    int linkDays = 0;          // how long a link counts after it was followed
    int approvalDays = 0;      // how long a commission waits before it is sure
    int holdbackMonths = 0;    // how long the part held back is held
    std::string payoutMinimum; // "25.00", in whichever currency was earned
    bool canText = false;      // whether the service can text a code to a phone number
    bool skrill = false;       // whether a commission can be paid to a Skrill account
    std::string terms;         // what an applicant accepts, in the service's words
    std::vector<int> periods;  // the days numbers can be asked for
    std::vector<std::string> qrColours;   // "#1d4ed8": the colours a QR code can have
    int captionMost = 0;       // the longest text under a QR code
};

// ----- the affiliate -----
// What was earned in one currency, from pending to paid.
struct Sum {
    std::string currency;
    Money pending, held, nextReleaseAmount, balance, toPay, paid, vatPaid;
    std::string nextRelease;   // the day the next part held back comes free, or empty
    bool payable = false;      // whether the balance reaches the minimum
};

struct ProductClicks {
    std::string app, product;  // both empty: the link to the whole shop
    int clicks = 0;
};

// An affiliate this one brought in, and what their sales earned for it.
struct Recruit {
    std::string handle, state;
    std::vector<Money> earned;
};

// A block, a ban, or one lifted: what the store recorded, and what the
// affiliate said to it.
struct Sanction {
    int64_t id = 0;
    std::string kind;          // "block", "ban", "lift"
    std::string rule, facts, until, at, money, statement;
};

struct Profile {
    std::string handle;
    std::string state;         // "applied", "active", "paused", "blocked", "banned", "closed"
    std::string website, channels, legalName, vatId, payoutDetails, skrillEmail, phone;
    bool phoneVerified = false, identityChecked = false;
    std::string identityUrl;   // where UltraVerify checks who they are; empty: it has, or the store does it itself
    std::string identityBy;    // until when somebody who was here before UltraVerify is asked to have that done
    bool leaving = false;      // the account is being deleted: paid out once more, whatever the minimum
    std::string payoutsFrom;   // after a change of where the money goes: the day payouts are made again; empty: they are made
    std::string created, activeSince, superaffiliate;
    std::string shopLink, joinLink;
    int clicks = 0;            // in the days a link counts
    std::vector<ProductClicks> clicksByProduct;
    int customers = 0;         // whose later purchases count as well
    std::vector<Sum> sums;     // one per currency
    std::vector<Recruit> recruits;
    std::vector<Sanction> sanctions;   // the newest first

    bool Active() const { return state == "active"; }
    // Not yet approved: the phone number or the identity is still to be proven.
    bool Waiting() const { return state == "applied"; }
    // The block or the ban in force, or nullptr.
    const Sanction* InForce() const;
};

struct Me {
    std::string name, email;
    std::optional<Profile> profile;   // empty: has not applied
};

// What somebody applies with; what is empty is not sent.
struct Application {
    std::string handle, phone, website, channels, legalName, vatId, payoutDetails, skrillEmail;
    std::string recruiter;     // the name of the affiliate who told them, or that one's link
    bool acceptTerms = false;
};

// What an affiliate can change later. All of it is sent as it stands; the
// Skrill address only with `skrill`, since a store without Skrill has no
// such field.
struct Details {
    std::string website, channels, legalName, vatId, payoutDetails, skrillEmail;
    bool skrill = false;
};

// ----- the numbers -----
struct Campaign {
    std::string label;         // empty: links without a campaign
    int clicks = 0, sales = 0;
    std::vector<Money> earned;
};

struct ProductSales {
    std::string product;
    int sales = 0;
    std::vector<Money> earned;
};

// A week of the chart: what was earned, by where it came from.
struct Week {
    std::string from;
    Money links, customers, share, total;
};
struct Series {
    std::string currency;
    std::vector<Week> weeks;   // the oldest first
};

struct Numbers {
    int days = 0;
    std::string since;
    int clicks = 0, sales = 0, customers = 0;
    std::vector<Money> earned;
    std::vector<Campaign> campaigns;
    std::vector<ProductSales> products;
    std::vector<Series> chart;
};

// ----- the commissions -----
struct Commission {
    int64_t id = 0, customer = 0, payout = 0;
    std::string date, product;
    std::string basis;         // "product_link", "bound_customer", "super"
    std::string state;         // "pending", "approved", "reversal", "forfeited"
    std::string affiliate;     // whose sale it was, for a share of an affiliate brought in
    std::string label, percent;
    Money net, amount, held, fromHoldback, payable;
    std::string approveAfter;  // while pending: the day it is sure
    bool awaitsDelivery = false;  // pending on hardware that is not there yet: its days count from the delivery
    std::string heldUntil;
    bool released = false, paid = false;
};

struct CommissionPage {
    std::vector<Commission> items;
    int total = 0;
};

// ----- the products -----
struct Product {
    std::string app, name, summary, publisher, category, page;
    Money price;
    std::string pricing;       // "one-time", "monthly", "yearly"
    std::string base, boost;   // the programme's percentage, and what the publisher adds
    std::string total;         // what a link to it pays, percent
    std::string link;
};

// ----- the payouts -----
struct Payout {
    int64_t id = 0;
    std::string currency;
    Money amount;              // what is paid, the VAT included
    Money gross;
    Money vat;
    std::string until;         // the day up to which commissions are in it
    std::string state;         // "open", "paid"
    std::string created, paidOn, reference, details, skrillEmail;
    bool regardless = false;   // paid below the minimum: the affiliate is leaving
    std::string documentNo, documentIssued, vatPercent, documentUrl;   // the credit note
};

// A part held back that came free with a payout.
struct Release {
    std::string date, product, soldOn;
    Money amount;
};

struct Statement {
    Payout payout;
    std::vector<Commission> lines;
    std::vector<Release> releases;
    Money commissions, held, takenBack, released;
};

// ----- a QR code -----
struct QrLook {
    std::string colour;        // one of Programme::qrColours, or empty: black
    std::string caption;       // a line under the code, or empty
    int size = 600;            // the width of a PNG, in pixels
};

// An answer with its status "invalid" (400) names what is wrong with each
// field of a form: the code ("required", "taken", "phone", "unknown", ...)
// and the service's own sentence, by the service's name of the field
// ("handle", "payout_details").
struct FieldError {
    std::string code, message;
};
using FieldErrors = std::map<std::string, FieldError>;

// ----- what is worked out here, as the service would -----
// A campaign's name as a link carries it: letters, digits, dots, dashes and
// underscores, anything else a dash, kCampaignMost at most.
std::string CampaignName(const std::string& typed);
// A link with that campaign: `<link>?s=<name>`, or the link without one.
std::string WithCampaign(const std::string& link, const std::string& campaign);
// The address of a link's QR code: `format` "png" or "svg". `link` is one of
// the affiliate's (a product's, the shop's, the one that brings affiliates
// in) with or without its campaign.
std::string QrAddress(const std::string& link, const std::string& format, const QrLook& look = {});
// "UltraAffiliates link for texter" as a file's name: "ultraaffiliates-texter-spring.png".
std::string QrFileName(const std::string& link, const std::string& format);

class Client {
public:
    explicit Client(std::string storeUrl = kDefaultStoreUrl, HttpCall call = UltraAccount::UltraNetCall());

    const std::string& Url() const { return url_; }

    // ----- anyone -----
    // "not_found" when the store runs no affiliate programme.
    Result<Programme> GetProgramme() const;
    // The picture of a link's QR code, PNG or SVG (QrAddress).
    Result<std::string> Picture(const std::string& address) const;

    // ----- signed in -----
    // "insufficient_scope" when the sign-in does not carry the scope,
    // "no_profile" where a profile is needed and there is none.
    Result<Me> GetMe(const std::string& token) const;
    // With "invalid", `wrong` (when given) says what is wrong with which field.
    Result<Me> Apply(const std::string& token, const Application& application, FieldErrors* wrong = nullptr) const;
    Result<Me> Change(const std::string& token, const Details& details, FieldErrors* wrong = nullptr) const;
    // A code by text to the profile's phone number: the number it went to.
    Result<std::string> SendPhoneCode(const std::string& token) const;
    Result<Me> ConfirmPhone(const std::string& token, const std::string& code) const;
    Result<Me> Pause(const std::string& token) const;
    Result<Me> Resume(const std::string& token) const;
    // What the affiliate says to a block or a ban.
    Result<Me> SayTo(const std::string& token, int64_t sanction, const std::string& statement) const;

    Result<Numbers> GetNumbers(const std::string& token, int days) const;
    Result<CommissionPage> Commissions(const std::string& token, int offset = 0, int limit = 50) const;
    Result<std::vector<Product>> Products(const std::string& token, const std::string& query = {}) const;
    Result<std::vector<Payout>> Payouts(const std::string& token) const;
    Result<Statement> GetStatement(const std::string& token, int64_t payout) const;
    // The statement as the service's own CSV file, UTF-8.
    Result<std::string> StatementCsv(const std::string& token, int64_t payout) const;

private:
    Result<std::string> Ask(const std::string& method, const std::string& path, const std::string& token,
                            const std::string& jsonBody = {}, FieldErrors* wrong = nullptr) const;

    std::string url_;
    HttpCall call_;
};

} // namespace UltraAffiliates

#endif // ULTRAAFFILIATES_AFFILIATECLIENT_H
