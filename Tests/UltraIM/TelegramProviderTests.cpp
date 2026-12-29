// Tests/UltraIM/TelegramProviderTests.cpp
// Telegram provider against FakeTdJson, a libtdjson stand-in holding a small
// Telegram in memory: sign-in in steps (phone, a wrong and the right code, the
// two-step password, registering a new number; by a QR code, scanned from a
// signed-in app, asked for at the start or in place of a code), finding people by username
// and phone number, a private chat (delivery, the echo, read receipts,
// typing, edit, deletion, a reply), a group, history paged back, presence,
// the stored session resumed with nothing asked, a step Telegram never
// answers failing with Timeout instead of hanging; a contact's profile
// picture fetched, a photo, a video and a file sent and received - the photo
// and the video's preview picture arriving by themselves, the video when
// asked for. The proxy the applications share: told to TDLib before its
// parameters, followed when it changes while signed in (another proxy, none),
// the ones no longer used taken out of TDLib's database; a kind TDLib has
// none of, or a proxy it refuses, takes Telegram off the network instead of
// connecting directly, and fails a sign-in before anything is started.
// Which libtdjson is loaded: the one ULTRAIM_TDJSON_PATH names, and no other.
// Version: 0.1.20 - a caption changed and taken away; an edit Telegram refuses is told
// Version: 0.1.19 - blocking people: on the list by name, the last first; unblocked, off it
// Version: 0.1.18 - reporting in Telegram's steps (a reason, the messages, words); the report as made
// Version: 0.1.17 - bans: Carol may not ban; Alice bans a member of the supergroup (out of it, on the
//                   list of the banned), unbans them (off it); a basic group lists none
// Version: 0.1.16 - when Bob was last online, on the presence, the chat and the contact
// Version: 0.1.15 - the library ULTRAIM_TDJSON_PATH names wins over the bundled one, and is not replaced by it
// Version: 0.1.14 - reacting: an emoji given, seen by both and marked as one's own, another in its place,
//                   taken back; the choices; the paid star and one that is not offered refused; on a
//                   message further back than those kept
// Version: 0.1.13 - reactions: each emoji and its count, the paid star first, a custom emoji left out, and
//                   taken back again
// Version: 0.1.12 - UltraIMSendOptions::picture: the original goes as a file, a prepared picture as it is
// Version: 0.1.11 - pictures as Telegram takes them: the JPEG the application makes of a camera's picture
//                   with its size, a small PNG as it is, a strip and an animation as files, and a photo
//                   Telegram refuses (at once, or after the message was made) sent as a file instead
// Version: 0.1.10 - a profile picture whose first download fails is fetched all the same
// Version: 0.1.9 - the proxy setting
// Version: 0.1.8 - a supergroup: its members (a page of 200 out of more) and creator, and the count after one leaves
// Version: 0.1.7 - a group after it is made: its members and creator, renamed, a member taken out (by its
//                  creator alone) and added back, left; a private chat deleted on one side
// Version: 0.1.6 - what can be deleted (for oneself, one's own for everyone)
// Version: 0.1.5 - searching a chat: words, kinds, pages
// Version: 0.1.4 - avatars, photos, videos and files
// Version: 0.1.3 - sign-in by a QR code
// Version: 0.1.2 - the code asked for another way
// Version: 0.1.1 - the step timeout
// Version: 0.1.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework

#include "TdJson.h"
#include "TelegramProvider.h"

#include "UltraCanvasPathUtf8.h"
#include "UltraIM/UltraIMCore.h"
#ifdef ULTRACANVAS_HAS_NET
#include "UltraNet/UltraNetCore.h"      // the proxy setting the provider follows
#endif

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

using namespace UltraIMTelegram;

namespace {

int g_failures = 0;
int g_checks = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        ++g_checks;                                                              \
        if (!(cond)) {                                                           \
            ++g_failures;                                                        \
            std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        }                                                                        \
    } while (0)

namespace fs = std::filesystem;

struct Events {
    std::mutex mutex;
    std::condition_variable changed;
    std::vector<UltraIMEvent> list;

    UltraIMEventSink Sink() {
        return [this](const UltraIMEvent& e) {
            std::lock_guard<std::mutex> lock(mutex);
            list.push_back(e);
            changed.notify_all();
        };
    }
    bool WaitFor(const std::function<bool(const UltraIMEvent&)>& match, UltraIMEvent* found = nullptr,
                 int seconds = 10) {
        std::unique_lock<std::mutex> lock(mutex);
        return changed.wait_for(lock, std::chrono::seconds(seconds), [&]() {
            for (const auto& e : list) {
                if (match(e)) {
                    if (found) *found = e;
                    return true;
                }
            }
            return false;
        });
    }
};

// How many of the events so far match: to wait for one more after them.
size_t CountOf(Events& events, const std::function<bool(const UltraIMEvent&)>& match) {
    std::lock_guard<std::mutex> lock(events.mutex);
    size_t n = 0;
    for (const auto& e : events.list) n += match(e) ? 1 : 0;
    return n;
}

UltraIMResult Await(const std::function<void(UltraIMResultCallback)>& start) {
    std::mutex mutex;
    std::condition_variable cv;
    bool done = false;
    UltraIMResult out = UltraIMResult::Error(UltraIMResultCode::Timeout, "no answer");
    start([&](const UltraIMResult& r) {
        std::lock_guard<std::mutex> lock(mutex);
        out = r;
        done = true;
        cv.notify_all();
    });
    std::unique_lock<std::mutex> lock(mutex);
    cv.wait_for(lock, std::chrono::seconds(10), [&]() { return done; });
    return out;
}

UltraIMResult SignIn(TelegramProvider& p, const UltraIMCredentials& c) {
    std::mutex mutex;
    std::condition_variable cv;
    bool done = false;
    UltraIMResult out;
    p.SignIn(c, [&](const UltraIMResult& r) {
        std::lock_guard<std::mutex> lock(mutex);
        out = r;
        done = true;
        cv.notify_all();
    });
    std::unique_lock<std::mutex> lock(mutex);
    if (!cv.wait_for(lock, std::chrono::seconds(10), [&]() { return done; }))
        return UltraIMResult::Error(UltraIMResultCode::Timeout, "no answer");
    return out;
}

bool WaitConversation(const std::function<void(UltraIMConversationCallback)>& start, UltraIMConversation& out,
                      UltraIMResult* result = nullptr) {
    std::mutex mutex;
    std::condition_variable cv;
    bool done = false, ok = false;
    start([&](const UltraIMResult& r, const UltraIMConversation& c) {
        std::lock_guard<std::mutex> lock(mutex);
        out = c;
        ok = r.success;
        if (result) *result = r;
        done = true;
        cv.notify_all();
    });
    std::unique_lock<std::mutex> lock(mutex);
    cv.wait_for(lock, std::chrono::seconds(10), [&]() { return done; });
    return ok;
}

std::vector<UltraIMMessage> Fetch(TelegramProvider& p, const std::string& conversation, const std::string& before,
                                  int limit) {
    std::vector<UltraIMMessage> out;
    std::mutex mutex;
    std::condition_variable cv;
    bool done = false;
    p.FetchMessages(conversation, before, limit, [&](const UltraIMResult&, const std::vector<UltraIMMessage>& m) {
        std::lock_guard<std::mutex> lock(mutex);
        out = m;
        done = true;
        cv.notify_all();
    });
    std::unique_lock<std::mutex> lock(mutex);
    cv.wait_for(lock, std::chrono::seconds(10), [&]() { return done; });
    return out;
}

UltraIMSearchPage Search(TelegramProvider& p, const std::string& conversation, const std::string& text,
                         UltraIMSearchKind kind = UltraIMSearchKind::AnyKind, int limit = 50,
                         const std::string& cursor = "", UltraIMResult* result = nullptr) {
    UltraIMMessageSearch search;
    search.conversationId = conversation;
    search.text = text;
    search.kind = kind;
    search.limit = limit;
    search.cursor = cursor;
    UltraIMSearchPage out;
    std::mutex mutex;
    std::condition_variable cv;
    bool done = false;
    p.SearchMessages(search, [&](const UltraIMResult& r, const UltraIMSearchPage& page) {
        std::lock_guard<std::mutex> lock(mutex);
        out = page;
        if (result) *result = r;
        done = true;
        cv.notify_all();
    });
    std::unique_lock<std::mutex> lock(mutex);
    cv.wait_for(lock, std::chrono::seconds(10), [&]() { return done; });
    return out;
}

bool IsReceived(const UltraIMEvent& e, const std::string& text) {
    return e.type == UltraIMEventType::MessageReceive && e.message.text == text;
}

UltraIMCredentials Phone(const std::string& phone) {
    UltraIMCredentials c;
    c.loginType = UltraIMLoginType::PhoneOTP;
    c.phoneNumber = phone;
    c.apiId = "12345";
    c.apiHash = "0123456789abcdef0123456789abcdef";
    return c;
}

UltraIMCredentials Code(const std::string& code) {
    UltraIMCredentials c;
    c.otpCode = code;
    return c;
}

// A QR code instead of the number: the application's keys, nothing else.
UltraIMCredentials QrCode() {
    UltraIMCredentials c = Phone(std::string());
    c.loginType = UltraIMLoginType::QRCode;
    return c;
}

// The other device: the app signed in as `phone` scans the link, or Telegram
// replaces the link with a fresh one.
TdObject OtherDevice(const char* what, const std::string& link, const std::string& phone = std::string()) {
    TdObject r = TdObject::MakeObject();
    r.Set("@type", TdObject(what));
    r.Set("link", TdObject(link));
    if (!phone.empty()) r.Set("phone", TdObject(phone));
    return TdJsonLibrary::Instance().Execute(r);
}

std::unique_ptr<TelegramProvider> Device(const fs::path& dir, Events& events) {
    auto p = std::make_unique<TelegramProvider>("telegram");
    p->SetLibraryPath(ULTRAIM_TEST_FAKE_TDJSON);
    UltraIMConfig config;
    config.dataDirectory = UltraCanvas::PathToUtf8(dir);
    p->Initialize(config, events.Sink());
    return p;
}

