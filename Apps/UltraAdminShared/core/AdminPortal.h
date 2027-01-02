// Apps/UltraAdminShared/core/AdminPortal.h
// What the team's applications ask the UltraStore portal
// (Server/UltraStorePortal): who the signed-in operator is and which parts
// their roles open (GET /v1/operators/me), what waits for a decision
// (/v1/operators/waiting), the calls for helping people (/v1/support/...,
// api/support.py there): a person's page, orders and refunds, a lost second
// factor, reports - and the desk (/v1/desk/..., api/desk.py there): the
// publishers, releases, ads, payouts and checks the team decides about, whose
// pages the portal describes and an application draws. The conversations are
// the feedback service's and its client's (UltraFeedback::AdminClient).
//
// The server decides what somebody may do. What is kept here of roles and
// permissions decides only which buttons are shown.
//
// The HTTP call is UltraAccount's (a function the caller may hand in), so a
// test answers from what it expects and nothing here touches the network.
//
// Author: UltraCanvas Framework / ULTRA OS
#pragma once
#ifndef ULTRAADMIN_ADMINPORTAL_H
#define ULTRAADMIN_ADMINPORTAL_H

#include "FeedbackClient.h"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace UltraAdmin {

using UltraAccount::Done;
using UltraAccount::Error;
using UltraAccount::HttpCall;
using UltraAccount::HttpReply;
using UltraAccount::Result;

// The portal the project runs.
inline constexpr const char* kDefaultPortalUrl = "https://store.ultraos.eu";

// Who is signed in.
struct Operator {
    std::string id, name, email;
    std::string shownName;                     // the name people read beside an answer; empty: the team's
    std::vector<std::string> roles;            // "support", "finance", ...
    std::vector<std::string> permissions;      // "orders.refund", ...
    std::vector<std::string> areas;            // the parts the roles open: "feedback", "people", ...
    bool twoFactor = false;
    std::string twoFactorDue;                  // the day a second factor is needed by; empty: there is one
    bool May(const std::string& permission) const;
    bool Opens(const std::string& area) const;
    // The name a conversation is given to them by, and found again among theirs.
    const std::string& AssigneeName() const { return shownName.empty() ? name : shownName; }
};

// What an entry of the waiting list leads to: "conversation", "report",
// "refund" (an order's number), "factor", or what the portal's pages decide.
struct Target {
    std::string kind, id;
};

struct WaitingEntry {
    std::string id, title, by, since, url;     // `id` is new when the same thing waits again
    Target target;
};

struct WaitingGroup {
    std::string kind, name, area, url, oldest;
    int count = 0;                             // may be more than the entries sent
    bool yours = false;                        // whether this operator may decide on it
    std::vector<WaitingEntry> entries;
};

struct Waiting {
    int count = 0;
    std::string url;                           // the portal's own page of it
    std::vector<WaitingGroup> groups;
    std::vector<std::string> notices;
};

// What a person's page, or something done to an account, comes from. The
// audit log keeps it. `reason` is only for the kind "reason".
struct Source {
    std::string kind, id, reason;
    bool Empty() const { return kind.empty(); }
    static Source Conversation(int64_t number) { return {"conversation", std::to_string(number), {}}; }
    static Source Order(const std::string& number) { return {"order", number, {}}; }
    static Source Report(int64_t number) { return {"report", std::to_string(number), {}}; }
    static Source Reason(const std::string& text) { return {"reason", {}, text}; }
};

struct OrderRow {
    std::string id, app, name, amount, currency, status, statusName, cycle, email, at, refunded;
    int64_t receiptNo = 0;
};

struct Payment {
    std::string at, kind, name, amount, currency, transaction, note;
    int64_t receiptNo = 0;
};

// One line of the audit log about an order or an account.
struct HistoryLine {
    std::string at, by, action;
    std::vector<std::pair<std::string, std::string>> detail;
};

