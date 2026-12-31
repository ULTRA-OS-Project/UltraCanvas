// Apps/UltraStore/core/Parcels.h
// The parcels of what the signed-in account bought in the shops, as the
// store portal tells them (Server/UltraStorePortal, api/parcels.py): how far
// each got, how to follow it, and which has news since the app last showed
// them. The seller marks the steps; the buyer gets a mail at each, and this
// is the same in the app. The sentences are made here, in the person's
// language. The HTTP call is a function the caller hands in (AccountRequest.h's
// AccountCall), so the tests answer from a map.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "AccountRequest.h"
#include "UltraStoreTypes.h"

#include <cstdint>
#include <string>
#include <vector>

namespace UltraStore {

struct Parcel {
    int64_t id = 0;
    std::string name, seller;
    int quantity = 1;
    std::string state;          // preparing, shipped, delivered, returned; cancelled: refunded before it was sent
    std::string carrier, tracking;
    std::string trackingUrl;    // the carrier's page of this parcel, https only; the seller's word
    std::string paidOn, shippedOn, deliveredOn, returnRequestedOn, returnedOn;   // "YYYY-MM-DD" or ""
    std::string newsAt;         // when something last happened, "" for nothing yet
    std::string url;            // the purchase's own page, in the browser
    bool unread = false;

    // Names one piece of news: the parcel and when it happened.
    std::string NewsKey() const { return std::to_string(id) + "@" + newsAt; }
};

struct ParcelList {
    std::string asOf;           // the answer's own time, handed back by MarkParcelsShown
    std::vector<Parcel> parcels;   // the newest first
    int Unread() const;
};

// GET /v1/parcels at the store the catalog's payments are made at. An
// error's detail is the service's code: "insufficient_scope" when the
// sign-in is from before the app asked for the purchases - the person signs
// in once more.
Result<ParcelList> FetchParcels(const std::string& storeUrl, const std::string& token, const AccountCall& call);
// POST /v1/parcels/seen: everything up to `asOf` was shown.
Result<void> MarkParcelsShown(const std::string& storeUrl, const std::string& token, const std::string& asOf, const AccountCall& call);

// How far it is, in one sentence: "On its way since 27 Dec 2026, with DHL."
std::string ParcelSentence(const Parcel& parcel);
// Where a link leads, for whoever is about to follow it: "dhl.de".
std::string LinkHost(const std::string& url);

} // namespace UltraStore
