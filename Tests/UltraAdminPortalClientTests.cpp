// Tests/UltraAdminPortalClientTests.cpp
// The client of the calls for the team (Apps/UltraAdminShared/core): what it
// asks the portal and makes of its answers - who is signed in, what waits, a
// person's page, orders and refunds, reports - and that nothing it asks for
// stands in an address: a search or an account is in the body.
//
// The answers below are the portal's own, as /v1/operators and /v1/support
// (Server/UltraStorePortal) gave them.
//
// Self-contained: no test framework, no window.
//
// Author: UltraCanvas Framework / ULTRA OS
#include "../Apps/UltraAdminShared/core/AdminPortal.h"
#include "FeedbackClient.h"

#include <cstdio>
#include <string>
#include <vector>

using namespace UltraAdmin;

static int g_failures = 0;
static int g_checks = 0;

static void Check(bool condition, const std::string& what) {
    ++g_checks;
    if (!condition) {
        ++g_failures;
        std::printf("  FAIL: %s\n", what.c_str());
    }
}

static const std::string kPortal = "https://store.ultraos.example";

// A portal that gives one answer, with everything asked written down.
struct FakePortal {
    std::vector<UltraAccount::HttpRequest> asked;
    HttpReply reply{200, "{}", ""};

    HttpCall Call() {
        return [this](const UltraAccount::HttpRequest& request) {
            asked.push_back(request);
            return reply;
        };
    }
    Portal Make(const std::string& body, const std::string& root = kPortal) {
        reply = {200, body, ""};
        return Portal(root, "the-session", Call());
    }
    const UltraAccount::HttpRequest& Last() const { return asked.back(); }
    bool Asked(const std::string& method, const std::string& path, const std::string& body = {}) const {
        return Last().method == method && Last().url == kPortal + path && Last().body == body;
    }
};

static bool Has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

// ----- the portal's answers -----

static const char* kMe = R"({"id": "3", "email": "alex@team.example", "name": "Alex Kern", "shown_name": "Alex Kern", "role": "admin", "roles": ["admin"],
 "permissions": ["apps.feature", "apps.suspend", "audit.read", "feedback.answer", "feedback.read", "figures.read", "money.manage", "money.read",
 "news.post", "news.read", "orders.read", "orders.refund", "people.help", "people.read", "plans.read", "programmes.manage", "programmes.read",
 "publish", "reports.handle", "reports.read", "review.decide", "staff.manage", "staff.read", "store.read"], "areas": ["feedback", "people", "orders",
 "reports", "store", "programmes", "money", "news", "staff", "audit", "figures", "plans"], "two_factor": true, "two_factor_due": ""})";

static const char* kWaiting = R"({"count": 2, "url": "https://store.ultraos.example/operator/", "groups": [{"kind": "help", "name": "Questions to answer", "area": "feedback",
 "count": 0, "oldest": null, "yours": true, "url": "https://store.ultraos.example/operator/", "items": []}, {"kind": "refunds",
 "name": "Refunds to decide", "area": "orders", "count": 1, "oldest": "2027-01-01T18:32:53.332280+00:00", "yours": true,
 "url": "https://store.ultraos.example/operator/orders/", "items": [{"id": "refund-1", "title": "89.00 EUR: Nord Notes", "by": "asked by Sam Porter",
 "since": "2027-01-01T18:32:53.332280+00:00", "url": "https://store.ultraos.example/operator/orders/2/", "target": {"kind": "refund",
 "id": "ab57f6ee767c43169d1a709005037363"}}]}, {"kind": "reports", "name": "Open reports", "area": "reports", "count": 1,
 "oldest": "2027-01-01T18:32:53.328020+00:00", "yours": true, "url": "https://store.ultraos.example/operator/", "items": [{"id": "report-2",
 "title": "broken: Nord Notes", "by": "The app asks for my bank password when it starts.", "since": "2027-01-01T18:32:53.328020+00:00",
 "url": "https://store.ultraos.example/operator/reports/2/", "target": {"kind": "report", "id": "2"}}]}],
 "notices": [{"text": "The payment provider is not set up", "url": "https://store.ultraos.example/operator/"}]})";

