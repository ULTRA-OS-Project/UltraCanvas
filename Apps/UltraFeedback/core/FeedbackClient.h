// Apps/UltraFeedback/core/FeedbackClient.h
// The client side of UltraFeedback - what the people using ULTRA OS tell the
// project: error reports, feature wishes, proposals for more apps and
// services, inquiries about programming work. The service is part of the
// UltraStore portal (Server/UltraStorePortal, its README's "Feedback", under
// <store root>/feedback/); this is what the UltraFeedback app and
// UltraAdminSupport both speak to it with.
//
// The public board is read by anyone: every call that only reads takes a
// token that may be empty. Writing, voting and commenting take the token of
// the person's UltraAccount session (Apps/UltraAccount/core), which every
// application on the machine shares.
//
// The HTTP call is UltraAccount's (a function the caller may hand in), so a
// test answers from a map and nothing here touches the network in a test.
//
// Author: UltraCanvas Framework / ULTRA OS
#pragma once
#ifndef ULTRAFEEDBACK_FEEDBACKCLIENT_H
#define ULTRAFEEDBACK_FEEDBACKCLIENT_H

#include "UltraAccountClient.h"

#include <cstdint>
#include <optional>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace UltraFeedback {

using UltraAccount::Done;
using UltraAccount::Error;
using UltraAccount::HttpCall;
using UltraAccount::HttpReply;
using UltraAccount::Result;

// The feedback service the project runs.
inline constexpr const char* kDefaultServiceUrl = "https://store.ultraos.eu/feedback";
// The folder under the platform's application data root that holds the
// last product list the service sent.
inline constexpr const char* kDataFolderName = "UltraFeedback";
// The product id of "none of these": the form then asks for a name.
inline constexpr const char* kOtherProduct = "other";
// The kind of a question to the team: one conversation between the person
// and the team, never on the board, in a search or in a vote. Not one of
// Kinds(), which are what the board knows.
inline constexpr const char* kHelp = "support";

// What an item can be about: an app, the framework or one of its libraries.
struct Product {
    std::string id;            // "app.texter", "lib.ultranet"
    std::string name;
    std::string kind;          // "app" or "library"
    std::string description;
    std::string icon;          // the name of its picture under media/appicon, or empty
    std::vector<std::string> components;   // the parts a report can name; the framework has some
    // For the team (AdminClient::Products): not offered in the form, no
    // longer shipped, and who new items about it go to.
    bool internal = false;
    bool retired = false;
    std::string assignee;
};

// One entry of an item's thread.
struct Entry {
    int64_t id = 0;
    std::string kind;          // "comment", "status" (the body is the new status), or for the team "note"
    std::string authorName;
    std::string body;
    std::string createdAt;
    bool staff = false;        // written by the team
    bool own = false;          // written by the person asking
};

struct Attachment {
    int64_t id = 0;
    std::string name;
    int64_t size = 0;
    bool readable = false;     // whether whoever asked may fetch it: its sender and the team
};

// What is beside a question to the team (an item of the kind kHelp).
struct Help {
    std::string channel;                       // "app", "page", "mail", "team": where it was asked, or that the team wrote first
    std::string mailbox;                       // of a mail: which one it came to, "support", "abuse", ...
    std::string aboutKind, aboutId, aboutTitle;   // "order", its number, "UltraPaint, 2027-01-02"; each may be empty
    // As it is asked for: "order:k3...", "storage", "".
    std::string About() const { return aboutId.empty() ? aboutKind : aboutKind + ":" + aboutId; }
    bool waitingForYou = false;                // the team asked, or wrote first
    int64_t continues = 0;                     // the solved one this goes on with
    std::string solvedAt;
    // For the team: who is talking - "account", "address" or "nothing" -,
    // the address they proved (who opens people reads it), since when it
    // waits, and who else has it open now.
    std::string trust, email, waitingSince, openedBy, openedSince;
    bool closed = false;                       // what it is about is of a part the reader's roles do not open
};

