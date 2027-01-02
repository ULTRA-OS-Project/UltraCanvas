// Apps/UltraVerify/core/VerifyClient.h
// The client side of UltraVerify - what is confirmed about a person or an
// organisation, by whom and until when. The service is part of the UltraStore
// portal (Server/UltraStorePortal, its README's "UltraVerify", under
// <root>/v1/verify/); this is what the UltraVerify app speaks to it with.
//
// The keys that codes are signed with and the facts of a confirmed
// organisation are anyone's to read. Everything else is the signed-in
// person's, and takes the token of their UltraAccount session
// (Apps/UltraAccount/core), which every application on the machine shares; the
// sign-in has to carry the scope `verify` ("insufficient_scope" when it is
// from before that was asked for - signing in once more is enough).
//
// Days are "YYYY-MM-DD", moments "YYYY-MM-DDTHH:MM:SSZ", either empty for
// none. The HTTP call is UltraAccount's (a function the caller may hand in), so
// a test answers from a map and nothing here touches the network in a test.
//
// Author: UltraCanvas Framework / ULTRA OS
#pragma once
#ifndef ULTRAVERIFY_VERIFYCLIENT_H
#define ULTRAVERIFY_VERIFYCLIENT_H

#include "ShownCode.h"
#include "UltraAccountClient.h"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace UltraVerify {

using UltraAccount::Error;
using UltraAccount::HttpCall;
using UltraAccount::HttpReply;
using UltraAccount::Result;

// The service the project runs.
inline constexpr const char* kDefaultServiceUrl = "https://store.ultraos.eu";

// ----- what anyone may know -----
struct Organisation {
    std::string id, name, mark;        // the mark as the public page says it: "Confirmed school"
    std::string countryName, registerName, number, domain, until, url;
};

// ----- the person -----
struct Proof {
    std::string kind;                  // "identity", "age", "phone"
    std::string strength;              // "met": in a video call; "seen": on the document or a picture of it; "proven"
    std::string at, until;
    int over = 0;                      // age: the years they are over
    std::string ends;                  // phone: its last digits
};
// One thing a person can show as a code.
struct Showable {
    std::string what, organisation, text;
};
// One service that was told something.
struct Told {
    int64_t id = 0;
    std::string service, scope, first, last, ended;
    bool takenBack = false;
};
// What stands in front of a case: a key the app has words for, and the
// service's own sentence for one it does not know.
using Steps = std::vector<std::pair<std::string, std::string>>;
struct CaseShort {
    std::string id, purpose, way, state, organisation, organisationId, created, since;
    bool aboutAPerson = false, open = false;
    Steps forYou, forUs;
    bool Waits(const char* key) const;  // whether `key` is one of the steps that are the person's
};
struct Acting {
    std::string id, name, mark, until, url;   // mark and until are empty while it is not confirmed
};
struct Me {
    std::string name, email;
    std::vector<Proof> proofs;
    bool endsSoon = false;             // the identity check ends within weeks
    std::string textedEnds;            // the last digits a code was texted to that still holds
    bool canText = false;
    bool markAsked = false, markShown = false, markPossible = false;
    std::vector<CaseShort> cases;      // the newest first
    std::vector<Acting> organisations;
    std::vector<Showable> show;
    std::vector<Told> told;
    int youngest = 0, adult = 0, toldMonths = 0;
    std::string copyFor;               // what goes across a picture of a document: "Copy for UltraVerify"
    std::string said;                  // after a change: what the service says to it

    const Proof* Find(const char* kind) const;
    const CaseShort* OpenCase(bool aboutAPerson) const;
};
struct ShownCode {
    std::string url, name, text;       // the QR code holds the address
    int64_t until = 0;                 // seconds since 1970
};