static const char* kFound = R"({"people": [{"id": "6", "email": "ben@example.org", "name": "Ben Ito", "state": "active"}], "orders": [{"id": "ab57f6ee767c43169d1a709005037363",
 "app": "org.nord.notes", "name": "Nord Notes", "amount": "89.00", "currency": "EUR", "status": "paid", "status_name": "Paid", "cycle": "",
 "email": "ben@example.org", "at": "2026-12-22T18:32:53Z", "receipt_no": 2, "refunded": "0.00"}], "conversations": [{"id": 10, "kind": "support",
 "title": "Two-factor sign-in will be taken off your account", "status": "clarifying", "updated_at": "2027-01-01T18:39:05Z"}, {"id": 2,
 "kind": "support", "title": "I lost my phone and the recovery codes", "status": "in_progress", "updated_at": "2027-01-01T18:37:12Z"}], "reports": []})";

static const char* kOrders = R"({"orders": [{"id": "39da8074b53b42529ab66b89f300f122", "app": "org.nord.notes", "name": "Nord Notes", "amount": "4.99", "currency": "EUR",
 "status": "paid", "status_name": "Paid", "cycle": "month", "email": "anna.weber@example.org", "at": "2026-12-20T18:32:53Z", "receipt_no": 3,
 "refunded": "0.00"}], "total": 3, "states": [{"id": "open", "name": "Open"}, {"id": "pending", "name": "Pending"}, {"id": "paid", "name": "Paid"}]})";

static const char* kOrder = R"({"id": "ab57f6ee767c43169d1a709005037363", "app": "org.nord.notes", "name": "Nord Notes", "amount": "89.00", "currency": "EUR", "status": "paid",
 "status_name": "Paid", "cycle": "", "email": "ben@example.org", "at": "2026-12-22T18:32:53Z", "receipt_no": 2, "refunded": "0.00",
 "publisher": "Nord Software", "publisher_slug": "nord", "opened": "2027-01-01T18:32:53Z", "source": "store", "provider": "test", "transaction": "",
 "has_account": true, "licence_id": "L00002", "subscription": null, "revoked_at": "", "revoked_reason": "", "notes": "",
 "payments": [{"at": "2027-01-01T18:32:53Z", "kind": "sale", "name": "Sale", "amount": "89.00", "currency": "EUR", "receipt_no": 2,
 "transaction": "T2", "note": ""}], "left": "89.00", "limit": null, "request": {"id": 1, "order": "ab57f6ee767c43169d1a709005037363",
 "name": "Nord Notes", "amount": "89.00", "currency": "EUR", "revoke": null, "note": "Charged twice by mistake, says the bank",
 "asked_by": "Sam Porter", "asked_at": "2027-01-01T18:32:53Z", "conversation": 0, "state": "asked", "yours": false}, "may": ["refund", "decide"],
 "history": [{"at": "2027-01-01T18:32:53Z", "by": "sam@team.example", "action": "order.refund_asked", "detail": {"app": "org.nord.notes",
 "amount": "89.00", "note": "Charged twice by mistake, says the bank"}}]})";

static const char* kRequests = R"({"requests": [{"id": 1, "order": "ab57f6ee767c43169d1a709005037363", "name": "Nord Notes", "amount": "89.00", "currency": "EUR", "revoke": null,
 "note": "Charged twice by mistake, says the bank", "asked_by": "Sam Porter", "asked_at": "2027-01-01T18:32:53Z", "conversation": 0,
 "state": "asked", "yours": false}]})";

