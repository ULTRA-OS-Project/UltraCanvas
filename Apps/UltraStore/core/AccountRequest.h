// Apps/UltraStore/core/AccountRequest.h
// One request to the store in the name of the person signed in with their
// UltraAccount: the access token on it, the answer's JSON or what went
// wrong. The parcels (Parcels.h) and the purchases (Purchases.h) ask with
// it. The token is the machine's session's (Apps/UltraAccount), and goes to
// a store PaymentServiceIsTheAccounts (Purchase.h) answers for alone.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "Purchase.h"
#include "UltraStoreTypes.h"

#include "DataFormats/UltraCanvasJSON.h"

#include <functional>
#include <string>

namespace UltraStore {

// An HTTP call with an Authorization header; GET, or a POST with a JSON
// body. A function the caller hands in, so the tests answer from a map.
using AccountCall = std::function<HttpReply(const std::string& method, const std::string& url, const std::string& authorization,
                                            const std::string& jsonBody)>;
AccountCall UltraNetAccountCall();   // HTTPS, redirects to https:// only

// `path` ("/v1/parcels") at the store, with the token. An error's detail is
// the service's code: "insufficient_scope" when the sign-in is from before
// the app asked for the purchases - the person signs in once more.
Result<UltraCanvas::JSONValue> AskAsAccount(const std::string& method, const std::string& storeUrl, const std::string& path, const std::string& token,
                                            const std::string& body, const AccountCall& call);

// The page of a purchase, for the browser: https, or a developer's store
// over http; "" for anything else.
std::string StoreLink(const std::string& url);

// "2026-12-27" as the person's language writes a day.
std::string DayText(const std::string& iso);

// Who is signed in, as the header names them.
struct AccountPerson {
    std::string displayName, email;
    std::string Name() const;       // the display name, else the email's local part
    std::string Initials() const;   // "AK"
};

} // namespace UltraStore