// A refund above what the operator who asked gives back alone.
struct RefundRequest {
    int64_t id = 0, conversation = 0;
    std::string order, name, amount, currency, note, askedBy, askedAt;
    std::optional<bool> revoke;                // whether the licence goes too; unset: when everything is given back
    bool yours = false;                        // asked by whoever is signed in: somebody else decides
};

struct Order : OrderRow {
    std::string publisher, publisherSlug, opened, provider, transaction, licenceId, revokedAt, revokedReason, notes;
    bool hasAccount = false;
    std::string paidUntil, validUntil, subscriptionState, cancelledAt, cancelledBy;   // of a subscription (`cycle` is set)
    bool endDue = false;                       // the recurring payment has not been ended at the provider yet
    std::vector<Payment> payments;
    std::string left;                          // what can still be given back
    std::optional<std::string> limit;          // what this operator still gives back of it alone, in euros; none: no limit
    std::optional<RefundRequest> request;
    std::vector<std::string> may;              // "refund", "end_recurring", "decide"
    std::vector<HistoryLine> history;
    bool May(const std::string& action) const;
};

struct Refund {
    std::string amount;                        // empty: everything that is left
    std::optional<bool> revoke;                // whether the licence goes too; unset: as the store does it
    std::string note;                          // why; needed above the limit
    std::string once;                          // the same for a repeat of the same click
    std::string code;                          // the operator's second factor
    Source from;
};

struct RefundDone {
    bool made = false;                         // else it was asked for, and waits for whoever manages the money
    Order order;
};

// A second factor that is taken off: asked for by one operator, confirmed by
// another, and then the person has 72 hours to stop it.
struct FactorRemoval {
    int64_t id = 0, conversation = 0;
    std::string account, email, askedBy, askedAt, confirmedBy, confirmedAt, dueAt;
    std::string waitsFor;                      // "operator" or "person"
    bool again = false;                        // somebody tried the same within a day after it was stopped
    bool yours = false;
};

struct ConversationRow {
    int64_t id = 0;
    std::string kind, title, status, updatedAt;
};

struct PublisherRow {
    std::string slug, name, state, role;
};

// A person's page: what the portal answers of an account, each block only
// if its part is open to whoever asks.
struct Person {
    std::string id, email, name, shownName, since, state, eraseAfter, lastSignIn;
    bool emailVerified = false, isOperator = false;
    bool twoFactor = false;
    std::string twoFactorSince;
    int recoveryCodesLeft = 0;
    std::optional<FactorRemoval> removal;
    int browsers = 0, applications = 0, services = 0;
    Source source;
    std::string trust;                         // who is talking, of a conversation: "account", "address", "nothing"
    std::vector<std::string> may;              // "sign_out", "factor", "storage_stop", "storage_allow", "storage_amount", "write"
    int64_t storageUsed = 0, storageLimit = 0;
    int storageFiles = 0;
    std::string storageStopped, storageOwn, storageUntil;   // why it is stopped; the amount that was decided and until when
    bool showsOrders = false, showsConversations = false, showsPublishers = false;
    std::vector<OrderRow> orders;
    std::vector<ConversationRow> conversations;
    std::vector<PublisherRow> publishers;
    std::vector<HistoryLine> history;
    bool May(const std::string& action) const;
};

struct FoundPerson {
    std::string id, email, name, state;
};

struct ReportRow {
    int64_t id = 0;
    std::string about, aboutName, target, targetName, kind, text, state, stateName, at;   // targetName: the app's or publisher's
};

// What was found: exactly this address, order, receipt, licence,
// transaction, report or conversation.
struct Found {
    std::vector<FoundPerson> people;
    std::vector<OrderRow> orders;
    std::vector<ConversationRow> conversations;
    std::vector<ReportRow> reports;
    bool Empty() const { return people.empty() && orders.empty() && conversations.empty() && reports.empty(); }
};

struct ReportedApp {
    std::string id, name, publisher, suspendReason, url;
    bool suspended = false, mayChange = false;
};

struct ReportedReview {
    int64_t id = 0;
    std::string app, appName, by, title, text, at, removedAt, removedReason;
    int rating = 0;
    bool mayChange = false;
};