// ----- a check -----
struct Question {
    std::string key, text, how;        // how it was answered, or what is missing
    bool answered = false;
};
struct Message {
    std::string kind, text, at;
    bool fromUs = false;
};
struct Case : CaseShort {
    std::vector<Question> questions;
    bool hasCall = false, callIsSet = false;
    std::string callAt, callLink, callWish;
    std::string letterSent, letterUntil;
    int papers = 0;
    std::vector<Message> messages;
    bool mayReply = false, takesPaper = false;
    std::string page, said;
};
// An organisation's application. `how` is how the person may act for it:
// "register" or "authority"; empty for a trader, who is the organisation.
struct Application {
    std::string kind, name, country, registerName, number, vatId, domain, position, how;
};

// ----- an organisation, for whoever acts for it -----
struct Member {
    int64_t account = 0;
    std::string name;
    bool me = false;
};
struct Invitation {
    int64_t id = 0;
    std::string email, until;
};
struct Managed {
    std::string id, name, until, url, domain, domainPath, domainLine;
    bool confirmed = false, domainProven = false, mayManage = false;
    bool gone = false;                 // stepped down from, or ended: there is no more to see of it
    std::vector<Member> people;
    std::vector<Invitation> invitations;
    std::string said;
};

// What is wrong with a field: by the service's name of it, its code
// ("required", "invalid") and its sentence.
struct FieldError {
    std::string code, message;
};
using FieldErrors = std::map<std::string, FieldError>;
using Fields = std::vector<std::pair<std::string, std::string>>;

// The page of the service a person goes on with in the browser.
std::string PageOf(const std::string& serviceUrl);

class Client {
public:
    explicit Client(std::string serviceUrl = kDefaultServiceUrl, HttpCall call = UltraAccount::UltraNetCall());

    const std::string& Url() const { return url_; }

    // ----- anyone -----
    // "not_found" when the service has UltraVerify switched off.
    Result<std::vector<SigningKey>> Keys() const;
    // "not_confirmed" for an id that is not confirmed today.
    Result<Organisation> GetOrganisation(const std::string& id) const;

    // ----- signed in -----
    Result<Me> GetMe(const std::string& token) const;
    Result<Me> DeleteProof(const std::string& token, const std::string& kind) const;
    Result<Me> ShowMark(const std::string& token, bool show) const;
    Result<Me> EndTold(const std::string& token, int64_t id) const;
    Result<Me> SendPhoneCode(const std::string& token, const std::string& number) const;
    Result<Me> ConfirmPhone(const std::string& token, const std::string& code) const;
    Result<ShownCode> Show(const std::string& token, const Showable& what) const;

    // `way` is "call" or "picture".
    Result<Case> AskForIdentity(const std::string& token, const std::string& way) const;
    // With "invalid", `wrong` says what is wrong with which field.
    Result<Case> AskForOrganisation(const std::string& token, const Application& application, FieldErrors* wrong = nullptr) const;
    Result<Case> GetCase(const std::string& token, const std::string& id) const;
    // `action`: code {code}, letter, call {wish}, answer {text}, reply {text}, take_back.
    Result<Case> Act(const std::string& token, const std::string& id, const std::string& action, const Fields& fields = {}) const;
    // A prepared picture or a paper, as its bytes.
    Result<Case> SendEvidence(const std::string& token, const std::string& id, std::string bytes, const std::string& mimeType) const;
    Result<Case> DeleteEvidence(const std::string& token, const std::string& id) const;

    Result<Managed> GetManaged(const std::string& token, const std::string& id) const;
    // `action`: domain {domain}, check_domain, invite {email}, uninvite {invitation}, end {account}, leave.
    Result<Managed> Manage(const std::string& token, const std::string& id, const std::string& action, const Fields& fields = {},
                           FieldErrors* wrong = nullptr) const;

private:
    Result<std::string> Ask(const std::string& method, const std::string& path, const std::string& token, std::string body = {},
                            FieldErrors* wrong = nullptr, const std::string& contentType = {}) const;

    std::string url_;
    HttpCall call_;
};

} // namespace UltraVerify

#endif // ULTRAVERIFY_VERIFYCLIENT_H
