// Apps/UltraCloudAdmin/core/CloudAdminClient.h
// The client side of what ULTRA OS Cloud earns and what it costs, for the
// team: the figures of a range of days - income, the cost of every storage
// hoster, the result, who pays, how much is stored -, the plans people buy,
// and the hosters with their prices. The service is part of the UltraStore portal
// (Server/UltraStorePortal, its README's "What it earns and costs", under
// <store root>/v1/storage/admin/); an operator signs in there with the
// account they have at the portal (UltraFeedback::AdminClient::SignIn - the
// session the team's other applications use) and sends the session as the
// bearer.
//
// The HTTP call is UltraAccount's (a function the caller may hand in), so a
// test answers from a map and nothing here touches the network in a test.
//
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once
#ifndef ULTRACLOUDADMIN_CLOUDADMINCLIENT_H
#define ULTRACLOUDADMIN_CLOUDADMINCLIENT_H

#include "UltraAccountClient.h"

#include "UltraCanvasDatePicker.h"   // UCDate
#include "UltraCanvasMoney.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace UltraCloudAdmin {

using UltraAccount::Done;
using UltraAccount::Error;
using UltraAccount::HttpCall;
using UltraAccount::HttpReply;
using UltraAccount::Result;
using UltraCanvas::Money;
using UltraCanvas::UCDate;

// The store the project runs: it keeps the figures and signs operators in.
inline constexpr const char* kDefaultServiceUrl = "https://store.ultraos.eu";

// ----- the range -----
// The days a dashboard is about, both of them in it. The service counts its
// days in UTC, so "today" is UTC's here too.
struct Range {
    UCDate from, to;
    bool Valid() const { return from.IsValid() && to.IsValid() && !(to < from); }
    int Days() const { return static_cast<int>(to.ToOrdinal() - from.ToOrdinal()) + 1; }
    bool operator==(const Range& other) const { return from == other.from && to == other.to; }
};
enum class Preset { Today, Days7, Days30, ThisMonth, LastMonth, ThisYear, LastYear };
inline constexpr Preset kPresets[] = {Preset::Today,     Preset::Days7,    Preset::Days30,  Preset::ThisMonth,
                                      Preset::LastMonth, Preset::ThisYear, Preset::LastYear};
UCDate TodayUtc();
Range RangeOf(Preset preset, const UCDate& today);
std::string IsoDay(const UCDate& day);                  // "2026-12-29"
std::optional<UCDate> DayOfIso(const std::string& iso);

// ----- the figures -----
struct Income {
    Money gross, vat, net;      // what came in less what went back, the tax in it, and without it
    Money refunds;              // what went back
    Money fees;                 // the payment provider's, by the two numbers entered for it
    int64_t payments = 0, reversals = 0;
};

// A range in one line: the one asked for, or the one before it.
struct Summary {
    std::string from, to;       // ISO days
    Income income;
    Money cost;                 // of all hosters
    bool costComplete = true;   // false: files were kept somewhere with no price entered
    Money result;               // net - fees - cost
    int64_t paying = 0;         // accounts that pay, at the end of the range
    int64_t joined = 0, left = 0;
    std::optional<int64_t> usedBytes;   // at the end of the range; empty: nobody wrote it down
};

// What there is at this moment, whatever the range.
struct Now {
    int64_t accounts = 0;       // that keep files
    int64_t paying = 0, ending = 0;
    int64_t nearlyFull = 0, over = 0, stopped = 0;
    int64_t files = 0, usedBytes = 0, soldBytes = 0;
    Money monthlyGross, monthlyNet;
    std::optional<Money> monthlyCost;   // empty: the hoster in use has no price
};

struct Package {
    std::string name;           // "" of the accounts that do not pay
    std::string size;           // "1 TB"
    bool paid = false;
    int64_t accounts = 0, usedBytes = 0;
    Money monthlyGross, monthlyNet;
    std::optional<Money> monthlyCost;
};

// One bar of the charts.
struct Step {
    std::string from, to;
    Money net, fees;
    double cost = 0;            // finer than a cent: a day's is often less than one
    std::optional<int64_t> usedBytes;
    int64_t paying = 0, joined = 0;
};

struct HosterCost {
    int64_t id = 0;
    std::string name;
    bool inUse = false;
    bool priced = true;
    int64_t averageBytes = 0, writes = 0, reads = 0, bytesOut = 0;
    Money storage, requests, traffic, fixed, total;
};

struct Economics {
    Summary range, before;
    std::string step;           // day, week or month
    std::string currency;
    bool connected = false;     // whether the store has a bucket at all
    std::string recordedSince;  // the first day the storage was written down; "" none
    bool feesKnown = false;
    std::vector<Money> otherCurrencies;   // payments that are not in the sums
    Now now;
    std::vector<Package> packages;
    std::vector<Step> course;
    std::vector<HosterCost> hosters;
};