struct Report : ReportRow {
    std::string reporter, findings, outcome, handledBy, handledAt;
    std::optional<ReportedApp> app;
    std::optional<ReportedReview> review;
    std::string publisher, publisherState;
    bool mayDecide = false;
};

template <typename T>
struct Page {
    std::vector<T> rows;
    int total = 0;
};

struct OrderPage : Page<OrderRow> {
    std::vector<std::pair<std::string, std::string>> states;   // id and name, for the filter
};

// ----- the desk -----
// One thing of a page, with what it is: words of the portal's own (`label`,
// which the application has in its reader's language), words as they were
// written (`text`), a moment or a day (`at`), an amount, an address of the
// web (`link`, with its label or text or alone) - or several to be read one
// after the other (`parts`). `open`: it has a page of its own.
struct DeskCell {
    std::string label, text, at, amount, currency, link;
    std::vector<DeskCell> parts;
    Target open;
    bool Empty() const { return label.empty() && text.empty() && at.empty() && amount.empty() && link.empty() && parts.empty(); }
};

struct DeskBadge {
    std::string label, tone;                   // "good", "bad", "wait", "info" or nothing
};

// A file the portal hands to this operator alone.
struct DeskFile {
    std::string name, title, size;             // what it is saved as; what it is; "120 kB"
    std::string path;                          // below /v1/desk/; empty: not to be opened by whoever asks, or not now
    bool logged = false;                       // opening it is written to the audit log
};

// A part of a page. What `type` it is says which of the rest there is:
// "facts" (rows of a name and a cell), "text", "notes" (lines), "table"
// (columns and rows), "pictures", "files", "history".
struct DeskBlock {
    std::string type, text, tone;
    DeskCell title;
    std::vector<std::pair<std::string, DeskCell>> facts;      // a label of the portal's, and what there is
    std::vector<DeskCell> lines;
    std::vector<std::string> columns;                         // labels of the portal's
    std::vector<std::vector<DeskCell>> rows;
    std::string empty;                                        // a label: what to say of a table without rows
    int more = 0;                                             // how many rows there are beyond those sent
    std::vector<std::pair<std::string, DeskCell>> pictures;   // an address, and what it shows
    std::vector<DeskFile> files;
    std::vector<HistoryLine> history;
};

struct DeskField {
    std::string name, label, kind, value, hint;               // kind: line, lines, amount, choice, tick, day, time
    bool required = false;
    std::vector<std::pair<std::string, DeskCell>> options;    // of a choice
};

// Something that may be done there by whoever asked.
struct DeskAct {
    std::string act, name, intro, tone;                       // tone: "main", "danger" or nothing
    bool code = false;                                        // asks for the operator's second factor once more
    std::vector<DeskField> fields;
};

struct DeskKind {
    std::string kind, area, name;
    bool lists = false;                                       // has a list; else it is opened from somewhere
};

struct DeskRow {
    std::string id;
    DeskCell title;
    std::vector<DeskCell> line;
    std::vector<DeskBadge> badges;
};

struct DeskList {
    std::string kind, area, name, filter;
    std::vector<std::pair<std::string, DeskCell>> filters;
    bool searches = false;
    std::vector<DeskRow> rows;
    int total = 0;
    std::vector<DeskBlock> blocks;
    std::vector<DeskAct> acts;
};

struct DeskSheet {
    std::string kind, id, area, version, page;                // version: of what was looked at; page: where people see it
    DeskCell title, about;
    std::vector<DeskBadge> badges;
    std::vector<DeskBlock> blocks;
    std::vector<DeskAct> acts;
};

// A letter to print, with a code that is shown this one time.
struct DeskLetter {
    std::string language, sender, senderAddress, address, date, title, code, url, signature;
    std::vector<std::string> before;                          // paragraphs before the code
    std::vector<std::pair<std::string, std::string>> after;   // and after it: what stands out, and the rest
    std::pair<std::string, std::string> small;                // a line in another language, or nothing
    std::vector<std::string> modules;                         // the address as a QR code, a row each: "1" is dark
};

