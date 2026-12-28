// Apps/UltraStoreAdmin/core/PortalQueue.h
// What waits for the operator at the UltraStore portal: advertisements to
// confirm, releases of apps to review, new products of the shops, publishers
// and affiliates who applied, problems reported (Server/UltraStorePortal,
// its README's "What waits for the operator"). The program asks for it with
// an operator's session and warns; each entry names the portal's page where
// it is decided - nothing is decided from here.
//
// The HTTP call is UltraStore's (a function the caller may hand in), so a
// test answers from a map and nothing here touches the network in a test.
//
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "Purchase.h"          // UltraStore::HttpCall, UltraNetHttpCall
#include "UltraStoreTypes.h"

#include <functional>
#include <set>
#include <string>
#include <vector>

namespace UltraStoreAdmin {

// The portal the project runs.
inline constexpr const char* kDefaultPortalUrl = "https://store.ultraos.eu";

// One thing that waits. `id` stays the same while it waits and is another
// when it is sent again; `since` is ISO 8601 in UTC.
struct WaitingItem {
    std::string id, title, by, since, url;
};
struct WaitingGroup {
    std::string kind;          // "ads", "apps", "products", "publishers", "affiliates", "reports"; a newer portal may name more
    std::string name;          // the portal's own name for it, English
    int count = 0;             // how many wait; `items` holds the first of them, the longest waiting first
    std::string oldest;        // since when the first one waits; "" when none does
    bool yours = false;        // the signed-in operator's role decides on these
    std::string url;           // the portal's page that lists them
    std::vector<WaitingItem> items;
};
// What the operator should know and no entry stands for: no advertising policy in force ("policy").
struct WaitingNotice {
    std::string kind, text, url;
};
struct WaitingList {
    int count = 0;             // all of it
    std::string url;           // the portal's review queue
    std::vector<WaitingGroup> groups;
    std::vector<WaitingNotice> notices;
    // What the signed-in operator decides on.
    int Yours() const;
};
// The portal's answer to GET /v1/operators/waiting; ParseError when it is none.
UltraStore::Result<WaitingList> ParseWaiting(const std::string& json);

// The entries of the operator's own groups that `told` does not hold, the
// portal's order kept; `told` afterwards holds what waits now, so an entry
// that was decided and is sent again counts as new.
std::vector<WaitingItem> NewSince(const WaitingList& list, std::set<std::string>& told);

// Whole days from an ISO 8601 UTC time to `today` ("YYYY-MM-DD"); 0 for a
// time that does not read or lies ahead.
int DaysWaiting(const std::string& since, const std::string& today);

// An operator's session at the portal.
struct PortalSession {
    std::string token, name, role;
    int hours = 0;             // how long it is good for
};

class PortalClient {
public:
    // The call for a bearer token; "" sends none.
    using Connect = std::function<UltraStore::HttpCall(const std::string& bearerToken)>;

    explicit PortalClient(std::string url, std::string token = {}, Connect connect = UltraStore::UltraNetHttpCall);

    // POST /v1/operators/signin: the operator's account at the portal.
    // `code` is the authenticator's six digits or a recovery code when the
    // account has a second factor; without one the error's detail is
    // "two_factor_required".
    UltraStore::Result<PortalSession> SignIn(const std::string& email, const std::string& password, const std::string& code = {}) const;
    // POST /v1/operators/signout: the session is good nowhere afterwards.
    UltraStore::Result<void> SignOut() const;
    // GET /v1/operators/waiting. The error's detail is "signed_out" when the
    // session is over.
    UltraStore::Result<WaitingList> Waiting() const;

private:
    std::string url_, token_;
    Connect connect_;
};

// The portal's address as the client may use it: https, or http on this
// machine (a developer's portal) - a password and a session go there. "" for
// anything else; the slashes at the end taken off.
std::string PortalAddress(const std::string& typed);
// Whether an address the portal's answer names may be opened: the portal's
// own scheme, host and port.
bool IsPortalPage(const std::string& portalUrl, const std::string& pageUrl);

// What the program keeps of it between runs, <store folder>/portal.json, the
// user's alone: the token acts for the operator.
struct PortalSettings {
    std::string url = kDefaultPortalUrl;
    std::string email;         // the account last signed in with, to fill the form
    std::string token, name, role;
    bool offer = true;         // the hint that the program can warn, while nobody has signed in; false once hidden

    static PortalSettings Load(const std::string& pathUtf8);
    bool Save(const std::string& pathUtf8) const;
};

} // namespace UltraStoreAdmin
