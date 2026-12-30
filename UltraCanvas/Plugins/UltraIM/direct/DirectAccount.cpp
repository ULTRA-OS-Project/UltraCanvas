// Plugins/UltraIM/direct/DirectAccount.cpp
// ChatCube Direct - what an ID is held to and how it ends: the terms its
// owner accepted, a report to the operator of the relay, deleting the ID
//
// Terms.   The application shows them before an ID is made; the version that
//          was accepted is kept on this device and told to the relay at the
//          next sign-in, which remembers it for the owner's other devices.
// Report.  The relay reads none of the messages it carries, so a report
//          brings what it is about: the ID or the group, the reason, a few
//          words, and the text of the messages the owner chose to show -
//          read here, from this device's own store. Pictures and files stay
//          here; a report says that there was one.
// Delete.  Signed with the ID's own key on its main device, so that no
//          linked device can do it. The relay keeps the signature and shows
//          it to the ID's other devices: they check it with the ID's key
//          before they forget the ID and its chats (WasDeletedByItsKey) - a
//          relay alone makes no device forget anything. An ID deleted through
//          the relay's web page has no such signature; there the owner says
//          on each device that it goes (DeleteAccount).
//
// Version: 0.1.0
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework

#include "DirectProvider.h"
#include "DirectShared.h"

#include <algorithm>
#include <cstdlib>
#include <utility>

namespace UltraIMDirect {

using UltraCanvas::JSONValue;

namespace {

// The version of the terms accepted on this device, or on another one of the ID.
const char* const kTermsSetting = "terms_accepted";

constexpr size_t kMaxReportedMessages = 20;     // the relay's limits (chatcube_relay/reports.py)
constexpr size_t kMaxReportedText = 4000;
constexpr size_t kMaxReportNote = 1000;

// The reasons a report can have: what the relay calls them, and their words
// for an application without words of its own. ("other" needs a note.)
struct ReportReason {
    const char* id;
    const char* text;
};
constexpr ReportReason kReasons[] = {
    {"child-abuse", "Sexual abuse of children"},
    {"violence", "Violence or threats"},
    {"hate", "Racism or hatred"},
    {"drugs-weapons", "Drugs, weapons or other forbidden goods"},
    {"terrorism", "Terrorism or other serious crime"},
    {"harassment", "Harassment, stalking or blackmail"},
    {"intimate", "Intimate pictures or private data without consent"},
    {"fraud", "Fraud, spam or a false name"},
    {"other", "Something else"},
};
constexpr const char* kOtherReason = "other";
// Behind a reason: the owner was asked for a few words, and gave them or not.
constexpr char kAsked = '+';

const char* KindOf(UltraIMMessageType type) {
    switch (type) {
        case UltraIMMessageType::Image: return "image";
        case UltraIMMessageType::File: return "file";
        case UltraIMMessageType::Sticker: return "sticker";
        case UltraIMMessageType::Audio: return "audio";
        case UltraIMMessageType::Video: return "video";
        case UltraIMMessageType::Text:
        case UltraIMMessageType::SystemEvent: break;
    }
    return "text";
}

// At most `limit` characters (the relay counts those, not bytes), whole ones.
std::string Shortened(const std::string& text, size_t limit) {
    size_t characters = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        const bool begins = (static_cast<unsigned char>(text[i]) & 0xC0) != 0x80;
        if (begins && ++characters > limit) return text.substr(0, i);
    }
    return text;
}

// "1.10" is newer than "1.9", and "1" is "1.0"; "" is older than all.
bool IsNewerVersion(const std::string& version, const std::string& than) {
    size_t a = 0, b = 0;
    if (version.empty() || than.empty()) return !version.empty();
    while (a < version.size() || b < than.size()) {
        const long left = a < version.size() ? std::strtol(version.c_str() + a, nullptr, 10) : 0;
        const long right = b < than.size() ? std::strtol(than.c_str() + b, nullptr, 10) : 0;
        if (left != right) return left > right;
        const size_t nextA = version.find('.', a), nextB = than.find('.', b);
        a = nextA == std::string::npos ? version.size() : nextA + 1;
        b = nextB == std::string::npos ? than.size() : nextB + 1;
    }
    return false;
}

UltraIMResult ReportError(const RelayResponse& r) {
    if (RelayLacksIt(r))
        return UltraIMResult::Error(UltraIMResultCode::CapabilityMissing,
                                    "This relay takes no reports yet - it needs ChatCube relay 1.18.0 or later");
    return RelayError(r, UltraIMResultCode::InvalidArgument);
}

UltraIMResult DeletionError(const RelayResponse& r) {
    if (RelayLacksIt(r))
        return UltraIMResult::Error(UltraIMResultCode::CapabilityMissing,
                                    "This relay cannot delete an ID yet - it needs ChatCube relay 1.18.0 or later. "
                                    "Until then, write to whoever runs it.");
    const std::string error = r.body["error"].GetString();
    if (error == "code_required")
        return UltraIMResult::Error(UltraIMResultCode::NeedsInput,
                                    "Type the code your authenticator shows for logging a ChatCube device out");
    if (error == "wrong_code")
        return UltraIMResult::Error(UltraIMResultCode::AuthFailed,
                                    "That is not the code your authenticator shows now - a code is good once, so "
                                    "wait for the next one if you used this one already");
    return RelayError(r, UltraIMResultCode::NetworkError);
}

const char* const kDeletedHere = "Your ChatCube ID was deleted, and with it the chats on this device.";
const char* const kDeletedOnMain =
    "Your ChatCube ID was deleted on your main device, and with it the chats on this device.";
const char* const kDeletedAtRelay =
    "This ChatCube ID was deleted on the relay, by the link that was e-mailed to you. Your chats are still on this "
    "device - to remove them and the ID here too, choose Settings > Extras > Delete my ID.";

} // namespace