struct DeskDone {
    DeskCell said;
    std::vector<DeskBlock> shown;                             // for this one time, and in no sheet
    std::optional<DeskLetter> letter;
};

class Portal {
public:
    Portal(std::string portalUrl, std::string token, HttpCall call = UltraAccount::UltraNetCall());

    const std::string& Url() const { return url_; }
    // The feedback service is under the portal's own address.
    static std::string FeedbackUrl(const std::string& portalUrl);

    Result<Operator> Me() const;
    Result<Waiting> GetWaiting() const;

    // ----- people -----
    Result<Found> Search(const std::string& exact) const;
    // `account`: a number or an exact address; only needed for a reason.
    Result<Person> OpenPerson(const Source& from, const std::string& account = {}) const;
    Result<Person> SignOutEverywhere(const std::string& account, const Source& from) const;
    // `what`: "stop", "allow", "amount" (gigabytes, and a day until when or none), "no_amount".
    Result<Person> SetStorage(const std::string& account, const Source& from, const std::string& what, const std::string& why,
                              const std::string& gigabytes = {}, const std::string& until = {}) const;
    Result<Person> AskFactorOff(const std::string& account, const Source& from, const std::string& code) const;
    Result<std::vector<FactorRemoval>> Factors() const;
    Result<Done> ConfirmFactor(int64_t id, const std::string& code) const;
    Result<Done> StopFactor(int64_t id, const std::string& why) const;

    // ----- orders -----
    Result<OrderPage> Orders(const std::string& state = {}, int offset = 0, int limit = 50) const;
    Result<Order> GetOrder(const std::string& id) const;
    Result<RefundDone> GiveBack(const std::string& order, const Refund& refund) const;
    Result<Order> EndRecurring(const std::string& order) const;
    Result<std::vector<RefundRequest>> RefundRequests() const;
    Result<Order> DecideRefund(int64_t request, bool make, const std::string& answer, const std::string& code) const;
    Result<Order> WithdrawRefund(int64_t request) const;

    // ----- reports -----
    Result<Page<ReportRow>> Reports(const std::string& state = {}, int offset = 0, int limit = 50) const;
    Result<Report> GetReport(int64_t id) const;
    Result<Report> DecideReport(int64_t id, bool resolve, const std::string& findings, const std::string& outcome) const;
    Result<Done> SetAppSuspended(const std::string& app, bool on, const std::string& reason) const;
    Result<Done> SetReviewRemoved(int64_t review, bool on, const std::string& reason) const;
    // `link`: a shared file's address, or the word at its end.
    Result<Done> SetSharedStopped(const std::string& link, bool on, const std::string& because) const;

    // ----- the desk -----
    // What the operator's roles open; nothing from a portal that has no desk yet.
    Result<std::vector<DeskKind>> DeskKinds() const;
    // `filter`: none is the list's first one; "" may be one of them.
    Result<DeskList> GetDeskList(const std::string& kind, const std::optional<std::string>& filter = {}, const std::string& words = {}, int offset = 0,
                                 int limit = 50) const;
    Result<DeskSheet> GetDeskSheet(const std::string& kind, const std::string& id) const;
    // `id` empty: something done from the list. `fields` by their names: a
    // tick "1" or "", an amount with a point, a day "2027-03-02", a moment
    // with its zone. `version` is the sheet's.
    Result<DeskDone> DoAtDesk(const std::string& kind, const std::string& id, const std::string& act, const std::map<std::string, std::string>& fields,
                              const std::string& version = {}, const std::string& code = {}) const;
    Result<std::vector<uint8_t>> GetDeskFile(const DeskFile& file) const;
    // A picture of the store's, which everybody may fetch: the session is not sent along.
    Result<std::vector<uint8_t>> GetPicture(const std::string& url) const;

private:
    Result<std::string> Ask(const std::string& method, const std::string& path, const std::string& jsonBody = {}, int64_t largest = 0) const;

    std::string url_, token_;
    HttpCall call_;
};

} // namespace UltraAdmin

#endif // ULTRAADMIN_ADMINPORTAL_H