int64_t AddAccount(const std::string& phone, const std::string& first, const std::string& username,
                   const std::string& password, const std::string& photo = std::string()) {
    TdObject r = TdObject::MakeObject();
    r.Set("@type", TdObject("fakeAddAccount"));
    r.Set("phone", TdObject(phone));
    r.Set("first_name", TdObject(first));
    r.Set("username", TdObject(username));
    r.Set("password", TdObject(password));
    r.Set("photo", TdObject(photo));
    return TdInt(TdJsonLibrary::Instance().Execute(r)["id"]);
}

// A supergroup made by `owner` with `members` (the fake's own request: no
// client makes one here). Its chat id, as everyone sees it.
std::string CreateSupergroup(int64_t owner, const std::string& title, const std::vector<int64_t>& members) {
    TdObject r = TdObject::MakeObject();
    r.Set("@type", TdObject("fakeCreateSupergroup"));
    r.Set("owner", TdObject(owner));
    r.Set("title", TdObject(title));
    TdObject ids = TdObject::MakeArray();
    for (int64_t m : members) ids.Append(TdObject(m));
    r.Set("member_ids", ids);
    return std::to_string(TdInt(TdJsonLibrary::Instance().Execute(r)["id"]));
}

// Reactions on a message, as its readers leave them (the fake's own
// request): each emoji with its count, "paid" for the paid star and
// "custom" for a custom emoji. The fake's answer.
TdObject SetReactions(const std::string& messageId, const std::vector<std::pair<std::string, int>>& reactions) {
    TdObject r = TdObject::MakeObject();
    r.Set("@type", TdObject("fakeSetReactions"));
    r.Set("message_id", TdObject(static_cast<int64_t>(std::stoll(messageId))));
    TdObject list = TdObject::MakeArray();
    for (const auto& e : reactions) {
        TdObject one = TdObject::MakeObject();
        one.Set("emoji", TdObject(e.first));
        one.Set("count", TdObject(static_cast<int64_t>(e.second)));
        list.Append(one);
    }
    r.Set("reactions", list);
    return TdJsonLibrary::Instance().Execute(r);
}

// A file to send: a few bytes under `base`.
std::string WriteFile(const fs::path& base, const std::string& name) {
    const std::string path = UltraCanvas::PathToUtf8(base / UltraCanvas::PathFromUtf8(name));
    std::FILE* f = UltraCanvas::OpenFileUtf8(path, "wb");
    if (f) {
        std::fputs("not really media", f);
        std::fclose(f);
    }
    return path;
}

bool WaitAttachment(const std::function<void(UltraIMAttachmentCallback)>& start, UltraIMAttachment& out,
                    UltraIMResult* result = nullptr) {
    std::mutex mutex;
    std::condition_variable cv;
    bool done = false, ok = false;
    start([&](const UltraIMResult& r, const UltraIMAttachment& a) {
        std::lock_guard<std::mutex> lock(mutex);
        out = a;
        ok = r.success;
        if (result) *result = r;
        done = true;
        cv.notify_all();
    });
    std::unique_lock<std::mutex> lock(mutex);
    cv.wait_for(lock, std::chrono::seconds(10), [&]() { return done; });
    return ok;
}

void NameTdJson(const std::string& path) {
#if defined(_WIN32)
    _wputenv_s(L"ULTRAIM_TDJSON_PATH", UltraCanvas::PathFromUtf8(path).c_str());   // path-string-ok: wide path
#else
    setenv("ULTRAIM_TDJSON_PATH", path.c_str(), 1);
#endif
}

// Which libtdjson: the one ULTRAIM_TDJSON_PATH names, whatever is bundled.
// Before anything else - a library, once loaded, stays - and the variable
// stays on the stand-in: with a developer's own set to the real TDLib, the
// tests that follow would be talking to Telegram.
void TestLibraryNamed() {
    TdJsonLibrary& library = TdJsonLibrary::Instance();
    const fs::path fake = UltraCanvas::PathFromUtf8(ULTRAIM_TEST_FAKE_TDJSON);
    // The bundled one: a library that loads, told apart by how it is written.
    const std::string bundled = UltraCanvas::PathToUtf8(fake.parent_path() / "." / fake.filename());
    CHECK(fs::exists(UltraCanvas::PathFromUtf8(bundled)));
    CHECK(bundled != ULTRAIM_TEST_FAKE_TDJSON);

    // One that is not there: said so, and the bundled one is left alone.
    const std::string missing = UltraCanvas::PathToUtf8(fake.parent_path() / "no-such-tdjson");
    NameTdJson(missing);
    std::string error;
    CHECK(!library.Load({bundled}, error));
    CHECK(!library.IsLoaded());
    CHECK(error.find("ULTRAIM_TDJSON_PATH") != std::string::npos);
    CHECK(error.find(missing) != std::string::npos);
    CHECK(error.find(bundled) == std::string::npos);

    NameTdJson(ULTRAIM_TEST_FAKE_TDJSON);
    CHECK(library.Load({bundled}, error));
    CHECK(library.GetPath() == ULTRAIM_TEST_FAKE_TDJSON);
}