struct Item {
    int64_t id = 0;
    std::string kind;          // "error", "feature", "proposal", "inquiry", or kHelp
    std::string product, productOther, component;
    std::string title, body;
    std::vector<std::pair<std::string, std::string>> fields;   // the form's own questions, by name
    std::string status, releaseTarget, authorName, createdAt, updatedAt;
    int64_t duplicateOf = 0;
    int votes = 0;
    int comments = 0;
    int unread = 0;            // entries others wrote since the person last read it
    bool isPrivate = false;
    bool own = false;
    bool voted = false;
    bool following = false;
    std::vector<Entry> entries;            // filled by GetItem
    std::vector<Attachment> attachments;   // filled by GetItem
    // For the team (AdminClient): how urgent, whose it is, who sent it.
    std::string priority, assignee, authorId;
    std::string language;                  // the language the sender's app spoke: "de", "pt-BR"; "" unknown
    std::optional<Help> help;              // of a question to the team

    std::string Field(const std::string& name) const;
};

struct ItemPage {
    std::vector<Item> items;
    int total = 0;
    int unread = 0;            // over the whole list (the person's own items)
};

struct Roadmap {
    std::vector<Item> planned, inProgress, shipped;
};

// What the board is asked for.
struct Listing {
    std::string kind, product, status, query;
    std::string sort = "top";  // "top", "new", "active"
    int offset = 0;
    int limit = 50;
};

// A form, filled in.
struct NewItem {
    std::string kind, product, productOther, component, title, body;
    std::vector<std::pair<std::string, std::string>> fields;
    bool isPrivate = false;
    std::string language;      // the language the app speaks, for the team's answer
    // Of a question to the team: what it is about ("storage", "account",
    // "order:<its number>", "decision:app:<id>"), and the solved one it goes on with.
    std::string about;
    int64_t continues = 0;
};

// A text of the team's that may answer a question before it is sent.
struct FittingAnswer {
    std::string id, text;
};

// The help page in the browser, which answers without an account too:
// "<the store>/help/?about=order:..." beside "<the store>/feedback".
std::string HelpPageUrl(const std::string& serviceUrl, const std::string& about = {});

struct Person {
    std::string id, name;
    bool mail = true;          // whether the team's answers are also mailed to them
};

// The kinds the board knows, in the order the form offers them, and the statuses a kind of
// item goes through. The service's own lists (feedback/constants.py); the texts a person
// reads for them are the window's.
const std::vector<std::string>& Kinds();
const std::vector<std::string>& BoardStatuses();

class Client {
public:
    explicit Client(std::string serviceUrl = kDefaultServiceUrl, HttpCall call = UltraAccount::UltraNetCall());

    const std::string& Url() const { return url_; }

    // ----- anyone; a token, when there is one, adds `voted`, `following`, `own` -----
    Result<std::vector<Product>> Products() const;
    Result<ItemPage> Items(const Listing& listing, const std::string& token = {}) const;
    // The public items a new title resembles, before a person writes the same again.
    Result<std::vector<Item>> Similar(const std::string& title, const std::string& kind = {}) const;
    // What the team has answered already to questions like this one, in that
    // language where there is a text in it; empty when nothing fits.
    Result<std::vector<FittingAnswer>> Answers(const std::string& question, const std::string& language = {}) const;
    Result<Item> GetItem(int64_t id, const std::string& token = {}) const;
    Result<Roadmap> GetRoadmap() const;

    // ----- signed in -----
    Result<Person> Me(const std::string& token) const;
    // Whether the team's answers are also sent to the account's email address.
    Result<Person> SetMail(const std::string& token, bool on) const;
    Result<Item> AddItem(const std::string& token, const NewItem& item) const;
    Result<ItemPage> MyItems(const std::string& token) const;
    Result<ItemPage> Following(const std::string& token) const;
    Result<Entry> AddComment(const std::string& token, int64_t id, const std::string& body) const;
    // The item's votes after the change.
    Result<int> SetVote(const std::string& token, int64_t id, bool on) const;
    Result<Done> SetFollow(const std::string& token, int64_t id, bool on) const;
    Result<Done> MarkSeen(const std::string& token, int64_t id) const;
    // A file on one's own item (a screenshot, a log), and one fetched back.
    Result<Attachment> AddAttachment(const std::string& token, int64_t id, const std::string& name,
                                     const std::vector<uint8_t>& bytes) const;
    Result<std::vector<uint8_t>> GetAttachment(const std::string& token, int64_t id, int64_t attachmentId) const;

private:
    Result<std::string> Ask(const std::string& method, const std::string& path, const std::string& token,
                            const std::string& jsonBody = {}) const;

