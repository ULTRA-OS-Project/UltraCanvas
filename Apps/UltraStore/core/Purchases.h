// Apps/UltraStore/core/Purchases.h
// What the signed-in account bought, as the store portal tells it
// (Server/UltraStorePortal, api/purchases.py), and the licences that follow
// the person with it: an app bought on one machine is bought on every
// machine they sign in on. A purchase comes with its order's secret, so
// the licence brought here is the same record as one bought here: it is
// kept current (SyncLicences), downloads the app and ends a subscription.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "AccountRequest.h"
#include "Purchase.h"
#include "Registry.h"
#include "UltraStoreTypes.h"

#include <string>
#include <vector>

namespace UltraStore {

struct AccountPurchase {
    Order order;              // orderId, secret, app, appName, amount, status, the licence, the subscription's days
    std::string kind;         // "app"; "goods", "ebook", ... from the shops; "storage"
    std::string seller;
    std::string url;          // the purchase's own page, in the browser
    int quantity = 1;
};

// GET /v1/purchases, every page of it: the newest first.
Result<std::vector<AccountPurchase>> FetchPurchases(const std::string& storeUrl, const std::string& token, const AccountCall& call);
// POST /v1/purchases: an order that is on no account yet - bought signed
// out - becomes this account's. The detail is "taken" when it is on another.
Result<AccountPurchase> ClaimPurchase(const std::string& storeUrl, const std::string& token, const std::string& orderId, const std::string& secret,
                                      const AccountCall& call);

// The records of the account's app licences this machine lacks, or has only
// run out or without the order's secret - verified with the store's licence
// key, and good on `today` ("YYYY-MM-DD"). None without a key: a licence
// that cannot be checked is not taken from the network. The newest purchase
// of an app wins; a licence that is here and good stays.
std::vector<LicenceRecord> LicencesToBring(const std::vector<LicenceRecord>& here, const std::vector<AccountPurchase>& purchases,
                                           const std::string& licenceKeyHex, const std::string& today);

// The licences bought on this machine that are not on the account. The
// person adds them (ClaimPurchase): somebody else may have bought them here,
// so it is not done unasked.
std::vector<LicenceRecord> LicencesNotOnAccount(const std::vector<LicenceRecord>& here, const std::vector<AccountPurchase>& purchases);

// "Bought on 27 Dec 2026 for 19.90 EUR.", and what became of it since.
std::string PurchaseSentence(const AccountPurchase& purchase, const std::string& today);

} // namespace UltraStore