// ============================================================================
// THE TERMS OF THE SERVICE
// ============================================================================

void DirectProvider::AcceptTerms(const std::string& version, UltraIMResultCallback onResult) {
    const bool sound = !version.empty() && version.size() <= 16 &&
                       version.find_first_not_of("0123456789.") == std::string::npos;
    if (!sound) {
        if (onResult) onResult(UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "That is no version"));
        return;
    }
    if (IsNewerVersion(version, start_.Get(kTermsSetting))) start_.Set(kTermsSetting, version);
    if (HasRelaySession()) TellTerms();         // otherwise at the next sign-in (NoteTerms)
    if (onResult) onResult(UltraIMResult::Ok());
}

std::string DirectProvider::GetAcceptedTerms() const { return start_.Get(kTermsSetting); }

void DirectProvider::NoteTerms(const JSONValue& login) {
    relayTakesReports_ = login["reports"].GetBoolean(false);
    idDeleted_ = false;
    if (!login.Contains("terms")) return;       // a relay from before 1.18
    const std::string theirs = login["terms"].GetString(), ours = start_.Get(kTermsSetting);
    // Accepted on another of the owner's devices; or here, and not told yet.
    if (IsNewerVersion(theirs, ours)) start_.Set(kTermsSetting, theirs);
    else if (IsNewerVersion(ours, theirs)) TellTerms();
}

void DirectProvider::TellTerms() {
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay) return;
    JSONValue body = JSONValue::MakeObject();
    body.Set("version", JSONValue(start_.Get(kTermsSetting)));
    // (An answer that does not come changes nothing: told again at the next sign-in.)
    relay->Request("PUT", "/v1/terms", &body, [](const RelayResponse&) {});
}

// ============================================================================
// REPORTING TO THE OPERATOR OF THE RELAY
// ============================================================================

void DirectProvider::Report(const std::string& conversationId, const std::vector<std::string>& messageIds,
                            const std::string& optionId, const std::string& text, UltraIMReportCallback onResult) {
    auto finish = [onResult](const UltraIMResult& r, const UltraIMReportState& state) {
        if (onResult) onResult(r, state);
    };
    auto refuse = [&finish](UltraIMResultCode code, const char* why) { finish(UltraIMResult::Error(code, why), {}); };
    if (conversationId.empty()) return refuse(UltraIMResultCode::InvalidArgument, "Nothing to report");
    UltraIMReportState next;
    if (optionId.empty()) {
        next.step = UltraIMReportStep::ChooseOption;
        for (const ReportReason& reason : kReasons) next.options.push_back({reason.id, reason.text});
        return finish(UltraIMResult::Ok(), next);
    }
    const bool asked = optionId.back() == kAsked;
    const std::string reason = asked ? optionId.substr(0, optionId.size() - 1) : optionId;
    if (std::none_of(std::begin(kReasons), std::end(kReasons), [&](const ReportReason& r) { return reason == r.id; }))
        return refuse(UltraIMResultCode::InvalidArgument, "That is no reason for a report");
    const std::string note = Trimmed(text);
    const bool needsWords = reason == kOtherReason;
    if (note.empty() && (needsWords || !asked)) {
        next.step = UltraIMReportStep::AddText;
        next.optionId = reason + kAsked;
        next.textOptional = !needsWords;
        return finish(UltraIMResult::Ok(), next);
    }
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay || !HasRelaySession())
        return refuse(UltraIMResultCode::NotConnected, "The relay is not connected - try again when it is");

    // What was written, as this device has it.
    JSONValue shown = JSONValue::MakeArray();
    std::set<std::string> writers;
    size_t count = 0;
    for (const std::string& id : messageIds) {
        UltraIMMessage message;
        if (count >= kMaxReportedMessages || !store_.FindMessage(conversationId, id, message)) continue;
        const std::string sender = message.isOwn ? identity_.userId : message.senderId;
        if (!message.isOwn) writers.insert(sender);
        JSONValue m = JSONValue::MakeObject();
        m.Set("message_id", JSONValue(message.clientMessageId.empty() ? message.messageId : message.clientMessageId));
        m.Set("sender", JSONValue(sender));
        m.Set("at", JSONValue(message.timestampMs));
        m.Set("kind", JSONValue(KindOf(message.type)));
        m.Set("text", JSONValue(Shortened(message.text.empty() ? message.attachment.fileName : message.text,
                                          kMaxReportedText)));
        shown.Append(m);
        ++count;
    }
    JSONValue body = JSONValue::MakeObject();
    body.Set("reason", JSONValue(reason));
    body.Set("note", JSONValue(Shortened(note, kMaxReportNote)));
    body.Set("messages", shown);
    if (IsGroupId(conversationId)) {
        body.Set("group_id", JSONValue(RelayGroupId(conversationId)));
        // Messages of one member: the report is about them, in this group.
        if (writers.size() == 1) body.Set("user_id", JSONValue(*writers.begin()));
    } else {
        body.Set("user_id", JSONValue(conversationId));
    }
    relay->Request("POST", "/v1/reports", &body, [finish](const RelayResponse& r) {
        finish(r.Ok() ? UltraIMResult::Ok() : ReportError(r), {});
    });
}