void TestTelegram() {
    std::string error;
    CHECK(TdJsonLibrary::Instance().Load({ULTRAIM_TEST_FAKE_TDJSON}, error));
    CHECK(TdJsonLibrary::Instance().GetVersion() == "fake");
    const int64_t aliceId = AddAccount("15550001", "Alice", "alice", "");
    const int64_t bobId = AddAccount("15550002", "Bob", "bob", "hunter2", "/pictures/bob.jpg");
    const int64_t erinId = AddAccount("15550004", "Erin", "erin", "hunter4");

    const fs::path base = fs::temp_directory_path() / ("ultraim-telegram-" + std::to_string(::rand()));
    std::error_code ec;
    fs::remove_all(base, ec);
    Events aliceEvents, bobEvents, carolEvents, erinEvents;
    auto alice = Device(base / "alice", aliceEvents);
    auto bob = Device(base / "bob", bobEvents);
    auto carol = Device(base / "carol", carolEvents);
    auto erin = Device(base / "erin", erinEvents);
    CHECK(!alice->HasStoredSession());
    CHECK(alice->GetLoginType() == UltraIMLoginType::PhoneOTP);

    // Sign-in in steps. Without API credentials, refused at once.
    UltraIMCredentials noKeys = Phone("+1 555 0001");
    noKeys.apiId.clear();
    UltraIMResult r = SignIn(*alice, noKeys);
    CHECK(!r && r.code == UltraIMResultCode::InvalidArgument);
    r = SignIn(*alice, Phone("+1 555 0001"));
    CHECK(!r && r.code == UltraIMResultCode::NeedsInput);
    CHECK(alice->GetAuthStep() == UltraIMAuthStep::Code);
    // To the app the number is signed in on first, said so; SMS offered next.
    CHECK(alice->GetAuthHint().find("Telegram apps") != std::string::npos);
    CHECK(alice->GetAuthResendHint() == "Send it by SMS instead");
    CHECK(aliceEvents.WaitFor([](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::AuthStepChange && e.authStep == UltraIMAuthStep::Code;
    }));
    {
        std::mutex mutex;
        std::condition_variable cv;
        bool done = false;
        UltraIMResult resent;
        alice->ResendAuthCode([&](const UltraIMResult& rr) {
            std::lock_guard<std::mutex> lock(mutex);
            resent = rr;
            done = true;
            cv.notify_all();
        });
        std::unique_lock<std::mutex> lock(mutex);
        CHECK(cv.wait_for(lock, std::chrono::seconds(10), [&]() { return done; }) && resent);
    }
    CHECK(aliceEvents.WaitFor([](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::AuthStepChange && e.errorText.find("SMS") != std::string::npos;
    }));
    CHECK(alice->GetAuthHint().find("SMS") != std::string::npos);
    CHECK(alice->GetAuthResendHint().empty());        // no way after SMS
    {
        UltraIMResult again;
        alice->ResendAuthCode([&](const UltraIMResult& rr) { again = rr; });
        CHECK(!again && again.code == UltraIMResultCode::CapabilityMissing);
    }
    r = SignIn(*alice, Code("00000"));
    CHECK(!r && r.code == UltraIMResultCode::AuthFailed && r.message == "PHONE_CODE_INVALID");
    CHECK(alice->GetAuthStep() == UltraIMAuthStep::Code);            // still asking
    r = SignIn(*alice, Code("12345"));
    CHECK(r);
    CHECK(alice->GetConnectionState() == UltraIMConnectionState::Connected);
    CHECK(alice->GetLocalUserId() == std::to_string(aliceId));
    CHECK(alice->GetAuthStep() == UltraIMAuthStep::Idle);
    CHECK(alice->HasStoredSession());

    // The two-step password: wrong, then right.
    CHECK(SignIn(*bob, Phone("+15550002")).code == UltraIMResultCode::NeedsInput);
    r = SignIn(*bob, Code("12345"));
    CHECK(!r && r.code == UltraIMResultCode::NeedsInput && bob->GetAuthStep() == UltraIMAuthStep::Password);
    CHECK(bob->GetAuthHint().find("the usual") != std::string::npos);
    UltraIMCredentials pass;
    pass.password = "hunter3";
    r = SignIn(*bob, pass);
    CHECK(!r && r.code == UltraIMResultCode::AuthFailed);
    pass.password = "hunter2";
    CHECK(SignIn(*bob, pass));
    CHECK(bob->GetLocalUserId() == std::to_string(bobId));

    // A number Telegram does not know: registering, with a name.
    CHECK(SignIn(*carol, Phone("+15550003")).code == UltraIMResultCode::NeedsInput);
    r = SignIn(*carol, Code("12345"));
    CHECK(!r && carol->GetAuthStep() == UltraIMAuthStep::Registration);
    UltraIMCredentials name;
    name.displayName = "Carol Smith";
    CHECK(SignIn(*carol, name));
    const std::string carolId = carol->GetLocalUserId();
    CHECK(!carolId.empty());

    // A QR code instead of the number: the step OtherDevice, its hint the
    // link to show. No number and no QR code asked for is refused at once.
    UltraIMCredentials nothing = Phone(std::string());
    r = SignIn(*erin, nothing);
    CHECK(!r && r.code == UltraIMResultCode::NotAuthenticated);
    r = SignIn(*erin, QrCode());
    CHECK(!r && r.code == UltraIMResultCode::NeedsInput);
    CHECK(erin->GetAuthStep() == UltraIMAuthStep::OtherDevice);
    std::string link = erin->GetAuthHint();
    CHECK(link.rfind("tg://login?token=", 0) == 0);
    CHECK(r.message == link);
    CHECK(erin->GetAuthResendHint().empty());
    CHECK(erinEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::AuthStepChange && e.authStep == UltraIMAuthStep::OtherDevice &&
               e.errorText == link;
    }));
    // A number while the QR code waits starts over with it (TDLib takes
    // none in that state) - and the QR code can be asked for in its turn in
    // place of the code that never comes.
    r = SignIn(*erin, Phone("+15550004"));
    CHECK(!r && r.code == UltraIMResultCode::NeedsInput && erin->GetAuthStep() == UltraIMAuthStep::Code);
    r = SignIn(*erin, QrCode());
    CHECK(!r && r.code == UltraIMResultCode::NeedsInput && erin->GetAuthStep() == UltraIMAuthStep::OtherDevice);
    CHECK(erin->GetAuthHint() != link);           // a fresh one
    const std::string earlier = link;
    link = erin->GetAuthHint();
    // Telegram replaces the link before it expires: the new one as AuthStepChange.
    CHECK(TdType(OtherDevice("fakeRefreshLoginToken", "tg://login?token=nobody")) == "error");
    CHECK(TdType(OtherDevice("fakeRefreshLoginToken", link)) == "ok");
    UltraIMEvent refreshed;
    CHECK(erinEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::AuthStepChange && e.authStep == UltraIMAuthStep::OtherDevice &&
               e.errorText != link && e.errorText != earlier && e.errorText.rfind("tg://login?token=", 0) == 0;
    }, &refreshed));
    link = refreshed.errorText;
    CHECK(erin->GetAuthHint() == link);
    // Scanned by the app signed in as Dave: on to the two-step password, with
    // no SignIn pending - the step arrives as the event alone.
    CHECK(TdType(OtherDevice("fakeScanLoginToken", link, "+1 555 0004")) == "ok");
    CHECK(erinEvents.WaitFor([](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::AuthStepChange && e.authStep == UltraIMAuthStep::Password;
    }));
    CHECK(erin->GetAuthStep() == UltraIMAuthStep::Password);
    pass.password = "hunter4";
    CHECK(SignIn(*erin, pass));
    CHECK(erin->GetConnectionState() == UltraIMConnectionState::Connected);
    CHECK(erin->GetLocalUserId() == std::to_string(erinId));
    CHECK(erin->HasStoredSession());

    // Finding people.
    UltraIMConversation dm, again, none;
    UltraIMResult found;
    CHECK(!WaitConversation([&](UltraIMConversationCallback cb) { alice->AddContact("@nobody", cb); }, none, &found));
    CHECK(found.code == UltraIMResultCode::NotFound);
    // Bob's profile picture is asked for as soon as Alice finds him - and
    // that first download fails, as when a connection drops: it is tried
    // again, and the picture is there further down all the same.
    {
        TdObject failNext = TdObject::MakeObject();
        failNext.Set("@type", TdObject("fakeFailDownloads"));
        failNext.Set("count", TdObject(static_cast<int64_t>(1)));
        CHECK(TdType(TdJsonLibrary::Instance().Execute(failNext)) == "ok");
    }
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { alice->AddContact("@bob", cb); }, dm));
    CHECK(!dm.isGroup && dm.directContactId == std::to_string(bobId) && dm.title == "Bob");
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { alice->AddContact("+1 (555) 000-2", cb); }, again));
    CHECK(again.conversationId == dm.conversationId);
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { alice->AddContact("t.me/bob", cb); }, again));
    CHECK(again.conversationId == dm.conversationId);
    CHECK(UltraIM_HasCapability(alice->GetCapabilities(), UltraIMCapabilityFlags::ImageMessages));
    CHECK(UltraIM_HasCapability(alice->GetCapabilities(), UltraIMCapabilityFlags::FileTransfer));

    // A message: delivered under our client id, then its echo; Bob gets it.
    UltraIMSendOptions o1;
    o1.clientMessageId = "alice-1";
    CHECK(alice->SendText(dm.conversationId, "hi bob", o1));
    UltraIMEvent sent, echo, got;
    CHECK(aliceEvents.WaitFor([](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::MessageDelivered && e.message.clientMessageId == "alice-1" &&
               e.deliveryStatus == UltraIMDeliveryStatus::Sent;
    }, &sent));
    CHECK(!sent.message.messageId.empty() && sent.message.messageId != "alice-1");
    CHECK(aliceEvents.WaitFor([](const UltraIMEvent& e) {
        return IsReceived(e, "hi bob") && e.message.clientMessageId == "alice-1";
    }, &echo));
    CHECK(echo.message.isOwn && echo.message.messageId == sent.message.messageId);
    CHECK(bobEvents.WaitFor([](const UltraIMEvent& e) { return IsReceived(e, "hi bob"); }, &got));
    CHECK(got.message.senderName == "Alice" && !got.message.isOwn);
    CHECK(got.conversationId == std::to_string(aliceId));   // Bob's view of the chat
    CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::ConversationUpdate && e.conversationId == got.conversationId &&
               e.conversation.unreadCount == 1 && e.conversation.lastMessageSnippet == "hi bob";
    }));
    // Bob's profile picture: fetched by itself, and the conversation - in
    // the list now that it has a message - says so.
    CHECK(aliceEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::ConversationUpdate && e.conversationId == dm.conversationId &&
               e.conversation.avatarPath == "/pictures/bob.jpg";
    }));
    {
        std::vector<UltraIMConversation> listed;
        alice->FetchConversations([&](const UltraIMResult&, const std::vector<UltraIMConversation>& l) { listed = l; });
        CHECK(listed.size() == 1 && listed.front().avatarPath == "/pictures/bob.jpg");
        std::vector<UltraIMContact> contacts;
        alice->FetchContacts([&](const UltraIMResult&, const std::vector<UltraIMContact>& l) { contacts = l; });
        CHECK(contacts.size() == 1 && contacts.front().avatarPath == "/pictures/bob.jpg");
    }

    // Bob reads it: Alice's message turns read.
    CHECK(bob->MarkRead(got.conversationId, ""));
    CHECK(aliceEvents.WaitFor([](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::MessageDelivered && e.message.clientMessageId == "alice-1" &&
               e.deliveryStatus == UltraIMDeliveryStatus::Read;
    }));

    // Typing, an edit, a deletion, a reply.
    CHECK(bob->SetTyping(got.conversationId, true));
    CHECK(aliceEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::TypingChange && e.isTyping && e.contactId == std::to_string(bobId);
    }));
    CHECK(alice->EditMessage(dm.conversationId, sent.message.messageId, "hi bob!"));
    CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::MessageUpdate && e.message.messageId == got.message.messageId &&
               e.message.text == "hi bob!" && e.message.isEdited;
    }));
    CHECK(aliceEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::MessageUpdate && e.message.clientMessageId == "alice-1";
    }));
    // Reactions, as a channel's readers leave them: each emoji with its
    // count, the paid star first and then the most chosen, a custom emoji
    // left out; and gone again when they are taken back.
    {
        const std::string star = "\xE2\xAD\x90", heart = "\xE2\x9D\xA4\xEF\xB8\x8F",
                          thumbs = "\xF0\x9F\x91\x8D";
        CHECK(TdType(SetReactions(got.message.messageId, {{thumbs, 3}, {"custom", 9}, {heart, 5}, {"paid", 2}})) == "ok");
        const std::vector<std::pair<std::string, int>> expected = {{star, 2}, {heart, 5}, {thumbs, 3}};
        CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) {
            return e.type == UltraIMEventType::MessageUpdate && e.message.messageId == got.message.messageId &&
                   e.message.reactions == expected && e.message.text == "hi bob!";
        }));
        CHECK(aliceEvents.WaitFor([&](const UltraIMEvent& e) {
            return e.type == UltraIMEventType::MessageUpdate && e.message.messageId == sent.message.messageId &&
                   e.message.reactions == expected;
        }));
        CHECK(TdType(SetReactions(got.message.messageId, {})) == "ok");
        CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) {
            return e.type == UltraIMEventType::MessageUpdate && e.message.messageId == got.message.messageId &&
                   e.message.reactions.empty();
        }));
        CHECK(TdType(SetReactions("1", {{thumbs, 1}})) != "ok");     // no such message
    }
    // Reporting, in Telegram's steps: the chat as a whole first asks for a
    // reason; Spam then wants the messages, and with one named is made;
    // Other asks for words, which it needs.
    {
        CHECK(bob->CanReport());
        const std::string there = got.conversationId, id = got.message.messageId;
        const auto report = [&](const std::vector<std::string>& ids, const std::string& option, const std::string& text,
                                UltraIMResult& r, UltraIMReportState& state) {
            std::promise<std::pair<UltraIMResult, UltraIMReportState>> p;
            auto f = p.get_future();
            bob->Report(there, ids, option, text, [&p](const UltraIMResult& result, const UltraIMReportState& s) {
                p.set_value({result, s});
            });
            CHECK(f.wait_for(std::chrono::seconds(10)) == std::future_status::ready);
            auto answer = f.get();
            r = answer.first;
            state = answer.second;
        };
        UltraIMResult r;
        UltraIMReportState state;
        report({}, "", "", r, state);
        CHECK(r.success && state.step == UltraIMReportStep::ChooseOption && state.title == "Report");
        CHECK(state.options.size() == 2 && state.options[0].text == "Spam" && state.options[1].text == "Other");
        const std::string spam = state.options.empty() ? "" : state.options[0].id;
        const std::string other = state.options.size() < 2 ? "" : state.options[1].id;
        report({}, spam, "", r, state);
        CHECK(r.success && state.step == UltraIMReportStep::ChooseMessages);
        report({id}, spam, "", r, state);
        CHECK(r.success && state.step == UltraIMReportStep::Done);
        TdObject last = TdObject::MakeObject();
        last.Set("@type", TdObject("fakeLastReport"));
        last = TdJsonLibrary::Instance().Execute(last);
        CHECK(last["option_id"].GetString() == spam && last["message_ids"].GetElements().size() == 1 &&
              std::to_string(TdInt(last["message_ids"].GetElements()[0])) == id);
        report({}, other, "", r, state);
        CHECK(r.success && state.step == UltraIMReportStep::AddText && !state.textOptional && !state.optionId.empty());
        const std::string words = state.optionId;
        report({}, words, "Pretends to be my bank", r, state);
        CHECK(r.success && state.step == UltraIMReportStep::Done);
        last = TdObject::MakeObject();
        last.Set("@type", TdObject("fakeLastReport"));
        last = TdJsonLibrary::Instance().Execute(last);
        CHECK(last["text"].GetString() == "Pretends to be my bank" && last["message_ids"].GetElements().empty());
        report({"not-a-message"}, spam, "", r, state);
        CHECK(!r && r.code == UltraIMResultCode::InvalidArgument);
    }
    // Blocking people: Bob blocks Alice and Carol (on his list by name, the
    // last first), not himself; unblocked, Alice is off it.
    {
        const auto blockedOf = [&](TelegramProvider* who, UltraIMResult& r) {
            std::promise<std::pair<UltraIMResult, std::vector<UltraIMContact>>> p;
            auto f = p.get_future();
            who->FetchBlockedContacts([&p](const UltraIMResult& result, const std::vector<UltraIMContact>& l) {
                p.set_value({result, l});
            });
            CHECK(f.wait_for(std::chrono::seconds(10)) == std::future_status::ready);
            auto answer = f.get();
            r = answer.first;
            return answer.second;
        };
        const std::string a = std::to_string(aliceId);
        UltraIMResult r;
        CHECK(blockedOf(bob.get(), r).empty() && r.success);
        CHECK(Await([&](UltraIMResultCallback cb) { bob->BlockContact(a, cb); }).success);
        CHECK(Await([&](UltraIMResultCallback cb) { bob->BlockContact(carolId, cb); }).success);
        std::vector<UltraIMContact> list = blockedOf(bob.get(), r);
        CHECK(r.success && list.size() == 2);
        CHECK(list.size() == 2 && list[0].contactId == carolId && list[0].displayName == "Carol Smith" &&
              list[1].contactId == a);
        UltraIMResult self = Await([&](UltraIMResultCallback cb) { bob->BlockContact(std::to_string(bobId), cb); });
        CHECK(!self && self.code == UltraIMResultCode::InvalidArgument);
        CHECK(Await([&](UltraIMResultCallback cb) { bob->UnblockContact(a, cb); }).success);
        list = blockedOf(bob.get(), r);
        CHECK(r.success && list.size() == 1 && !list.empty() && list[0].contactId == carolId);
        CHECK(Await([&](UltraIMResultCallback cb) { bob->UnblockContact(carolId, cb); }).success);
        CHECK(blockedOf(bob.get(), r).empty());
    }
    // Reacting: one's own emoji on a message, seen by both sides and marked
    // as given on one's own only; one each, so another takes its place.
    {
        using Reactions = std::vector<std::pair<std::string, int>>;
        const std::string thumbs = "\xF0\x9F\x91\x8D", fire = "\xF0\x9F\x94\xA5", star = "\xE2\xAD\x90",
                          balloon = "\xF0\x9F\x8E\x88";
        CHECK(UltraIM_HasCapability(bob->GetCapabilities(), UltraIMCapabilityFlags::Reactions));
        const std::string there = got.conversationId, id = got.message.messageId;
        const auto shows = [&id](Events& events, const Reactions& all, const std::vector<std::string>& own) {
            return events.WaitFor([&](const UltraIMEvent& e) {
                return e.type == UltraIMEventType::MessageUpdate && e.message.messageId == id &&
                       e.message.reactions == all && e.message.ownReactions == own && e.message.text == "hi bob!";
            });
        };
        const auto give = [&](const std::string& messageId, const std::string& emoji, bool chosen) {
            return Await([&](UltraIMResultCallback done) {
                bob->SetReaction(there, messageId, emoji, chosen, std::move(done));
            });
        };
        CHECK(TdType(SetReactions(id, {{thumbs, 3}, {"paid", 2}})) == "ok");
        CHECK(shows(bobEvents, {{star, 2}, {thumbs, 3}}, {}));
        CHECK(give(id, thumbs, true));
        CHECK(shows(bobEvents, {{star, 2}, {thumbs, 4}}, {thumbs}));
        CHECK(shows(aliceEvents, {{star, 2}, {thumbs, 4}}, {}));        // hers to see, not her own
        CHECK(give(id, fire, true));
        CHECK(shows(bobEvents, {{star, 2}, {thumbs, 3}, {fire, 1}}, {fire}));
        CHECK(give(id, fire, false));
        CHECK(give(id, fire, false));                                     // gone already: nothing to do
        CHECK(shows(aliceEvents, {{star, 2}, {thumbs, 3}}, {}));

        // The star costs money and stays: never sent. What is not offered,
        // and a message or a chat that is not there: refused, saying so.
        UltraIMResult refused = give(id, star, true);
        CHECK(refused.code == UltraIMResultCode::PermissionDenied && !refused.message.empty());
        CHECK(!give(id, balloon, true));
        CHECK(!give(id, "", true));
        CHECK(!give("424242", thumbs, true));

        // What can be given: each emoji once, the most used first, the
        // custom one that takes Premium left out.
        std::vector<std::string> offered;
        CHECK(Await([&](UltraIMResultCallback done) {
            bob->FetchReactionChoices(there, id, [&offered, done](const UltraIMResult& r, const std::vector<std::string>& emoji) {
                offered = emoji;
                done(r);
            });
        }));
        CHECK(offered.size() == 24 && offered.front() == thumbs);
        CHECK(std::set<std::string>(offered.begin(), offered.end()).size() == offered.size());
        CHECK(TdType(SetReactions(id, {})) == "ok");
    }
    UltraIMSendOptions o2;
    o2.clientMessageId = "alice-2";
    CHECK(alice->SendText(dm.conversationId, "oops", o2));
    UltraIMEvent oops;
    CHECK(bobEvents.WaitFor([](const UltraIMEvent& e) { return IsReceived(e, "oops"); }, &oops));
    CHECK(aliceEvents.WaitFor([](const UltraIMEvent& e) { return IsReceived(e, "oops"); }, &oops));
    // Telegram's rules: anything for oneself, one's own for everyone.
    UltraIMDeleteChoices choices = alice->GetDeleteChoices(dm.conversationId, oops.message.messageId);
    CHECK(choices.forMe && choices.forEveryone);
    choices = bob->GetDeleteChoices(got.conversationId, oops.message.messageId);
    CHECK(choices.forMe && !choices.forEveryone);
    CHECK(!bob->GetDeleteChoices(got.conversationId, "424242").forMe);     // no such message
    CHECK(alice->DeleteMessage(dm.conversationId, oops.message.messageId, UltraIMDeleteScope::ForEveryone));
    CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::MessageDelete && e.message.messageId == oops.message.messageId;
    }));
    UltraIMSendOptions reply;
    reply.replyToMessageId = got.message.messageId;
    CHECK(bob->SendText(got.conversationId, "hi alice", reply));
    UltraIMEvent answered;
    CHECK(aliceEvents.WaitFor([](const UltraIMEvent& e) { return IsReceived(e, "hi alice"); }, &answered));
    CHECK(answered.message.replyTo.messageId == sent.message.messageId);
    CHECK(answered.message.replyTo.senderId == std::to_string(aliceId));

    // A photo: the sender's echo points at the file; the other side gets the
    // message first, then its picture - fetched by itself - as an update.
    const std::string picture = WriteFile(base, "pic.jpg");
    const std::string clip = WriteFile(base, "clip.mp4");
    const std::string notes = WriteFile(base, "notes.pdf");
    const std::string voice = WriteFile(base, "voice.opus");
    const std::string wave = WriteFile(base, "voice.wav");
    UltraIMSendOptions o3;
    o3.clientMessageId = "alice-photo";
    CHECK(alice->SendImage(dm.conversationId, UltraCanvas::PathToUtf8(base / "missing.jpg"), "", o3).code ==
          UltraIMResultCode::InvalidArgument);
    CHECK(alice->SendImage(dm.conversationId, picture, "look", o3));
    UltraIMEvent photoSent, photoEcho, photoGot, photoHere;
    CHECK(aliceEvents.WaitFor([](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::MessageDelivered && e.message.clientMessageId == "alice-photo" &&
               e.deliveryStatus == UltraIMDeliveryStatus::Sent;
    }, &photoSent));
    CHECK(aliceEvents.WaitFor([](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::MessageReceive && e.message.clientMessageId == "alice-photo";
    }, &photoEcho));
    CHECK(photoEcho.message.type == UltraIMMessageType::Image && photoEcho.message.text == "look");
    CHECK(photoEcho.message.attachment.isDownloaded && photoEcho.message.attachment.localPath == picture);
    CHECK(photoEcho.message.attachment.width == 800 && photoEcho.message.attachment.height == 600);
    CHECK(bobEvents.WaitFor([](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::MessageReceive && e.message.type == UltraIMMessageType::Image;
    }, &photoGot));
    CHECK(photoGot.message.text == "look" && photoGot.message.senderAvatarPath.empty());   // Alice has no picture
    CHECK(photoGot.message.attachment.width == 800 && !photoGot.message.attachment.remoteUrl.empty());
    CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::MessageUpdate && e.message.messageId == photoGot.message.messageId &&
               e.message.attachment.isDownloaded;
    }, &photoHere));
    CHECK(photoHere.message.attachment.localPath == picture && photoHere.message.type == UltraIMMessageType::Image);
    // The photo's caption changed, taken away and put back: not a text's request.
    for (const std::string caption : {"look here", "", "look"}) {
        CHECK(alice->EditMessage(dm.conversationId, photoSent.message.messageId, caption));
        CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) {
            return e.type == UltraIMEventType::MessageUpdate && e.message.messageId == photoGot.message.messageId &&
                   e.message.isEdited && e.message.text == caption && e.message.type == UltraIMMessageType::Image;
        }));
    }
    // One Telegram refuses is told, with the words that stand.
    CHECK(alice->EditMessage(dm.conversationId, "4095", "nobody has it"));
    UltraIMEvent refused;
    CHECK(aliceEvents.WaitFor([](const UltraIMEvent& e) { return e.type == UltraIMEventType::MessageEditFailed; }, &refused));
    CHECK(refused.message.messageId == "4095" && refused.conversationId == dm.conversationId && !refused.errorText.empty());
    CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::ConversationUpdate && e.conversationId == got.conversationId &&
               e.conversation.lastMessageSnippet == "[photo] look";
    }));
    // Bob's messages to Alice carry his picture.
    CHECK(bob->SendText(got.conversationId, "nice", UltraIMSendOptions()));
    UltraIMEvent nice;
    CHECK(aliceEvents.WaitFor([](const UltraIMEvent& e) { return IsReceived(e, "nice"); }, &nice));
    CHECK(nice.message.senderAvatarPath == "/pictures/bob.jpg");

    // A video: its preview picture comes by itself, the video when asked for.
    CHECK(alice->SendVideo(dm.conversationId, clip, "", UltraIMSendOptions()));
    UltraIMEvent videoGot, videoThumb, videoHere;
    CHECK(bobEvents.WaitFor([](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::MessageReceive && e.message.type == UltraIMMessageType::Video;
    }, &videoGot));
    CHECK(videoGot.message.attachment.fileName == "clip.mp4" && videoGot.message.attachment.durationSeconds == 12.0);
    CHECK(videoGot.message.attachment.width == 640 && !videoGot.message.attachment.isDownloaded);
    CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::MessageUpdate && e.message.messageId == videoGot.message.messageId &&
               !e.message.attachment.thumbnailPath.empty();
    }, &videoThumb));
    CHECK(videoThumb.message.attachment.thumbnailPath == clip + ".thumb.jpg" && !videoThumb.message.attachment.isDownloaded);
    UltraIMAttachment fetched;
    UltraIMResult fetchResult;
    CHECK(!WaitAttachment([&](UltraIMAttachmentCallback cb) { bob->DownloadAttachment(got.conversationId, got.message.messageId, cb); },
                          fetched, &fetchResult));
    CHECK(fetchResult.code == UltraIMResultCode::NotFound);      // a text has none
    CHECK(WaitAttachment([&](UltraIMAttachmentCallback cb) { bob->DownloadAttachment(got.conversationId, videoGot.message.messageId, cb); },
                         fetched));
    CHECK(fetched.isDownloaded && fetched.localPath == clip && fetched.fileName == "clip.mp4");
    CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::MessageUpdate && e.message.messageId == videoGot.message.messageId &&
               e.message.attachment.isDownloaded;
    }, &videoHere));
    CHECK(videoHere.message.attachment.localPath == clip && videoHere.message.attachment.thumbnailPath == clip + ".thumb.jpg");
    // Asked again: answered from disk.
    CHECK(WaitAttachment([&](UltraIMAttachmentCallback cb) { bob->DownloadAttachment(got.conversationId, videoGot.message.messageId, cb); },
                         fetched));
    CHECK(fetched.localPath == clip);

    // A file: its name, and the file when asked for.
    CHECK(alice->SendFile(dm.conversationId, notes, UltraIMSendOptions()));
    UltraIMEvent fileGot;
    CHECK(bobEvents.WaitFor([](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::MessageReceive && e.message.type == UltraIMMessageType::File;
    }, &fileGot));
    CHECK(fileGot.message.attachment.fileName == "notes.pdf" && !fileGot.message.attachment.isDownloaded);
    CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::ConversationUpdate && e.conversationId == got.conversationId &&
               e.conversation.lastMessageSnippet == "[file] notes.pdf";
    }));
    CHECK(WaitAttachment([&](UltraIMAttachmentCallback cb) { bob->DownloadAttachment(got.conversationId, fileGot.message.messageId, cb); },
                         fetched));
    CHECK(fetched.localPath == notes && fetched.isDownloaded);
    // A voice note: Telegram's own, with its length; a recording that is not
    // Ogg Opus goes as a file.
    CHECK(UltraIM_HasCapability(alice->GetCapabilities(), UltraIMCapabilityFlags::VoiceNotes));
    {
        UltraIMSendOptions o;
        o.durationSeconds = 3.4;
        CHECK(alice->SendVoiceNote(dm.conversationId, voice, o));
        UltraIMEvent voiceGot;
        CHECK(bobEvents.WaitFor([](const UltraIMEvent& e) {
            return e.type == UltraIMEventType::MessageReceive && e.message.type == UltraIMMessageType::Audio;
        }, &voiceGot));
        CHECK(voiceGot.message.attachment.durationSeconds == 3.0 && voiceGot.message.attachment.mimeType == "audio/ogg");
        CHECK(alice->SendVoiceNote(dm.conversationId, wave, o));
        CHECK(bobEvents.WaitFor([](const UltraIMEvent& e) {
            return e.type == UltraIMEventType::MessageReceive && e.message.type == UltraIMMessageType::File &&
                   e.message.attachment.fileName == "voice.wav";
        }));
    }
    // History brings the attachments back with their files.
    {
        const auto recent = Fetch(*bob, got.conversationId, "", 10);
        int pictures = 0;
        for (const auto& m : recent) {
            if (m.type == UltraIMMessageType::Image && m.attachment.localPath == picture) ++pictures;
        }
        CHECK(pictures == 1);
    }

    // A group of three, by username and by phone number.
    UltraIMConversation group;
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) {
        alice->CreateGroup("Team", {"@bob", "+15550003"}, cb);
    }, group));
    CHECK(group.isGroup && group.title == "Team");
    CHECK(carolEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::ConversationUpdate && e.conversationId == group.conversationId &&
               e.conversation.isGroup && e.conversation.title == "Team";
    }));
    CHECK(carolEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::MessageReceive && e.message.type == UltraIMMessageType::SystemEvent &&
               e.message.text == "Alice created the group \"Team\"";
    }));
    CHECK(carol->SendText(group.conversationId, "hi team", UltraIMSendOptions()));
    CHECK(aliceEvents.WaitFor([&](const UltraIMEvent& e) {
        return IsReceived(e, "hi team") && e.conversationId == group.conversationId && e.message.senderName == "Carol Smith";
    }));
    CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) { return IsReceived(e, "hi team"); }));

    // History: more than one page of it, paged back.
    for (int i = 0; i < 30; ++i) alice->SendText(dm.conversationId, "message " + std::to_string(i), UltraIMSendOptions());
    CHECK(bobEvents.WaitFor([](const UltraIMEvent& e) { return IsReceived(e, "message 29"); }));
    const auto page = Fetch(*bob, got.conversationId, "", 25);
    CHECK(page.size() == 25);
    if (!page.empty()) CHECK(page.back().text == "message 29");
    bool ordered = true;
    for (size_t i = 1; i < page.size(); ++i) ordered = ordered && page[i - 1].timestampMs <= page[i].timestampMs;
    CHECK(ordered);
    if (!page.empty()) {
        const auto older = Fetch(*bob, got.conversationId, page.front().messageId, 50);
        CHECK(older.size() == 13);      // hi bob!, hi alice, the photo, nice, the video, the file, the voice
                                        // note, the recording sent as a file, messages 0-4
        if (!older.empty()) CHECK(older.front().text == "hi bob!" && older.back().text == "message 4");
    }

    std::vector<UltraIMConversation> list;
    alice->FetchConversations([&](const UltraIMResult&, const std::vector<UltraIMConversation>& l) { list = l; });
    CHECK(list.size() == 2);
    if (list.size() == 2) CHECK(list[0].conversationId == dm.conversationId);   // the newest message first

    // Searching a chat: Telegram's own search, newest first, by words and by kind.
    CHECK(UltraIM_HasCapability(bob->GetCapabilities(), UltraIMCapabilityFlags::SearchMessages));
    CHECK(alice->SendText(dm.conversationId, "the plan: https://example.com/plan", UltraIMSendOptions()));
    CHECK(bobEvents.WaitFor([](const UltraIMEvent& e) { return IsReceived(e, "the plan: https://example.com/plan"); }));
    {
        UltraIMResult result;
        UltraIMSearchPage found = Search(*bob, got.conversationId, "Message 2", UltraIMSearchKind::AnyKind, 50, "", &result);
        CHECK(result && found.messages.size() == 11 && found.nextCursor.empty());   // 2 and 20 to 29
        if (found.messages.size() == 11)
            CHECK(found.messages.front().text == "message 29" && found.messages.back().text == "message 2");
        if (!found.messages.empty())
            CHECK(found.messages[0].conversationId == got.conversationId && !found.messages[0].senderName.empty());

        // A page at a time: the cursor is where the next one starts.
        found = Search(*bob, got.conversationId, "message", UltraIMSearchKind::AnyKind, 4);
        CHECK(found.messages.size() == 4 && !found.nextCursor.empty());
        if (found.messages.size() == 4) CHECK(found.messages[0].text == "message 29" && found.messages[3].text == "message 26");
        found = Search(*bob, got.conversationId, "message", UltraIMSearchKind::AnyKind, 4, found.nextCursor);
        CHECK(found.messages.size() == 4);
        if (found.messages.size() == 4) CHECK(found.messages[0].text == "message 25" && found.messages[3].text == "message 22");
        CHECK(Search(*bob, got.conversationId, "nowhere to be found").messages.empty());

        found = Search(*bob, got.conversationId, "", UltraIMSearchKind::Images);
        CHECK(found.messages.size() == 1);
        if (!found.messages.empty())
            CHECK(found.messages[0].type == UltraIMMessageType::Image && found.messages[0].attachment.localPath == picture);
        found = Search(*bob, got.conversationId, "", UltraIMSearchKind::Videos);
        CHECK(found.messages.size() == 1);
        if (!found.messages.empty()) CHECK(found.messages[0].type == UltraIMMessageType::Video);
        CHECK(Search(*bob, got.conversationId, "", UltraIMSearchKind::Media).messages.size() == 2);
        found = Search(*bob, got.conversationId, "", UltraIMSearchKind::Files);
        CHECK(found.messages.size() == 2);      // newest first: the recording sent as a file, then notes.pdf
        if (found.messages.size() == 2)
            CHECK(found.messages[1].type == UltraIMMessageType::File && found.messages[1].attachment.fileName == "notes.pdf");
        CHECK(Search(*bob, got.conversationId, "NOTES", UltraIMSearchKind::Files).messages.size() == 1);
        found = Search(*bob, got.conversationId, "", UltraIMSearchKind::Audio);     // the voice note
        CHECK(found.messages.size() == 1);
        if (!found.messages.empty()) CHECK(found.messages[0].type == UltraIMMessageType::Audio);
        found = Search(*bob, got.conversationId, "", UltraIMSearchKind::Links);
        CHECK(found.messages.size() == 1);
        if (!found.messages.empty())
            CHECK(UltraIM_ExtractLinks(found.messages[0].text) == std::vector<std::string>{"https://example.com/plan"});

        // "Alice created the group" is no result; one chat at a time; a chat that is not there.
        found = Search(*alice, group.conversationId, "");
        CHECK(found.messages.size() == 1);
        if (!found.messages.empty()) CHECK(found.messages[0].text == "hi team");
        Search(*bob, "", "message", UltraIMSearchKind::AnyKind, 50, "", &result);
        CHECK(!result && result.code == UltraIMResultCode::CapabilityMissing);
        Search(*bob, "123456789", "message", UltraIMSearchKind::AnyKind, 50, "", &result);
        CHECK(!result && result.code == UltraIMResultCode::NotFound);
    }

    // Reacting to a message further back than the 300 a chat keeps: read
    // again once the reaction is given, so it shows there as well.
    {
        const std::string fire = "\xF0\x9F\x94\xA5";
        for (int i = 0; i < 310; ++i) alice->SendText(dm.conversationId, "more " + std::to_string(i), UltraIMSendOptions());
        CHECK(bobEvents.WaitFor([](const UltraIMEvent& e) { return IsReceived(e, "more 309"); }));
        CHECK(!bob->GetDeleteChoices(got.conversationId, got.message.messageId).forMe);      // not kept any more
        const size_t before = CountOf(bobEvents, [](const UltraIMEvent&) { return true; });
        CHECK(Await([&](UltraIMResultCallback done) {
            bob->SetReaction(got.conversationId, got.message.messageId, fire, true, std::move(done));
        }));
        CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) {
            return e.type == UltraIMEventType::MessageUpdate && e.message.messageId == got.message.messageId &&
                   e.message.ownReactions == std::vector<std::string>{fire} && &e >= &bobEvents.list[before];
        }));
    }

    // The group after it is made: its members and creator (the basic group's
    // full info), renamed by Carol; Carol may not take Bob out, Alice (who
    // made it) takes Carol out and adds her back; Bob leaves. Then Bob
    // deletes his chat with Alice: off his list, still on hers.
    {
        const std::string a = std::to_string(aliceId), b = std::to_string(bobId), g = group.conversationId;
        const auto groupUpdate = [&](const UltraIMEvent& e) {
            return e.type == UltraIMEventType::ConversationUpdate && e.conversationId == g;
        };
        const auto groupRemoved = [&](const UltraIMEvent& e) {
            return e.type == UltraIMEventType::ConversationRemove && e.conversationId == g;
        };
        UltraIMEvent seen;
        CHECK(aliceEvents.WaitFor([&](const UltraIMEvent& e) {
            return groupUpdate(e) && e.conversation.memberIds.size() == 3;
        }, &seen));
        CHECK(seen.conversation.ownerId == a);
        CHECK(seen.conversation.memberNames.count(b) && seen.conversation.memberNames[b] == "Bob");
        CHECK(seen.conversation.memberNames.count(carolId) && seen.conversation.memberNames[carolId] == "Carol Smith");

        UltraIMConversation renamed;
        CHECK(WaitConversation([&](UltraIMConversationCallback cb) { carol->RenameGroup(g, "Crew", cb); }, renamed));
        CHECK(renamed.title == "Crew");
        CHECK(aliceEvents.WaitFor([&](const UltraIMEvent& e) { return groupUpdate(e) && e.conversation.title == "Crew"; }));

        UltraIMResult refused = Await([&](UltraIMResultCallback cb) { carol->RemoveGroupMember(g, b, cb); });
        CHECK(!refused && refused.code == UltraIMResultCode::PermissionDenied);

        CHECK(Await([&](UltraIMResultCallback cb) { alice->RemoveGroupMember(g, carolId, cb); }).success);
        CHECK(carolEvents.WaitFor(groupRemoved));
        const size_t carolUpdates = CountOf(carolEvents, groupUpdate);
        UltraIMConversation back;
        CHECK(WaitConversation([&](UltraIMConversationCallback cb) { alice->AddGroupMembers(g, {"+15550003"}, cb); }, back));
        CHECK(std::find(back.memberIds.begin(), back.memberIds.end(), carolId) != back.memberIds.end());
        bool backInList = false;     // Carol's list has the group again
        for (int i = 0; i < 100 && !backInList; ++i) {
            backInList = CountOf(carolEvents, groupUpdate) > carolUpdates;
            if (!backInList) std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        CHECK(backInList);

        CHECK(Await([&](UltraIMResultCallback cb) { bob->LeaveConversation(g, cb); }).success);
        CHECK(bobEvents.WaitFor(groupRemoved));
        CHECK(aliceEvents.WaitFor([&](const UltraIMEvent& e) {
            return groupUpdate(e) && e.conversation.memberIds.size() == 2 &&
                   std::find(e.conversation.memberIds.begin(), e.conversation.memberIds.end(), b) == e.conversation.memberIds.end();
        }));

        CHECK(Await([&](UltraIMResultCallback cb) { bob->LeaveConversation(got.conversationId, cb); }).success);
        CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) {
            return e.type == UltraIMEventType::ConversationRemove && e.conversationId == got.conversationId;
        }));
        CHECK(!aliceEvents.WaitFor([&](const UltraIMEvent& e) {
            return e.type == UltraIMEventType::ConversationRemove && e.conversationId == dm.conversationId;
        }, nullptr, 1));
    }

    // A supergroup of more than one page: Alice sees the first 200 members,
    // herself (its creator) among them, and how many there are; Bob leaves
    // and the count follows.
    {
        std::vector<int64_t> crowd = {bobId, std::stoll(carolId)};
        for (int i = 0; i < 205; ++i)
            crowd.push_back(AddAccount("1555700" + std::to_string(1000 + i), "Member" + std::to_string(i), "", ""));
        const std::string sg = CreateSupergroup(aliceId, "Big room", crowd);
        const std::string a = std::to_string(aliceId), b = std::to_string(bobId);
        UltraIMEvent seen;
        CHECK(aliceEvents.WaitFor([&](const UltraIMEvent& e) {
            return e.type == UltraIMEventType::ConversationUpdate && e.conversationId == sg &&
                   e.conversation.memberIds.size() == 200;
        }, &seen));
        CHECK(seen.conversation.isGroup && seen.conversation.title == "Big room");
        CHECK(seen.conversation.memberCount == 208 && seen.conversation.ownerId == a);
        CHECK(seen.conversation.memberNames.count(b) && seen.conversation.memberNames[b] == "Bob");
        CHECK(Await([&](UltraIMResultCallback cb) { bob->LeaveConversation(sg, cb); }).success);
        CHECK(aliceEvents.WaitFor([&](const UltraIMEvent& e) {
            return e.type == UltraIMEventType::ConversationUpdate && e.conversationId == sg &&
                   e.conversation.memberCount == 207 &&
                   std::find(e.conversation.memberIds.begin(), e.conversation.memberIds.end(), b) ==
                       e.conversation.memberIds.end();
        }));

        // Bans: Carol (no administrator) may not; Alice bans the first of
        // the crowd - out of the room, and on the list of the banned by
        // name - and unbans them: off the list, not back in.
        const std::string banned = std::to_string(crowd[2]);
        UltraIMResult refused = Await([&](UltraIMResultCallback cb) { carol->BlockGroupMember(sg, banned, cb); });
        CHECK(!refused && refused.code == UltraIMResultCode::PermissionDenied);
        std::vector<UltraIMContact> list;
        UltraIMResult listed;
        const auto fetchBanned = [&](TelegramProvider* who, const std::string& id) {
            std::promise<std::pair<UltraIMResult, std::vector<UltraIMContact>>> p;
            auto f = p.get_future();
            who->FetchBlockedMembers(id, [&p](const UltraIMResult& r, const std::vector<UltraIMContact>& l) {
                p.set_value({r, l});
            });
            CHECK(f.wait_for(std::chrono::seconds(10)) == std::future_status::ready);
            auto answer = f.get();
            listed = answer.first;
            list = answer.second;
        };
        fetchBanned(carol.get(), sg);
        CHECK(!listed && listed.code == UltraIMResultCode::PermissionDenied);
        CHECK(Await([&](UltraIMResultCallback cb) { alice->BlockGroupMember(sg, banned, cb); }).success);
        CHECK(aliceEvents.WaitFor([&](const UltraIMEvent& e) {
            return e.type == UltraIMEventType::ConversationUpdate && e.conversationId == sg &&
                   e.conversation.memberCount == 206 &&
                   std::find(e.conversation.memberIds.begin(), e.conversation.memberIds.end(), banned) ==
                       e.conversation.memberIds.end();
        }));
        fetchBanned(alice.get(), sg);
        CHECK(listed.success && list.size() == 1);
        CHECK(!list.empty() && list[0].contactId == banned && list[0].displayName == "Member0");
        UltraIMResult self = Await([&](UltraIMResultCallback cb) { alice->BlockGroupMember(sg, a, cb); });
        CHECK(!self && self.code == UltraIMResultCode::InvalidArgument);
        CHECK(Await([&](UltraIMResultCallback cb) { alice->UnblockGroupMember(sg, banned, cb); }).success);
        fetchBanned(alice.get(), sg);
        CHECK(listed.success && list.empty());
        // A basic group keeps no list of the banned.
        fetchBanned(alice.get(), group.conversationId);
        CHECK(listed.success && list.empty());
    }

    // Pictures as Telegram takes them. The application's preview maker is
    // what turns a picture into a JPEG of the size asked for; here it writes
    // a few bytes and makes up the size from the file's name. Sent to Carol,
    // in a chat of their own.
    {
        UltraIM_SetPreviewMaker([](const std::string& path, const std::string&, int maxSide, const std::string& out,
                                   int& w, int& h) {
            const std::string name = UltraCanvas::PathToUtf8(UltraCanvas::PathFromUtf8(path).filename());
            if (name.find("unreadable") != std::string::npos) return false;
            if (name.find("strip") != std::string::npos) {          // 40 to 1
                w = maxSide;
                h = std::max(1, maxSide / 40);
            } else if (name.find("camera") != std::string::npos) {  // larger than asked for: scaled down
                w = maxSide;
                h = maxSide * 3 / 4;
            } else {                                                // small: never enlarged
                w = std::min(maxSide, 640);
                h = w * 3 / 4;
            }
            std::FILE* f = UltraCanvas::OpenFileUtf8(out, "wb");
            if (!f) return false;
            std::fputs("a jpeg", f);
            std::fclose(f);
            return true;
        });
        auto refusePhotos = [](const char* how, int64_t count) {
            TdObject r = TdObject::MakeObject();
            r.Set("@type", TdObject("fakeRefusePhotos"));
            r.Set("how", TdObject(std::string(how)));
            r.Set("count", TdObject(count));
            return TdType(TdJsonLibrary::Instance().Execute(r)) == "ok";
        };
        UltraIMConversation withCarol;
        CHECK(WaitConversation([&](UltraIMConversationCallback cb) { alice->AddContact("+15550003", cb); }, withCarol));
        const std::string toCarol = withCarol.conversationId;
        auto send = [&](const std::string& file, const std::string& clientId, const std::string& caption) {
            UltraIMSendOptions o;
            o.clientMessageId = clientId;
            return static_cast<bool>(alice->SendImage(toCarol, file, caption, o));
        };
        auto echoOf = [&](const std::string& clientId, UltraIMEvent& echo) {
            return aliceEvents.WaitFor([&](const UltraIMEvent& e) {
                return e.type == UltraIMEventType::MessageReceive && e.message.clientMessageId == clientId;
            }, &echo);
        };
        auto failed = [&](const std::string& clientId) {
            std::lock_guard<std::mutex> lock(aliceEvents.mutex);
            for (const auto& e : aliceEvents.list) {
                if (e.type == UltraIMEventType::MessageDelivered && e.message.clientMessageId == clientId &&
                    e.deliveryStatus == UltraIMDeliveryStatus::Failed)
                    return true;
            }
            return false;
        };
        UltraIMEvent echo, atCarol;

        // A camera's picture: the JPEG made of it goes, with its size.
        const std::string camera = WriteFile(base, "camera.jpg");
        CHECK(send(camera, "pic-camera", "from the camera"));
        CHECK(echoOf("pic-camera", echo));
        CHECK(echo.message.type == UltraIMMessageType::Image && echo.message.attachment.localPath != camera);
        CHECK(UltraCanvas::PathFromUtf8(echo.message.attachment.localPath).extension() == ".jpg");
        CHECK(carolEvents.WaitFor([](const UltraIMEvent& e) { return IsReceived(e, "from the camera"); }, &atCarol));
        CHECK(atCarol.message.type == UltraIMMessageType::Image);
        CHECK(atCarol.message.attachment.width == 2560 && atCarol.message.attachment.height == 1920);

        // A small PNG: the picture itself, not a second compression of it.
        const std::string smallPng = WriteFile(base, "small.png");
        CHECK(send(smallPng, "pic-small", "small"));
        CHECK(echoOf("pic-small", echo));
        CHECK(echo.message.type == UltraIMMessageType::Image && echo.message.attachment.localPath == smallPng);
        CHECK(carolEvents.WaitFor([](const UltraIMEvent& e) { return IsReceived(e, "small"); }, &atCarol));
        CHECK(atCarol.message.attachment.width == 640 && atCarol.message.attachment.height == 480);

        // One the maker cannot read: as it is, as without a maker.
        const std::string unreadable = WriteFile(base, "unreadable.jpg");
        CHECK(send(unreadable, "pic-unreadable", "as it is"));
        CHECK(echoOf("pic-unreadable", echo));
        CHECK(echo.message.type == UltraIMMessageType::Image && echo.message.attachment.localPath == unreadable);

        // A strip (40 to 1) and an animation: files from the start.
        for (const char* name : {"strip.png", "moving.gif"}) {
            const std::string file = WriteFile(base, name);
            const std::string id = std::string("pic-") + name;
            CHECK(send(file, id, ""));
            CHECK(echoOf(id, echo));
            CHECK(echo.message.type == UltraIMMessageType::File && echo.message.attachment.localPath == file);
            CHECK(carolEvents.WaitFor([&](const UltraIMEvent& e) {
                return e.type == UltraIMEventType::MessageReceive && e.message.type == UltraIMMessageType::File &&
                       e.message.attachment.fileName == name;
            }));
        }

        // Telegram refuses the photo - after the message was made (its
        // server), or at once (TDLib's own check): the picture goes as a
        // file under the same client id, and nothing is reported as failed.
        int n = 0;
        for (const char* how : {"update", "answer"}) {
            const std::string name = "camera-" + std::to_string(++n) + ".jpg";
            const std::string file = WriteFile(base, name);
            const std::string id = "pic-refused-" + std::to_string(n);
            CHECK(refusePhotos(how, 1));
            CHECK(send(file, id, "refused as a photo"));
            CHECK(echoOf(id, echo));
            CHECK(echo.message.type == UltraIMMessageType::File && echo.message.attachment.localPath == file);
            CHECK(echo.message.text == "refused as a photo");
            CHECK(aliceEvents.WaitFor([&](const UltraIMEvent& e) {
                return e.type == UltraIMEventType::MessageDelivered && e.message.clientMessageId == id &&
                       e.deliveryStatus == UltraIMDeliveryStatus::Sent;
            }));
            CHECK(!failed(id));
            CHECK(carolEvents.WaitFor([&](const UltraIMEvent& e) {
                return e.type == UltraIMEventType::MessageReceive && e.message.type == UltraIMMessageType::File &&
                       e.message.attachment.fileName == name;
            }));
        }
        CHECK(refusePhotos("", 0));

        // What the application says about the picture (UltraIMSendOptions::
        // picture). The original, byte for byte: a file, since Telegram
        // compresses every photo again.
        {
            const std::string file = WriteFile(base, "camera-original.jpg");
            UltraIMSendOptions o;
            o.clientMessageId = "pic-original";
            o.picture = UltraIMPictureHandling::Original;
            CHECK(alice->SendImage(toCarol, file, "the original", o));
            CHECK(echoOf("pic-original", echo));
            CHECK(echo.message.type == UltraIMMessageType::File && echo.message.attachment.localPath == file);
            CHECK(carolEvents.WaitFor([](const UltraIMEvent& e) {
                return e.type == UltraIMEventType::MessageReceive && e.message.type == UltraIMMessageType::File &&
                       e.message.attachment.fileName == "camera-original.jpg";
            }));
        }
        // One the application prepared itself: the photo it is, not made a
        // second time (the maker would call this one "camera" and scale it).
        {
            const std::string file = WriteFile(base, "camera-prepared.jpg");
            UltraIMSendOptions o;
            o.clientMessageId = "pic-prepared";
            o.picture = UltraIMPictureHandling::Prepared;
            CHECK(alice->SendImage(toCarol, file, "prepared", o));
            CHECK(echoOf("pic-prepared", echo));
            CHECK(echo.message.type == UltraIMMessageType::Image && echo.message.attachment.localPath == file);
            CHECK(carolEvents.WaitFor([](const UltraIMEvent& e) { return IsReceived(e, "prepared"); }, &atCarol));
            CHECK(atCarol.message.type == UltraIMMessageType::Image);
        }
        UltraIM_SetPreviewMaker(UltraIMPreviewMaker());
    }

    // Bob goes: Alice sees him offline, and since when (was_online).
    const auto lastSeenOfBob = [&]() {
        std::pair<int64_t, int64_t> chatAndContact{-1, -1};
        alice->FetchConversations([&](const UltraIMResult&, const std::vector<UltraIMConversation>& list) {
            for (const auto& c : list) if (c.directContactId == std::to_string(bobId)) chatAndContact.first = c.lastSeenMs;
        });
        alice->FetchContacts([&](const UltraIMResult&, const std::vector<UltraIMContact>& list) {
            for (const auto& c : list) if (c.contactId == std::to_string(bobId)) chatAndContact.second = c.lastSeenMs;
        });
        return chatAndContact;
    };
    CHECK(lastSeenOfBob() == std::make_pair(int64_t{0}, int64_t{0}));       // online: no time
    bob->Shutdown();
    UltraIMEvent bobGone;
    CHECK(aliceEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::PresenceChange && e.contactId == std::to_string(bobId) &&
               e.presence == UltraIMPresence::Offline;
    }, &bobGone));
    CHECK(bobGone.lastSeenMs > 0 && bobGone.lastSeenMs % 1000 == 0);
    CHECK(lastSeenOfBob() == std::make_pair(bobGone.lastSeenMs, bobGone.lastSeenMs));

    // The stored session: nothing asked, the chats come back.
    alice->Shutdown();
    Events resumedEvents;
    auto resumed = Device(base / "alice", resumedEvents);
    CHECK(resumed->HasStoredSession());
    CHECK(SignIn(*resumed, UltraIMCredentials()));
    CHECK(resumed->GetLocalUserId() == std::to_string(aliceId));
    CHECK(resumedEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::ConversationUpdate && e.conversationId == group.conversationId;
    }));
    resumed->Shutdown();

    // A step Telegram never answers (the network is down): the sign-in
    // fails with Timeout and says what TDLib was doing, instead of leaving
    // the application waiting forever.
    Events daveEvents;
    auto dave = Device(base / "dave", daveEvents);
    dave->SetStepTimeout(1500);
    r = SignIn(*dave, Phone("+1 555 9999"));
    CHECK(!r && r.code == UltraIMResultCode::Timeout);
    CHECK(r.message.find("has not answered") != std::string::npos);
    CHECK(daveEvents.WaitFor([](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::ConnectionStateChange && e.connectionState == UltraIMConnectionState::Error;
    }));
    dave->Shutdown();

    carol->Shutdown();
    erin->Shutdown();
    fs::remove_all(base, ec);
}