    std::string url_;
    HttpCall call_;
};

// ===========================================================================
// The team's side (UltraAdminSupport)
// ===========================================================================
// The priorities an item can have, the lowest first; "" is none set.
const std::vector<std::string>& Priorities();
// The statuses an item of that kind goes through, in order.
const std::vector<std::string>& StatusesOf(const std::string& kind);
// Every status there is, each once.
const std::vector<std::string>& AllStatuses();
// Whether nothing more happens to an item in that status.
bool IsClosed(const std::string& status);

// What the sign-in at the operator accounts' service answers.
struct StaffSession {
    std::string token, name, role;
    int hours = 0;
};

// What the team's list is asked for.
struct AdminListing {
    Listing listing;           // sort also takes "old"
    bool byAssignee = false;   // only the items of `assignee` ("" is nobody's)
    std::string assignee;
    bool orNobody = false;     // with `byAssignee`: nobody's too
    bool help = false;         // the questions to the team too, which the service names only to who asks
    std::string mailbox;       // only what came by mail into this one
};

// An address of the store's whose mails become conversations.
struct Mailbox {
    std::string name, address;      // "abuse", "abuse@ultraos.eu"
    std::string readAt, trouble;    // when it was read last, and what is wrong with it, or nothing
};

// What to change on an item; a field left unset stays.
struct ItemChange {
    std::optional<std::string> status, priority, assignee, releaseTarget, kind, product, productOther, component, title;
    std::optional<bool> isPrivate;
    // With `assignee`: who had it when it was read. Somebody else who took it
    // since keeps it ("assigned_meanwhile").
    std::optional<std::string> assigneeWas;
    bool Empty() const {
        return !status && !priority && !assignee && !releaseTarget && !kind && !product && !productOther && !component && !title && !isPrivate;
    }
};

// A text the team sends with one click, and the status the item takes with
// it. In the text {name} is the sender's name, {title} the item's title and
// {product} what it is about.
struct StandardReply {
    std::string id;                    // "bug-verified": lower-case letters, digits, hyphens
    std::string title;                 // what the team picks it by
    std::string body;                  // what the sender reads
    std::string status;                // the status set with it, or empty: left as it is
    std::vector<std::string> kinds;    // the kinds of item it is for; empty: every kind but the questions to the team
    int position = 0;
    bool shown = false;                // offered to a person whose question has its words, before they send it
    std::map<std::string, std::string> texts;   // the body in other languages, by language tag; `body` is the English
    bool For(const std::string& kind) const;
    // The language the text for `language` is in: that one, its base
    // ("de-AT": "de"), or "en" when there is neither.
    std::string LanguageFor(const std::string& language) const;
    const std::string& Text(const std::string& language) const;   // `body` for "en" and for what there is no text in
    // The text in the sender's language, {name}, {title} and {product} filled in.
    std::string Filled(const std::string& language, const std::string& name, const std::string& title, const std::string& product) const;
};

struct ProductCount {
    std::string product;
    int open = 0;
};

struct Stats {
    int items = 0, open = 0, unassigned = 0, newThisWeek = 0;
    std::vector<std::pair<std::string, int>> byKind, openByKind, byStatus;   // in the kinds' and the statuses' own order
    std::vector<ProductCount> byProduct;                                      // the most open items first
};

// A sign-in goes to an https:// address or to this machine: the refusal of
// any other, and an address as it was typed made one - https:// where there
// is no scheme.
std::optional<Error> RefuseAddress(const std::string& url);
std::string FullAddress(const std::string& typed);

class AdminClient {
public:
    AdminClient(std::string serviceUrl, std::string token, HttpCall call = UltraAccount::UltraNetCall());

    const std::string& Url() const { return url_; }