// ============================================================================
// DELETING THE ID
// ============================================================================

void DirectProvider::DeleteAccount(const std::string& code, UltraIMResultCallback onResult) {
    auto finish = [onResult](const UltraIMResult& r) { if (onResult) onResult(r); };
    const auto refuse = [&finish](UltraIMResultCode why, const char* text) { finish(UltraIMResult::Error(why, text)); };
    if (!identity_.IsKnown()) return refuse(UltraIMResultCode::NotAuthenticated, "Not signed in");
    const auto forget = [this, finish]() {
        ForgetDeletedId(kDeletedHere, [finish]() { finish(UltraIMResult::Ok()); });
    };
    // Gone at the relay already, or never at one: what is left is here.
    if (idDeleted_ || start_.Get("relay_url").empty()) return forget();
    if (IsLinkedDevice())
        return refuse(UltraIMResultCode::PermissionDenied,
                      "A ChatCube ID is deleted on its main device - this is a linked device");
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay || !HasRelaySession())
        return refuse(UltraIMResultCode::NotConnected,
                      "The relay is not connected, and your ID is there too - try again when it is");
    RelayClient* client = relay.get();      // its callbacks run before Stop() returns
    JSONValue challenge = JSONValue::MakeObject();
    challenge.Set("user_id", JSONValue(identity_.userId));
    client->Request("POST", "/v1/login/challenge", &challenge,
                    [this, client, finish, forget, code = Trimmed(code)](const RelayResponse& c) {
        // (An answer to a deletion that was lost on its way: it is done.)
        if (c.status == 410) return forget();
        if (!c.Ok()) return finish(DeletionError(c));
        const std::string nonce = c.body["nonce"].GetString();
        JSONValue body = JSONValue::MakeObject();
        body.Set("nonce", JSONValue(nonce));
        body.Set("signature", JSONValue(Sign(identity_, IdDeletionMessage(nonce, identity_.userId))));
        if (!code.empty()) body.Set("code", JSONValue(code));
        client->Request("POST", "/v1/account/delete", &body, [this, finish, forget](const RelayResponse& r) {
            if (r.Ok()) return forget();
            if (r.body["error"].GetString() == "code_required") SetLogoutByCode(true);
            finish(DeletionError(r));
        });
    });
}

bool DirectProvider::WasDeletedByItsKey(const JSONValue& deletion) const {
    const std::string nonce = deletion["nonce"].GetString(), signature = deletion["signature"].GetString();
    return !nonce.empty() && !signature.empty() && identity_.IsKnown() &&
           Verify(identity_.signPublic, IdDeletionMessage(nonce, identity_.userId), signature);
}

void DirectProvider::OnIdDeleted(const RelayResponse& r, std::function<void(const UltraIMResult&)> finish) {
    if (WasDeletedByItsKey(r.body["deletion"])) {
        ForgetDeletedId(kDeletedOnMain, [finish]() {
            if (finish) finish(UltraIMResult::Error(UltraIMResultCode::AuthFailed, kDeletedOnMain));
        });
        return;
    }
    // Only the relay says so: nothing is forgotten on that.
    idDeleted_ = true;
    SetState(UltraIMConnectionState::Error, kDeletedAtRelay);
    if (finish) finish(UltraIMResult::Error(UltraIMResultCode::AuthFailed, kDeletedAtRelay));
}

void DirectProvider::ForgetDeletedId(const std::string& why, std::function<void()> done) {
    ForgetIdentityHere(true, false, why, [this, done = std::move(done)]() {
        // What a device that was only taken out may keep for the next ID.
        for (const char* key : {kTermsSetting, "display_name", "logout_by_code"}) start_.Set(key, std::string());
        displayName_ = std::string();
        idDeleted_ = false;
        if (done) done();
    });
}

} // namespace UltraIMDirect