// ----- the hosters and their prices -----
// The numbers are kept as the service writes them ("0.015"), so that what is
// not changed goes back as it came.
struct Price {
    int64_t id = 0;
    std::string validFrom;      // an ISO day
    std::string currency = "USD";
    int64_t gigabyte = 1000000000;   // how many bytes the hoster calls one
    std::string rate = "1";          // so many of `currency` for one of the store's
    std::string perGigabyte, freeGigabytes;
    std::string perMillionWrites, freeWrites, perMillionReads, freeReads;
    std::string perGigabyteOut, freeGigabytesOut;
    std::string monthly;
};
struct Hoster {
    int64_t id = 0;
    std::string name, address;
    bool inUse = false;
    bool keptFiles = false;     // then it cannot be removed
    std::vector<Price> prices;  // the latest first
};
struct Payments {               // what the payment provider keeps of a payment
    std::string percent = "0", fixed = "0";
};
struct Prices {
    std::string currency;       // the store's
    Payments payments;
    std::vector<Hoster> hosters;
};

// ----- the plans people buy -----
// The numbers are kept as the service writes them, too.
struct Plan {
    // OnSale: people see it and can buy it. Coming: its first day is ahead.
    // Over: its last day has passed. Off: not offered. TooSmall: on sale, and
    // shown to nobody, because everybody has as much without paying.
    enum class State { OnSale, Coming, Over, Off, TooSmall };

    int64_t id = 0;             // 0: a new one
    std::string title;          // "Basic"; may be empty
    std::string size;           // "100 GB"
    std::string gigabytes;      // "100"; 1024 are a terabyte
    std::string monthly, yearly;   // "2.49"; "" is not sold that way
    std::string starts, ends;   // the first and the last day it is sold, ISO; "" sets none
    bool active = true;
    State state = State::OnSale;
    int64_t subscribers = 0;    // subscriptions to it that go on
    bool bought = false;        // then it cannot be deleted
};
struct CloudSettings {          // what holds for everybody
    std::string freeGigabytes, currency;
    std::string chatcubePaid, chatcubeFree;   // the largest file ChatCube sends through a storage, in MB
};
struct Plans {
    CloudSettings settings;
    bool selling = false;       // whether the store can sell at all
    std::vector<Plan> plans;    // by size, then by day
};

struct Operator {
    std::string id, name, role;
    bool mayChange = false;     // money.manage
};

std::optional<Economics> ParseEconomics(const std::string& json);

class CloudAdminClient {
public:
    CloudAdminClient(std::string serviceUrl, std::string token, HttpCall call = UltraAccount::UltraNetCall());

    const std::string& Url() const { return url_; }

    Result<Operator> Me() const;
    Result<Economics> GetEconomics(const Range& range) const;
    Result<Prices> GetPrices() const;
    Result<Done> SaveHoster(int64_t id, const std::string& name, const std::string& address) const;   // 0: a new one
    Result<Done> DeleteHoster(int64_t id) const;
    Result<Done> SavePrice(int64_t hoster, const Price& price) const;   // of its day: entered or corrected
    Result<Done> DeletePrice(int64_t hoster, int64_t price) const;
    Result<Done> SavePayments(const Payments& payments) const;
    Result<Plans> GetPlans() const;
    Result<Done> SavePlan(const Plan& plan) const;       // all of it; id 0: a new one
    Result<Done> DeletePlan(int64_t id) const;
    Result<Done> SaveSettings(const CloudSettings& settings) const;

private:
    Result<std::string> Ask(const std::string& method, const std::string& path, const std::string& jsonBody = {}) const;
    Result<Done> Change(const std::string& method, const std::string& path, const std::string& jsonBody = {}) const;

    std::string url_, token_;
    HttpCall call_;
};

// ----- numbers as a person types them -----
// "0,015" or "0.015" as the service takes it: "0.015". Thousands are read the
// way the language writes them ("1.000" is a thousand in German), but never
// after a nought. Empty text is "0"; what is no number from 0 up, nullopt.
// `language`: empty for the interface's.
std::optional<std::string> NumberTyped(const std::string& text, const std::string& language = {});
std::string NumberShown(const std::string& number, const std::string& language = {});   // "0.015" the language's own way: "0,015"

// ----- the settings -----
struct CloudAdminSettings {
    std::string url = kDefaultServiceUrl;
    std::string token, email;

    static std::string DefaultPath();   // UTF-8: <data>/UltraCloudAdmin/settings.json
    static CloudAdminSettings Load(const std::string& pathUtf8 = DefaultPath());
    bool Save(const std::string& pathUtf8 = DefaultPath()) const;
    CloudAdminSettings WithEnvironment() const;   // ULTRACLOUD_ADMIN_URL, ULTRACLOUD_ADMIN_TOKEN
};

} // namespace UltraCloudAdmin

#endif // ULTRACLOUDADMIN_CLOUDADMINCLIENT_H