static const char* kPerson = R"({"id": "6", "email": "ben@example.org", "name": "Ben Ito", "shown_name": "Ben Ito", "since": "2027-01-01T18:32:53Z", "email_verified": true,
 "state": "active", "erase_after": "", "last_sign_in": "", "operator": false, "two_factor": {"on": true, "since": "2026-12-12T18:32:53Z",
 "recovery_codes_left": 0}, "factor_removal": {"email": "ben@example.org", "yours": false, "id": 1, "account": "6", "conversation": 2,
 "again": false, "asked_by": "Sam Porter", "asked_at": "2027-01-01T18:37:49Z", "confirmed_by": "Sue Lind", "confirmed_at": "2027-01-01T18:39:05Z",
 "due_at": "2027-01-04T18:39:05Z", "waits_for": "person"}, "signed_in": {"browsers": 0, "applications": 0, "services": 0},
 "source": {"kind": "conversation", "id": "2", "trust": "address"}, "may": ["sign_out", "factor"], "storage": {"used": 0, "limit": 5368709120,
 "files": 0, "stopped": "", "own_gigabytes": "", "until": ""}, "history": [{"at": "2027-01-01T18:40:51Z", "by": "alex@team.example",
 "action": "person.open", "detail": {"opened_from": "conversation", "which": "2"}}, {"at": "2027-01-01T18:37:49Z", "by": "sam@team.example",
 "action": "account.factor_removal_asked", "detail": {"conversation": 2, "again": false}}], "orders": [{"id": "ab57f6ee767c43169d1a709005037363",
 "app": "org.nord.notes", "name": "Nord Notes", "amount": "89.00", "currency": "EUR", "status": "paid", "status_name": "Paid", "cycle": "",
 "email": "ben@example.org", "at": "2026-12-22T18:32:53Z", "receipt_no": 2, "refunded": "0.00"}], "conversations": [{"id": 10, "kind": "support",
 "title": "Two-factor sign-in will be taken off your account", "status": "clarifying", "updated_at": "2027-01-01T18:39:05Z"}, {"id": 2,
 "kind": "support", "title": "I lost my phone and the recovery codes", "status": "in_progress", "updated_at": "2027-01-01T18:37:12Z"}],
 "publishers": []})";

static const char* kFactors = R"({"factors": [{"email": "ben@example.org", "yours": false, "id": 1, "account": "6", "conversation": 2, "again": false, "asked_by": "Sam Porter",
 "asked_at": "2027-01-01T18:37:49Z", "confirmed_by": "Sue Lind", "confirmed_at": "2027-01-01T18:39:05Z", "due_at": "2027-01-04T18:39:05Z",
 "waits_for": "person"}]})";

static const char* kReports = R"({"reports": [{"id": 2, "about": "app", "about_name": "App", "target": "org.nord.notes", "target_name": "Nord Notes", "kind": "broken",
 "text": "The app asks for my bank password when it starts.", "state": "open", "state_name": "Open", "at": "2027-01-01T18:32:53Z"}], "total": 1})";

static const char* kReview = R"({"id": 1, "about": "review", "about_name": "Review", "target": "org.nord.paint/1", "target_name": "Nord Paint", "kind": "spam",
 "text": "This review is an advertisement.", "state": "resolved", "state_name": "Resolved", "at": "2027-01-01T18:32:53Z",
 "reporter": "anna.weber@example.org", "findings": "", "outcome": "We removed it. Thank you.", "handled_by": "Sue Lind",
 "handled_at": "2027-01-01T18:40:09Z", "app": null, "review": {"id": 1, "app": "org.nord.paint", "app_name": "Nord Paint", "by": "Ben I.",
 "rating": 1, "title": "Do not buy", "text": "Buy my pills at pills.example instead!!", "at": "2027-01-01T18:32:53Z",
 "removed_at": "2027-01-01T18:39:59Z", "removed_reason": "It is an advertisement", "may": ["restore"]}, "publisher": null, "may": []})";

static const char* kApp = R"({"id": 2, "about": "app", "about_name": "App", "target": "org.nord.notes", "target_name": "Nord Notes", "kind": "broken",
 "text": "The app asks for my bank password when it starts.", "state": "open", "state_name": "Open", "at": "2027-01-01T18:32:53Z", "reporter": "",
 "findings": "", "outcome": "", "handled_by": "", "handled_at": "", "app": {"id": "org.nord.notes", "name": "Nord Notes",
 "publisher": "Nord Software", "suspended": false, "suspend_reason": "", "url": "https://store.ultraos.example/apps/org.nord.notes/",
 "may": ["suspend"]}, "review": null, "publisher": null, "may": ["decide"]})";

// ----- who is signed in, and what waits -----