    // The sign-in of an operator's account at the UltraStore portal, which
    // keeps the accounts (`signInUrl` is the portal's root; POST
    // /v1/operators/signin, Server/UltraStorePortal, api/operators.py):
    // `code` is the authenticator's six digits or a recovery code when the
    // account has a second factor - without one the error's code is
    // "two_factor_required".
    static Result<StaffSession> SignIn(const std::string& signInUrl, const std::string& email, const std::string& password,
                                       const std::string& code = {}, const HttpCall& call = UltraAccount::UltraNetCall());
    // The end of that session at the portal (POST /v1/operators/signout,
    // the session as the bearer): the token is good on no machine
    // afterwards. The value says whether a session ended - false for a
    // token that is none (the service's static staff token) or one already
    // over.
    static Result<bool> SignOut(const std::string& signInUrl, const std::string& token,
                                const HttpCall& call = UltraAccount::UltraNetCall());

    Result<ItemPage> Items(const AdminListing& listing) const;
    Result<Item> GetItem(int64_t id) const;
    Result<Item> Update(int64_t id, const ItemChange& change) const;
    // An answer the sender reads, or a note only the team does.
    // `status`, when given, is set with it - a standard reply's.
    // `after`, when given, is the last entry the writer has read: an
    // answer somebody else gave since refuses this one ("answered_meanwhile").
    Result<Entry> AddComment(int64_t id, const std::string& body, bool internal, const std::string& status = {}, int64_t after = -1) const;
    // A question to the team is looked at by somebody who may answer: the
    // others are told. Answers whose it is open at already, or "".
    Result<std::string> Open(int64_t id) const;
    // The team writes first, to an account it has open.
    Result<Item> Begin(const std::string& account, const std::string& title, const std::string& body, const std::string& about = {}) const;
    // The standard replies, in the team's order; `help`: those for
    // questions to the team too.
    Result<std::vector<StandardReply>> Replies(bool help = false) const;
    Result<StandardReply> PutReply(const StandardReply& reply) const;
    Result<Done> DeleteReply(const std::string& id) const;
    // `id` becomes a duplicate of `into`, which takes its votes and
    // followers; the answer is `into`.
    Result<Item> Merge(int64_t id, int64_t into) const;
    // The item mailed to a colleague who answers its sender by email; it
    // becomes "forwarded". The error's code is "no_mail" where the service
    // has no mail server.
    Result<Item> Forward(int64_t id, const std::string& to, const std::string& note) const;
    // The mailboxes that are read; none where the service has none.
    Result<std::vector<Mailbox>> Mailboxes() const;
    // Every product, the internal and the retired ones too.
    Result<std::vector<Product>> Products() const;
    Result<Product> PutProduct(const Product& product) const;
    // `help`: the questions to the team are counted too.
    Result<Stats> GetStats(bool help = false) const;
    // A file a sender attached.
    Result<std::vector<uint8_t>> GetAttachment(int64_t id, int64_t attachmentId) const;

private:
    Result<std::string> Ask(const std::string& method, const std::string& path, const std::string& jsonBody = {}) const;

    std::string url_, token_;
    HttpCall call_;
};

// What one of the team's applications keeps between runs, in its data folder
// (<data>/UltraAdminSupport/settings.json, the user's alone: the token acts
// for the team).
struct AdminSettings {
    std::string url = kDefaultServiceUrl;                              // the feedback service
    std::string signInUrl = "https://store.ultraos.eu";                // the portal's root: where an operator's account signs in
    std::string token;                                                 // an operator's session
    std::string email;                                                 // the account last signed in with, to fill the form

    static std::string DefaultPath(const std::string& application);
    static AdminSettings Load(const std::string& pathUtf8);
    bool Save(const std::string& pathUtf8) const;
};

// ----- the product list a form starts with -----
// The list this build was made with (the portal's feedback/products.json,
// without the internal tools): what the form offers before
// the service has answered, and when it cannot be reached.
std::vector<Product> BuiltInProducts();
// The list the service last sent, kept in the application's data folder;
// empty when there is none yet.
std::vector<Product> CachedProducts();
void SaveProductCache(const std::vector<Product>& products);
// The product of that id, or nullptr.
const Product* FindProduct(const std::vector<Product>& products, const std::string& id);

} // namespace UltraFeedback

#endif // ULTRAFEEDBACK_FEEDBACKCLIENT_H