#ifdef ULTRACANVAS_HAS_NET

// What the fake's database at a provider's data directory keeps of the
// network (fakeProxyState).
TdObject ProxyState(const fs::path& dir) {
    TdObject r = TdObject::MakeObject();
    r.Set("@type", TdObject("fakeProxyState"));
    r.Set("database_directory", TdObject(UltraCanvas::PathToUtf8(dir / "telegram" / "td")));
    return TdJsonLibrary::Instance().Execute(r);
}

bool Eventually(const std::function<bool()>& holds, int seconds = 10) {
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(seconds);
    while (!holds()) {
        if (std::chrono::steady_clock::now() >= until) return false;
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    return true;
}

// The module-wide proxy setting, as an application's proxy settings set it.
void SetProxy(UltraNetProxyType type, const std::string& host, int port, const std::string& user = std::string(),
              const std::string& password = std::string()) {
    UltraNetProxyConfig proxy;
    proxy.type = type;
    proxy.host = host;
    proxy.port = port;
    if (!user.empty()) {
        proxy.credentials.type = UltraNetAuthType::Basic;
        proxy.credentials.username = user;
        proxy.credentials.password = password;
    }
    UltraNet_SetGlobalProxy(proxy);
}

bool IsStateWith(const UltraIMEvent& e, UltraIMConnectionState state, const std::string& text) {
    return e.type == UltraIMEventType::ConnectionStateChange && e.connectionState == state &&
           e.errorText.find(text) != std::string::npos;
}

// TDLib connects by itself, so the proxy setting has to be told to it.
void TestProxy() {
    AddAccount("15550007", "Grace", "grace", "");
    const fs::path base = fs::temp_directory_path() / ("ultraim-telegram-proxy-" + std::to_string(::rand()));
    std::error_code ec;
    fs::remove_all(base, ec);
    auto server = [&]() { return ProxyState(base)["server"].GetString(); };
    auto enabled = [&]() { return ProxyState(base)["enabled"].GetBoolean(false); };
    auto kept = [&]() { return ProxyState(base)["count"].GetInteger(-1); };
    auto network = [&]() { return ProxyState(base)["network"].GetString(); };

    // A SOCKS 5 proxy chosen before the sign-in: TDLib has it before its
    // parameters, which is before it connects anywhere.
    SetProxy(UltraNetProxyType::Socks5, "127.0.0.1", 10808);
    Events events;
    auto grace = Device(base, events);
    grace->SetProxyCheckInterval(50);
    UltraIMResult r = SignIn(*grace, Phone("+1 555 0007"));
    CHECK(!r && r.code == UltraIMResultCode::NeedsInput);
    CHECK(SignIn(*grace, Code("12345")));
    TdObject state = ProxyState(base);
    CHECK(state["enabled"].GetBoolean(false));
    CHECK(state["server"].GetString() == "127.0.0.1" && state["port"].GetInteger(0) == 10808);
    CHECK(state["type"].GetString() == "proxyTypeSocks5");
    CHECK(state["username"].GetString().empty() && state["password"].GetString().empty());
    CHECK(state["early"].GetBoolean(false));
    CHECK(state["tellings"].GetInteger(0) == 1);

    // Another proxy while signed in - an HTTP one with a sign-in: TDLib is
    // told within the check interval, says it is connecting to it, and the
    // one before leaves its database.
    SetProxy(UltraNetProxyType::Http, "proxy.example", 3128, "grace", "secret");
    CHECK(Eventually([&]() { return server() == "proxy.example"; }));
    state = ProxyState(base);
    CHECK(state["type"].GetString() == "proxyTypeHttp" && state["port"].GetInteger(0) == 3128);
    CHECK(state["username"].GetString() == "grace" && state["password"].GetString() == "secret");
    CHECK(!state["early"].GetBoolean(true));
    CHECK(Eventually([&]() { return kept() == 1; }));
    CHECK(events.WaitFor([](const UltraIMEvent& e) {
        return IsStateWith(e, UltraIMConnectionState::Reconnecting, "http://proxy.example:3128");
    }));
    CHECK(Eventually([&]() { return grace->GetConnectionState() == UltraIMConnectionState::Connected; }));
    // The setting as it stands is not told again.
    const int64_t tellings = ProxyState(base)["tellings"].GetInteger(0);
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    CHECK(ProxyState(base)["tellings"].GetInteger(0) == tellings);

    // No proxy: directly, and nothing kept.
    UltraNet_DisableProxy();
    CHECK(Eventually([&]() { return !enabled() && kept() == 0; }));

    // A kind TDLib has none of (SOCKS 4): not directly instead - off the
    // network, saying why - and back on it once the setting names one it takes.
    SetProxy(UltraNetProxyType::Socks4, "127.0.0.1", 1080);
    CHECK(Eventually([&]() { return network() == "networkTypeNone"; }));
    CHECK(events.WaitFor([](const UltraIMEvent& e) { return IsStateWith(e, UltraIMConnectionState::Error, "SOCKS 5"); }));
    CHECK(Eventually([&]() { return grace->GetConnectionState() == UltraIMConnectionState::Error; }));
    CHECK(!enabled());
    SetProxy(UltraNetProxyType::Socks5, "127.0.0.1", 10808);
    CHECK(Eventually([&]() { return network() == "networkTypeOther" && server() == "127.0.0.1"; }));
    CHECK(Eventually([&]() { return grace->GetConnectionState() == UltraIMConnectionState::Connected; }));

    // A proxy TDLib refuses (the fake: port 1): it would go on through the
    // one before, so it is off the network here too.
    SetProxy(UltraNetProxyType::Socks5, "127.0.0.1", 1);
    CHECK(Eventually([&]() { return network() == "networkTypeNone"; }));
    CHECK(events.WaitFor([](const UltraIMEvent& e) {
        return IsStateWith(e, UltraIMConnectionState::Error, "did not take the proxy");
    }));
    CHECK(Eventually([&]() { return grace->GetConnectionState() == UltraIMConnectionState::Error; }));
    UltraNet_DisableProxy();
    CHECK(Eventually([&]() { return network() == "networkTypeOther" && !enabled() && kept() == 0; }));
    CHECK(Eventually([&]() { return grace->GetConnectionState() == UltraIMConnectionState::Connected; }));
    grace->Shutdown();

    // At a sign-in such a proxy fails it, saying why, and TDLib is told
    // nothing and given no parameters: it never starts.
    SetProxy(UltraNetProxyType::Socks4, "127.0.0.1", 1080);
    Events resumedEvents;
    auto resumed = Device(base, resumedEvents);
    const int64_t before = ProxyState(base)["tellings"].GetInteger(0);
    r = SignIn(*resumed, UltraIMCredentials());
    CHECK(!r && r.code == UltraIMResultCode::Unsupported);
    CHECK(r.message.find("socks4a://127.0.0.1:1080") != std::string::npos);
    CHECK(resumed->GetConnectionState() == UltraIMConnectionState::Error);
    CHECK(ProxyState(base)["tellings"].GetInteger(0) == before);
    // The setting put right: the stored session resumes, through the proxy.
    SetProxy(UltraNetProxyType::Socks5, "127.0.0.1", 10808, "grace", "secret");
    CHECK(SignIn(*resumed, UltraIMCredentials()));
    state = ProxyState(base);
    CHECK(state["enabled"].GetBoolean(false) && state["early"].GetBoolean(false));
    CHECK(state["type"].GetString() == "proxyTypeSocks5" && state["port"].GetInteger(0) == 10808);
    CHECK(state["username"].GetString() == "grace" && state["password"].GetString() == "secret");
    CHECK(Eventually([&]() { return kept() == 1; }));
    resumed->Shutdown();

    UltraNet_DisableProxy();
    fs::remove_all(base, ec);
}

#endif // ULTRACANVAS_HAS_NET

} // namespace

int main() {
#ifdef ULTRACANVAS_HAS_NET
    // Whatever proxy this machine is set to is not part of the tests.
    UltraNet_DisableProxy();
#endif
    TestLibraryNamed();
    TestTelegram();
#ifdef ULTRACANVAS_HAS_NET
    TestProxy();
#endif
    std::printf("TelegramProviderTests: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
