// Apps/UltraFeedback/core/FeedbackClient.h
// The client side of UltraFeedback - what the people using ULTRA OS tell the
// project: error reports, feature wishes, proposals for more apps and
// services, inquiries about programming work. The service is
// Server/UltraFeedback (its README); this is what the UltraFeedback app and
// UltraFeedback Admin both speak to it with.
//
// The public board is read by anyone: every call that only reads takes a
// token that may be empty. Writing, voting and commenting take the token of
// the person's UltraAccount session (Apps/UltraAccount/core), which every
// application on the machine shares.
//
// The HTTP call is UltraAccount's (a function the caller may hand in), so a
// test answers from a map and nothing here touches the network in a test.
//
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once
#ifndef ULTRAFEEDBACK_FEEDBACKCLIENT_H
#define ULTRAFEEDBACK_FEEDBACKCLIENT_H

#include "UltraAccountClient.h"

#include <cstdint>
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

// What an item can be about: an app, the framework or one of its libraries.
struct Product {
    std::string id;            // "app.texter", "lib.ultranet"
    std::string name;
    std::string kind;          // "app" or "library"
    std::string description;
    std::string icon;          // the name of its picture under media/appicon, or empty
    std::vector<std::string> components;   // the parts a report can name; the framework has some
};

// One entry of an item's thread.
struct Entry {
    int64_t id = 0;
    std::string kind;          // "comment", or "status" (the body is the new status)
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
};

struct Item {
    int64_t id = 0;
    std::string kind;          // "error", "feature", "proposal", "inquiry"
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
};

struct Person {
    std::string id, name;
};

// The kinds, in the order the form offers them, and the statuses a kind of
// item goes through. The service's own lists (store.py); the texts a person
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
    Result<Item> GetItem(int64_t id, const std::string& token = {}) const;
    Result<Roadmap> GetRoadmap() const;

    // ----- signed in -----
    Result<Person> Me(const std::string& token) const;
    Result<Item> AddItem(const std::string& token, const NewItem& item) const;
    Result<ItemPage> MyItems(const std::string& token) const;
    Result<ItemPage> Following(const std::string& token) const;
    Result<Entry> AddComment(const std::string& token, int64_t id, const std::string& body) const;
    // The item's votes after the change.
    Result<int> SetVote(const std::string& token, int64_t id, bool on) const;
    Result<Done> SetFollow(const std::string& token, int64_t id, bool on) const;
    Result<Done> MarkSeen(const std::string& token, int64_t id) const;

private:
    Result<std::string> Ask(const std::string& method, const std::string& path, const std::string& token,
                            const std::string& jsonBody = {}) const;

    std::string url_;
    HttpCall call_;
};

// ----- the product list a form starts with -----
// The list this build was made with (Server/UltraFeedback/ultrafeedback/
// products.json, without the internal tools): what the form offers before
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