static void TestWhoAndWhatWaits() {
    FakePortal portal;
    const Result<Operator> me = portal.Make(kMe, kPortal + "/").Me();
    Check(me && me.Value().name == "Alex Kern" && me.Value().roles == std::vector<std::string>{"admin"}, "who is signed in");
    Check(portal.Asked("GET", "/v1/operators/me") && portal.Last().authorization == "Bearer the-session", "asked with the session, one slash between root and path");
    Check(me.Value().Opens("orders") && !me.Value().Opens("verify") && me.Value().May("orders.refund") && !me.Value().May("orders"), "the parts and what may be done");
    Check(me.Value().twoFactor && me.Value().twoFactorDue.empty(), "the second factor is on");
    Operator nameless;
    nameless.name = "sam@team.example";
    Check(nameless.AssigneeName() == "sam@team.example" && me.Value().AssigneeName() == "Alex Kern", "the name a conversation is given to");

    const Result<Waiting> waiting = portal.Make(kWaiting).GetWaiting();
    Check(waiting && waiting.Value().count == 2 && waiting.Value().groups.size() == 3, "what waits");
    const WaitingGroup& refunds = waiting.Value().groups[1];
    Check(refunds.kind == "refunds" && refunds.yours && refunds.count == 1 && refunds.entries.size() == 1, "the refunds to decide");
    Check(refunds.entries[0].target.kind == "refund" && refunds.entries[0].target.id == "ab57f6ee767c43169d1a709005037363", "an entry leads to what it is about");
    Check(!refunds.entries[0].since.empty() && Has(refunds.entries[0].by, "Sam Porter"), "since when, and by whom");
    Check(waiting.Value().notices == std::vector<std::string>{"The payment provider is not set up"}, "the notices");
}

// ----- people -----

static void TestPeople() {
    FakePortal portal;
    const Result<Found> found = portal.Make(kFound).Search("ben@example.org");
    Check(found && !found.Value().Empty() && found.Value().people.size() == 1 && found.Value().orders.size() == 1, "what an address is");
    Check(portal.Last().method == "POST" && portal.Last().url == kPortal + "/v1/support/search" && Has(portal.Last().body, "ben@example.org"),
          "a search is in the body, never in the address");

    const Result<Person> person = portal.Make(kPerson).OpenPerson(Source::Conversation(2));
    Check(portal.Last().url == kPortal + "/v1/support/people/open" && Has(portal.Last().body, "\"conversation\"") && Has(portal.Last().body, "2"), "opened from a conversation");
    Check(Has(portal.Last().body, "\"account\":\"\""), "whose page it is the portal knows from the conversation");
    const Person& ben = person.Value();
    Check(ben.email == "ben@example.org" && ben.emailVerified && ben.state == "active" && !ben.isOperator, "the account");
    Check(ben.twoFactor && ben.recoveryCodesLeft == 0 && ben.trust == "address", "the second factor, and who is talking");
    Check(ben.May("factor") && ben.May("sign_out") && !ben.May("storage_stop"), "what may be done then");
    Check(ben.removal && ben.removal->waitsFor == "person" && ben.removal->conversation == 2 && !ben.removal->yours && ben.removal->email == "ben@example.org", "the removal that runs");
    Check(ben.storageLimit == 5368709120LL && ben.storageStopped.empty(), "the storage");
    Check(ben.showsOrders && ben.orders.size() == 1 && ben.showsConversations && ben.conversations.size() == 2 && ben.showsPublishers && ben.publishers.empty(), "the blocks");
    Check(ben.history.size() == 2 && ben.history[0].action == "person.open" && ben.history[0].detail.size() == 2, "what was done, and with what");

    portal.Make(kPerson).OpenPerson(Source::Reason("Called us"), "ben@example.org");
    Check(Has(portal.Last().body, "Called us") && Has(portal.Last().body, "ben@example.org"), "opened with a reason");
    const Result<Person> bare = portal.Make(R"({"id": "6", "email": "ben@example.org", "may": []})").OpenPerson(Source::Order("x"));
    Check(bare && !bare.Value().showsOrders && !bare.Value().showsConversations && !bare.Value().removal, "a part that is not open is not there, which is not the same as empty");

    portal.Make(kPerson).SetStorage("6", Source::Conversation(2), "amount", "A school", "50", "2027-12-31");
    Check(portal.Last().url == kPortal + "/v1/support/people/6/storage" && Has(portal.Last().body, "\"amount\"") && Has(portal.Last().body, "50") && Has(portal.Last().body, "2027-12-31"),
          "an amount of storage");
    portal.Make(kPerson).AskFactorOff("6", Source::Conversation(2), "123 456");
    Check(portal.Last().url == kPortal + "/v1/support/people/6/factor" && Has(portal.Last().body, "code"), "a lost second factor");

    const Result<std::vector<FactorRemoval>> factors = portal.Make(kFactors).Factors();
    Check(factors && factors.Value().size() == 1 && factors.Value()[0].email == "ben@example.org" && factors.Value()[0].confirmedBy == "Sue Lind", "the removals");
    Check(static_cast<bool>(portal.Make("{}").ConfirmFactor(1, "0001-0002")) && portal.Last().url == kPortal + "/v1/support/factors/1/confirm", "one confirmed");
}

// ----- orders -----

static void TestOrders() {
    FakePortal portal;
    const Result<OrderPage> page = portal.Make(kOrders).Orders("paid", 50, 25);
    Check(page && page.Value().rows.size() == 1 && page.Value().total == 3 && page.Value().states.size() == 3 && page.Value().states[2].first == "paid", "a page of orders");
    Check(Has(portal.Last().url, "state=paid") && Has(portal.Last().url, "offset=50") && Has(portal.Last().url, "limit=25"), "the page that was asked for");

    const Result<Order> order = portal.Make(kOrder).GetOrder("ab57f6ee767c43169d1a709005037363");
    Check(order && order.Value().left == "89.00" && !order.Value().limit && order.Value().May("decide"), "an order somebody without a limit decides on");
    Check(order.Value().payments.size() == 1 && order.Value().payments[0].kind == "sale" && order.Value().payments[0].receiptNo == 2, "its payments");
    Check(order.Value().request && order.Value().request->note == "Charged twice by mistake, says the bank" && !order.Value().request->yours, "the refund that was asked for");
    Check(order.Value().history.size() == 1 && order.Value().history[0].detail.size() == 3, "its history");

    Refund refund;
    refund.amount = "19.00";
    refund.note = "Does not start";
    refund.once = "0123456789abcdef";
    refund.code = "123456";
    refund.from = Source::Conversation(1);
    const Result<RefundDone> asked = portal.Make(std::string(R"({"state": "asked", "order": )") + kOrder + "}").GiveBack("ab57", refund);
    Check(asked && !asked.Value().made && asked.Value().order.request.has_value(), "above the limit it is asked for, not made");
    Check(portal.Last().url == kPortal + "/v1/support/orders/ab57/refund" && Has(portal.Last().body, "0123456789abcdef") && !Has(portal.Last().body, "revoke"),
          "what says that a repeat is the same click; the licence as the store does it");
    refund.revoke = false;
    const Result<RefundDone> made = portal.Make(std::string(R"({"state": "made", "order": )") + kOrder + "}").GiveBack("ab57", refund);
    Check(made && made.Value().made && Has(portal.Last().body, "revoke"), "made; the licence stays when that was said");

    const Result<std::vector<RefundRequest>> requests = portal.Make(kRequests).RefundRequests();
    Check(requests && requests.Value().size() == 1 && requests.Value()[0].askedBy == "Sam Porter" && !requests.Value()[0].revoke, "the refunds that wait");
    std::string keeps = kRequests;
    keeps.replace(keeps.find("\"revoke\": null"), 14, "\"revoke\": false");
    const Result<std::vector<RefundRequest>> kept = portal.Make(keeps).RefundRequests();
    Check(kept && kept.Value()[0].revoke == false, "whoever decides reads that the licence stays");
    portal.Make(kOrder).DecideRefund(1, false, "Already given back", "");
    Check(portal.Last().url == kPortal + "/v1/support/refunds/1/decide" && Has(portal.Last().body, "false") && Has(portal.Last().body, "Already given back"), "one declined");

    portal.reply = {404, R"({"error": "no_such_order", "error_description": "There is no such order"})", ""};
    const Result<Order> none = Portal(kPortal, "the-session", portal.Call()).GetOrder("../me");
    Check(!none && none.error.status == 404 && none.error.code == "no_such_order" && none.error.message == "There is no such order", "a refusal, in the portal's words");
    Check(!Has(portal.Last().url, "../"), "a number somebody typed leads nowhere else");
    portal.reply = {0, "", "no route to host"};
    Check(!Portal(kPortal, "the-session", portal.Call()).GetOrder("1"), "no answer is an error");
    portal.reply = {200, "<html>", ""};
    Check(!Portal(kPortal, "the-session", portal.Call()).GetOrder("1"), "and so is a page in the service's place");
}

// ----- reports -----

static void TestReports() {
    FakePortal portal;
    const Result<Page<ReportRow>> page = portal.Make(kReports).Reports("open");
    Check(page && page.Value().total == 1 && page.Value().rows[0].targetName == "Nord Notes" && page.Value().rows[0].about == "app", "the open reports");
    const Result<Report> review = portal.Make(kReview).GetReport(1);
    Check(review && review.Value().review && !review.Value().app && review.Value().review->rating == 1 && !review.Value().review->removedAt.empty(), "a report of a review");
    Check(review.Value().review->mayChange && !review.Value().mayDecide && review.Value().outcome == "We removed it. Thank you.", "it is decided, and the review can be shown again");
    const Result<Report> app = portal.Make(kApp).GetReport(2);
    Check(app && app.Value().app && app.Value().app->mayChange && !app.Value().app->suspended && app.Value().mayDecide && app.Value().reporter.empty(), "a report of an app");
    portal.Make(kApp).DecideReport(2, true, "True", "We took it off.");
    Check(portal.Last().url == kPortal + "/v1/support/reports/2/decide" && Has(portal.Last().body, "resolve") && Has(portal.Last().body, "We took it off."), "decided");
    portal.Make("{}").SetAppSuspended("org.nord.notes", true, "It steals");
    Check(portal.Last().url == kPortal + "/v1/support/apps/org.nord.notes/suspend", "an app suspended");

    // A shared file by its address as somebody reports it, or by the word alone.
    for (const char* link : {"https://store.ultraos.example/s/Abc-123/?dl=1", "https://store.ultraos.example/s/Abc-123", "Abc-123"}) {
        portal.Make("{}").SetSharedStopped(link, true, "Malware");
        Check(portal.Last().url == kPortal + "/v1/support/shared/stop" && Has(portal.Last().body, "\"Abc-123\""), std::string("the word of ") + link);
    }
}

// ----- the conversations, which are the feedback service's -----

static void TestTheConversations() {
    Check(Portal::FeedbackUrl(kPortal) == kPortal + "/feedback" && Portal::FeedbackUrl(kPortal + "/") == kPortal + "/feedback", "the service is the portal's");
    FakePortal portal;
    const auto talk = [&portal](const std::string& body) {
        portal.reply = {200, body, ""};
        return UltraFeedback::AdminClient(Portal::FeedbackUrl(kPortal), "the-session", portal.Call());
    };
    const auto item = talk(R"({"id": 2, "kind": "support", "title": "I lost my phone", "status": "in_progress", "author_name": "Guest", "private": true,
        "help": {"channel": "page", "about": {"kind": "account", "id": "", "title": ""}, "waiting_for_you": false, "continues": 7, "solved_at": "", "closed": false, "trust": "address",
                 "email": "ben@example.org", "waiting_since": "2027-01-01T18:32:53Z", "opened": {"name": "Sue Lind", "since": "2027-01-01T18:40:00Z"}},
        "entries": [{"id": 5, "kind": "comment", "author_name": "Sue Lind", "staff": true, "body": "Hello", "created_at": "2027-01-01T18:37:12Z"}]})").GetItem(2);
    Check(item && item.Value().kind == UltraFeedback::kHelp && item.Value().help, "a question to the team");
    if (item && item.Value().help) {
        const UltraFeedback::Help& help = *item.Value().help;
        Check(help.trust == "address" && help.email == "ben@example.org" && help.aboutKind == "account" && help.continues == 7 && help.openedBy == "Sue Lind", "who is talking, about what, and who reads it");
    }
    const Result<std::string> open = talk(R"({"opened": {"name": "Sam Porter", "since": "2027-01-01T18:37:10Z"}})").Open(2);
    Check(open && open.Value() == "Sam Porter" && Has(portal.Last().url, "/feedback/v1/admin/items/2/open"), "who has it open already");
    portal.reply = {409, R"({"error": "answered_meanwhile", "error_description": "Sue Lind wrote here meanwhile: read it first"})", ""};
    const auto late = UltraFeedback::AdminClient(Portal::FeedbackUrl(kPortal), "the-session", portal.Call()).AddComment(2, "Hello Ben", false, "", 0);
    Check(!late && late.error.code == "answered_meanwhile" && Has(portal.Last().body, "\"after\""), "an answer says what it has read, and one that came too late is told");
    talk("{}").AddComment(2, "For us", true);
    Check(!Has(portal.Last().body, "\"after\""), "a note says nothing of the kind");
}

// UltraFeedback's side: a question is sent with what it is about, and the
// page in the browser is found beside the service.
static void TestAskingTheTeam() {
    FakePortal portal;
    portal.reply = {200, R"({"id": 11, "kind": "support", "title": "How do I end the subscription", "status": "new", "private": true,
        "help": {"channel": "app", "about": {"kind": "order", "id": "k3", "title": "Nord Notes, 2026-12-20"}, "waiting_for_you": false, "continues": 7, "solved_at": null}})", ""};
    const UltraFeedback::Client client(Portal::FeedbackUrl(kPortal), portal.Call());
    UltraFeedback::NewItem question;
    question.kind = UltraFeedback::kHelp;
    question.title = "How do I end the subscription";
    question.body = "I do not need it any more.";
    question.about = "order:k3";
    question.continues = 7;
    const auto sent = client.AddItem("the-token", question);
    Check(sent && sent.Value().help && sent.Value().help->About() == "order:k3" && sent.Value().help->aboutTitle == "Nord Notes, 2026-12-20", "what a question is about comes back as it was asked");
    Check(Has(portal.Last().body, R"("about":"order:k3")") && Has(portal.Last().body, R"("continues":7)"), "a question names what it is about and what it goes on with");
    question.kind = "error";
    client.AddItem("the-token", question);
    Check(!Has(portal.Last().body, "about") && !Has(portal.Last().body, "continues"), "a public report names neither");
    portal.reply = {200, R"({"answers": [{"id": "help-subscription", "text": "A subscription ends with the month you paid for."}]})", ""};
    const auto answers = client.Answers("End the subscription", "de");
    Check(answers && answers.Value().size() == 1 && answers.Value()[0].id == "help-subscription" && portal.Last().method == "POST" && Has(portal.Last().url, "/feedback/v1/help/answers"), "the answers that may fit");
    Check(portal.Last().authorization.empty(), "a question looked up before it is sent says nothing of who asks");
    Check(UltraFeedback::HelpPageUrl("https://store.ultraos.example/feedback/", "order:k3") == "https://store.ultraos.example/help/?about=order%3Ak3", "the help page beside the service");
    Check(UltraFeedback::HelpPageUrl("http://127.0.0.1:8080") == "http://127.0.0.1:8080/help/", "a service at the root");
    Check(UltraFeedback::Help{}.About().empty(), "a question about nothing in particular");
}

// A sign-in is sent to an https:// address or to this machine, and nowhere else.
static void TestWhereASignInGoes() {
    FakePortal portal;
    portal.reply = {200, R"({"id": "5"})", ""};
    for (const char* unsafe : {"http://store.ultraos.example", "http://127.0.0.1.evil.example", "http://localhost.evil.example", "ftp://store.ultraos.example", "store.ultraos.example", ""}) {
        const auto me = Portal(unsafe, "secret", portal.Call()).Me();
        const auto items = UltraFeedback::AdminClient(unsafe, "secret", portal.Call()).Products();
        const auto mine = UltraFeedback::Client(unsafe, portal.Call()).AddComment("secret", 5, "Hello");
        const auto in = UltraFeedback::AdminClient::SignIn(unsafe, "sam@example.org", "a password", {}, portal.Call());
        Check(!me && me.error.code == "address" && !items && items.error.code == "address" && !mine && mine.error.code == "address" && !in && in.error.code == "address",
              std::string("nothing is sent to ") + unsafe);
    }
    Check(!UltraFeedback::AdminClient::SignOut("http://store.ultraos.example", "secret", portal.Call()), "nor the end of a session");
    Check(portal.asked.empty(), "nobody was asked");
    for (const char* safe : {"https://store.ultraos.example", "http://127.0.0.1:8124", "http://localhost:8124"})
        Check(static_cast<bool>(Portal(safe, "secret", portal.Call()).Me()), std::string("asked: ") + safe);
    Check(UltraFeedback::FullAddress("store.ultraos.example") == "https://store.ultraos.example", "an address without its scheme");
    Check(UltraFeedback::FullAddress("127.0.0.1:8124") == "http://127.0.0.1:8124" && UltraFeedback::FullAddress("http://a.example") == "http://a.example" && UltraFeedback::FullAddress("").empty(),
          "this machine, one with its scheme, and none");
}

// What a colleague has is neither listed as mine nor taken from them unseen.
static void TestWhoHasIt() {
    FakePortal portal;
    portal.reply = {200, R"({"items": [], "total": 0})", ""};
    const UltraFeedback::AdminClient talk(Portal::FeedbackUrl(kPortal), "secret", portal.Call());
    UltraFeedback::AdminListing asked;
    asked.byAssignee = true;
    asked.assignee = "Sam P";
    talk.Items(asked);
    Check(Has(portal.Last().url, "assignee=Sam%20P") && !Has(portal.Last().url, "or_nobody"), "only mine");
    asked.orNobody = true;
    talk.Items(asked);
    Check(Has(portal.Last().url, "or_nobody=1"), "mine and nobody's");
    UltraFeedback::ItemChange change;
    change.assigneeWas = "Sue";
    Check(change.Empty(), "who had it is no change");
    change.status = "new";
    talk.Update(5, change);
    Check(!Has(portal.Last().body, "assignee"), "nor is it said beside another one");
    change.assignee = "Sam P";
    talk.Update(5, change);
    Check(Has(portal.Last().body, R"("assignee_was":"Sue")") && Has(portal.Last().body, R"("assignee":"Sam P")"), "taken from whom it was read of");
}

// The standard replies and the numbers of the feedback service, with the questions to the team.
static void TestTheFeedbackService() {
    FakePortal portal;
    UltraFeedback::AdminClient talk(kPortal + "/feedback", "secret", portal.Call());
    portal.reply = {200, R"({"replies": [
        {"id": "accepted", "title": "Accepted", "body": "Thank you, {name}", "status": "accepted", "kinds": [], "position": 0, "texts": {"de": "Danke, {name}"}, "shown": false},
        {"id": "help-password", "title": "Help: password", "body": "Choose Forgotten password.", "status": "solved", "kinds": ["support"], "position": 1000, "texts": {}, "shown": true}]})", ""};
    const auto replies = talk.Replies(true);
    Check(portal.Asked("GET", "/feedback/v1/admin/replies?help=1") && replies && replies.Value().size() == 2, "the replies, Help's too");
    if (!replies || replies.Value().size() != 2) return;
    const UltraFeedback::StandardReply &accepted = replies.Value()[0], &password = replies.Value()[1];
    Check(!accepted.shown && password.shown, "which of them is offered before a question is sent");
    Check(accepted.For("error") && accepted.For("inquiry") && !accepted.For(UltraFeedback::kHelp), "one for every kind is not one for Help, whose statuses are its own");
    Check(password.For(UltraFeedback::kHelp) && !password.For("error"), "one for Help is for nothing else");

    portal.reply = {200, R"({"id": "help-password", "shown": true})", ""};
    talk.PutReply(password);
    Check(Has(portal.Last().body, R"("shown":true)") && Has(portal.Last().body, R"("kinds":["support"])"), "it is still offered when its text was changed");
    talk.PutReply(accepted);
    Check(Has(portal.Last().body, R"("shown":false)"), "and the other one is not");

    portal.reply = {200, R"({"items": 9, "open": 4, "unassigned": 2, "new_week": 3, "by_kind": {"error": 5, "support": 4}, "open_by_kind": {"error": 1, "support": 3},
                          "by_status": {"new": 4, "solved": 1, "shipped": 4}, "by_product": [{"product": "app.texter", "open": 1}]})", ""};
    const auto numbers = talk.GetStats(true);
    Check(portal.Asked("GET", "/feedback/v1/admin/stats?help=1") && numbers && numbers.Value().open == 4 && numbers.Value().newThisWeek == 3, "the numbers, with Help in them");
    if (!numbers) return;
    int open = 0, byStatus = 0;
    for (const auto& kind : numbers.Value().openByKind) open += kind.second;
    for (const auto& status : numbers.Value().byStatus) byStatus += status.second;
    Check(numbers.Value().openByKind.front().first == UltraFeedback::kHelp && open == 4, "the open ones of every kind are all that are open");
    Check(byStatus == 9, "every status is counted, Solved too");
    talk.GetStats();
    Check(portal.Asked("GET", "/feedback/v1/admin/stats"), "and without it when it is not asked for");
}

int main() {
    TestWhoHasIt();
    TestWhereASignInGoes();
    TestWhoAndWhatWaits();
    TestPeople();
    TestOrders();
    TestReports();
    TestTheConversations();
    TestAskingTheTeam();
    TestTheFeedbackService();
    std::printf("%d checks, %d failed\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
