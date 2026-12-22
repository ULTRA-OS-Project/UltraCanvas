// Tests/UltraIM/DirectProviderTests.cpp
// ChatCube Direct: the envelope, the store, and two providers end to end
// through a local relay (P2P, read receipts, offline queue, groups, calls),
// and two on the local network with no relay at all
// Version: 0.1.17 - TestLastSeen: when a contact was last online, hidden and shown again by its owner, and what
//                   changed while the relay was not connected
// Version: 0.1.16 - HasStoredSession: before and after an identity is made, and without opening the vault
// Version: 0.1.15 - TestProfilePictureDelivery: a file that arrived is kept with the data too, and moved
//                   there with its message's record from the cache an older version kept it in
// Version: 0.1.14 - TestProfilePictureDelivery: the pictures kept with the data, moved there from the cache's
//                   media folder at the first start; a phone number longer than the relay takes refused
//                   before anything is stored
// Version: 0.1.13 - TestProfilePictureDelivery: a second picture replaces the first, the chat AddContact
//                   hands back has it, a relay request refused for one recipient still delivers to the
//                   other, and a picture whose file is lost is asked for and comes again
// Version: 0.1.12 - TestProfilePicture: the owner's picture set, delivered sealed to a contact, refused when
//                   too large or no picture, sent to a contact added later, removed
// Version: 0.1.11 - a group renamed, a member taken out by the owner (and not by anyone else), added back, and
//                   leaving it; a 1:1 conversation deleted on one side (TestGroupManagement)
// Version: 0.1.10 - deleting: the store's RemoveMessage; end to end by the rules (a read text, an unread one,
//                   a file, a group), the other side's own check
// Version: 0.1.9 - TestStoreSearch: words, kinds, links and pages from the store; the links table filled for
//                  a history from before it
// Version: 0.1.8 - the authenticator's setup code waits for a 30-second step with room left: computed a
//                  step back and checked after the password work, it was refused when a step boundary
//                  passed in between, and the wrong codes it then counted paused the rest
// Version: 0.1.8 - the relay's WebSocket probed once it is up: a uvicorn without a WebSocket library fails
//                  the suite with one line naming the package, not with every relayed check
// Version: 0.1.7 - the e-mail confirmed by the link the relay e-mails; recovery by an e-mailed link, approved on
//                  its page while the new computer asks (FinishRecovery: NeedsInput until then)
// Version: 0.1.6 - the e-mail and phone confirmed with the relay's codes, recovery on, and the ID recovered on a
//                  second, empty computer - signed in as the same person
// Version: 0.1.5 - the account's profile (e-mail, phone) and its sign-in protection: a password, an
//                  authenticator code, both, and back to the device key, across restarts
// Version: 0.1.4 - a picture over the link, a file through the relay's queue to someone away, a picture to a
//                  group, and a picture over the local network with no relay - each read back byte for byte
// Version: 0.1.3 - the relay's port probed free, three tries
// Version: 0.1.2 - the plaintext check on the sealed bytes
// Version: 0.1.1 - TestRelayRedirect: the relay behind a redirector
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework

#include "DirectCrypto.h"
#include "DirectProvider.h"
#include "DirectRelayClient.h"
#include "DirectStore.h"

#include "UltraCanvasPathUtf8.h"
#include "UltraDatabase/UltraDatabase.h"
#include "UltraCrypt/OtpAuthUri.h"
#include "UltraCrypt/UltraOtp.h"
#include "UltraIM/UltraIMCore.h"
#include "UltraNet/UltraNetCore.h"
#include "UltraNet/UltraNetHttp.h"
#include "UltraNet/UltraNetPlugins.h"
#include "UltraRTC/UltraRTCCore.h"
#include "UltraVault/UltraVaultDeviceKeyVault.h"

#include <atomic>
#include <cctype>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <future>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#if defined(_WIN32)
#include <process.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

using namespace UltraIMDirect;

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

int ProcessId() {
#if defined(_WIN32)
    return _getpid();
#else
    return ::getpid();
#endif
}

fs::path TempDir(const std::string& name) {
    fs::path dir = fs::temp_directory_path() / ("ultraim-direct-" + name + "-" + std::to_string(ProcessId()));
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    return dir;
}

// ============================================================================
// UNITS
// ============================================================================

void TestEnvelope() {
    Identity alice, bob, eve;
    std::string error;
    CHECK(CreateIdentity(alice, error) && CreateIdentity(bob, error) && CreateIdentity(eve, error));
    CHECK(alice.userId.size() == 32 && alice.userId != bob.userId);

    KeyRing ring;
    Envelope envelope;
    CHECK(ring.Seal(alice, bob.signPublic, bob.userId, "dm", "id-1", 1234, "{\"type\":\"text\",\"text\":\"hi\"}",
                    envelope, error));
    // The plaintext is not in the sealed bytes. Checked on the bytes, not on
    // the base64 text: base64 of random bytes contains any two letters, "hi"
    // included, every few hundred runs.
    const std::vector<uint8_t> sealed = FromBase64(envelope.ciphertext);
    const std::string sealedBytes(sealed.begin(), sealed.end());
    CHECK(!sealed.empty() && sealedBytes.find("{\"type\":\"text\",\"text\":\"hi\"}") == std::string::npos);

    Envelope parsed;
    CHECK(Envelope::FromJson(envelope.ToJson(), parsed));
    KeyRing bobRing;
    std::string body;
    CHECK(bobRing.Open(bob, alice.signPublic, parsed, body, error));
    CHECK(body == "{\"type\":\"text\",\"text\":\"hi\"}");

    // The header is authenticated: a changed timestamp or sender fails.
    Envelope tampered = parsed;
    tampered.timestampMs = 9999;
    CHECK(!bobRing.Open(bob, alice.signPublic, tampered, body, error));
    // Not for Eve, and Eve cannot pass as Alice.
    KeyRing eveRing;
    CHECK(!eveRing.Open(eve, alice.signPublic, parsed, body, error));
    CHECK(!bobRing.Open(bob, eve.signPublic, parsed, body, error));
    // A key that is not the recipient's is refused before sealing.
    CHECK(!ring.Seal(alice, eve.signPublic, bob.userId, "dm", "id-2", 1, "{}", envelope, error));

    // The identity survives the round trip through its secret.
    Identity restored;
    CHECK(IdentityFromSecret(alice.signSecret, restored, error) && restored.userId == alice.userId);
    const std::string sig = Sign(alice, SignalMessage(alice.userId, bob.userId, "s", "offer", "x"));
    CHECK(Verify(alice.signPublic, SignalMessage(alice.userId, bob.userId, "s", "offer", "x"), sig));
    CHECK(!Verify(alice.signPublic, SignalMessage(alice.userId, bob.userId, "s", "answer", "x"), sig));
}

void TestStore() {
    Store store;
    std::string error;
    const fs::path dir = TempDir("store");
    CHECK(store.Open(UltraCanvas::PathToUtf8(dir / "s.sqlite3"), "direct", error));
    UltraIMConversation c;
    c.conversationId = "bob";
    c.title = "Bob";
    store.UpsertConversation(c);

    UltraIMMessage m;
    m.conversationId = "bob";
    m.clientMessageId = "m1";
    m.text = "one";
    m.timestampMs = 10;
    m.isOwn = true;
    m.deliveryStatus = UltraIMDeliveryStatus::Sending;
    CHECK(store.AddMessage(m));
    CHECK(!store.AddMessage(m));                    // the same id twice is one message
    CHECK(store.UpdateStatus("bob", "m1", UltraIMDeliveryStatus::Read));
    CHECK(!store.UpdateStatus("bob", "m1", UltraIMDeliveryStatus::Sent));     // never downgraded
    CHECK(!store.UpdateStatus("bob", "m1", UltraIMDeliveryStatus::Failed));   // a delivered message cannot fail
    UltraIMMessage back;
    CHECK(store.FindMessage("bob", "m1", back) && back.deliveryStatus == UltraIMDeliveryStatus::Read);

    for (int i = 2; i <= 5; ++i) {
        UltraIMMessage n = m;
        n.clientMessageId = "m" + std::to_string(i);
        n.isOwn = false;
        n.timestampMs = 10 + i;
        store.AddMessage(n);
    }
    auto page = store.Messages("bob", "", 2);
    CHECK(page.size() == 2 && page[0].clientMessageId == "m4" && page[1].clientMessageId == "m5");
    auto older = store.Messages("bob", "m4", 10);
    CHECK(older.size() == 3 && older[0].clientMessageId == "m1");
    UltraIMConversation after;
    CHECK(store.GetConversation("bob", after) && after.unreadCount == 4 && after.lastMessageTimeMs == 15);
    CHECK(store.UnreadIncoming("bob").size() == 4);
    CHECK(store.UnreadIncoming("bob").empty());     // reported once
    store.Close();
}

std::string Ids(const UltraIMSearchPage& page) {
    std::string ids;
    for (const auto& m : page.messages) ids += (ids.empty() ? "" : " ") + m.clientMessageId;
    return ids;
}

void TestStoreSearch() {
    Store store;
    std::string error;
    const fs::path dir = TempDir("store-search");
    const std::string path = UltraCanvas::PathToUtf8(dir / "s.sqlite3");
    CHECK(store.Open(path, "direct", error));
    for (const char* id : {"bob", "carol"}) {
        UltraIMConversation c;
        c.conversationId = id;
        c.title = id;
        store.UpsertConversation(c);
    }
    int64_t clock = 100;
    const auto add = [&](const std::string& conversation, const std::string& id, const std::string& text,
                         UltraIMMessageType type = UltraIMMessageType::Text, const std::string& fileName = "") {
        UltraIMMessage m;
        m.conversationId = conversation;
        m.clientMessageId = id;
        m.senderId = "someone";
        m.text = text;
        m.type = type;
        m.timestampMs = ++clock;
        if (!fileName.empty()) {
            m.attachment.fileName = fileName;
            m.attachment.remoteUrl = "file-" + id;
        }
        CHECK(store.AddMessage(m));
    };
    add("bob", "b1", "Lunch at the Übersee café?");
    add("bob", "b2", "the menu: https://example.com/menu.");
    add("bob", "b3", "the harbour", UltraIMMessageType::Image, "harbour.jpg");
    add("carol", "c1", "ÜBERSEE again, see www.example.org/lunch");
    add("bob", "b4", "", UltraIMMessageType::Video, "ferry.mp4");
    add("bob", "b5", "", UltraIMMessageType::File, "Lunch-Invoice.PDF");
    add("bob", "b6", "Bob left the lunch group", UltraIMMessageType::SystemEvent);
    add("carol", "c2", "awww.nothing and an http: that is no link");
    add("bob", "b7", "lunch was good");

    const auto find = [&](const std::string& conversation, const std::string& text,
                          UltraIMSearchKind kind = UltraIMSearchKind::AnyKind, int limit = 50,
                          const std::string& cursor = "") {
        UltraIMMessageSearch s;
        s.conversationId = conversation;
        s.text = text;
        s.kind = kind;
        s.limit = limit;
        s.cursor = cursor;
        return store.Search(s);
    };
    // Words: newest first, any case (beyond ASCII too), the file's name
    // counted, a system line never; one conversation or all of them.
    CHECK(Ids(find("bob", "lunch")) == "b7 b5 b1");
    CHECK(Ids(find("bob", "ÜBERSEE lunch")) == "b1");
    CHECK(Ids(find("", "übersee")) == "c1 b1");
    CHECK(Ids(find("", "lunch")) == "b7 b5 c1 b1");
    CHECK(Ids(find("carol", "invoice")).empty());
    CHECK(Ids(find("nobody", "lunch")).empty());
    CHECK(find("bob", "lunch").messages[1].attachment.fileName == "Lunch-Invoice.PDF");
    CHECK(find("bob", "lunch").messages[0].providerId == "direct");
    // Kinds.
    CHECK(Ids(find("bob", "", UltraIMSearchKind::Images)) == "b3");
    CHECK(Ids(find("bob", "", UltraIMSearchKind::Videos)) == "b4");
    CHECK(Ids(find("bob", "", UltraIMSearchKind::Media)) == "b4 b3");
    CHECK(Ids(find("bob", "", UltraIMSearchKind::Files)) == "b5");
    CHECK(Ids(find("bob", "", UltraIMSearchKind::Audio)).empty());     // no voice message in it
    CHECK(Ids(find("bob", "harbour", UltraIMSearchKind::Media)) == "b3");
    CHECK(Ids(find("", "", UltraIMSearchKind::AnyKind)) == "b7 c2 b5 b4 c1 b3 b2 b1");
    // Links: the messages the links table names - not c2, which only looks like one.
    CHECK(Ids(find("", "", UltraIMSearchKind::Links)) == "c1 b2");
    CHECK(Ids(find("bob", "", UltraIMSearchKind::Links)) == "b2");
    CHECK(Ids(find("", "LUNCH", UltraIMSearchKind::Links)) == "c1");
    CHECK(UltraIM_ExtractLinks(find("bob", "", UltraIMSearchKind::Links).messages[0].text) ==
          std::vector<std::string>{"https://example.com/menu"});
    // Pages: the cursor goes on where the page before stopped, to the start.
    UltraIMSearchPage page = find("", "", UltraIMSearchKind::AnyKind, 3);
    CHECK(Ids(page) == "b7 c2 b5" && !page.nextCursor.empty());
    page = find("", "", UltraIMSearchKind::AnyKind, 3, page.nextCursor);
    CHECK(Ids(page) == "b4 c1 b3" && !page.nextCursor.empty());
    page = find("", "", UltraIMSearchKind::AnyKind, 3, page.nextCursor);
    CHECK(Ids(page) == "b2 b1" && page.nextCursor.empty());
    page = find("bob", "lunch", UltraIMSearchKind::AnyKind, 1);
    CHECK(Ids(page) == "b7" && !page.nextCursor.empty());
    page = find("bob", "lunch", UltraIMSearchKind::AnyKind, 1, page.nextCursor);
    CHECK(Ids(page) == "b5");
    CHECK(find("bob", "lunch", UltraIMSearchKind::AnyKind, 1, "not a cursor").messages.empty());
    // More matches than one read of the database brings (a few among many).
    for (int i = 0; i < 700; ++i) add("bob", "n" + std::to_string(i), i % 100 == 0 ? "needle" : "hay");
    page = find("bob", "needle", UltraIMSearchKind::AnyKind, 5);
    CHECK(Ids(page) == "n600 n500 n400 n300 n200" && !page.nextCursor.empty());
    page = find("bob", "needle", UltraIMSearchKind::AnyKind, 5, page.nextCursor);
    CHECK(Ids(page) == "n100 n0" && page.nextCursor.empty());

    // A message removed: its note in the links table, its unsent copies and
    // the parts of its file go with it; the conversation's last line and
    // unread count follow.
    {
        UltraIMConversation carol;
        CHECK(store.GetConversation("carol", carol) && carol.unreadCount == 2);
        CHECK(carol.lastMessageSnippet == "awww.nothing and an http: that is no link");
        UltraIMMessage removed;
        CHECK(!store.IsReadReported("carol", "c2"));
        CHECK(store.RemoveMessage("carol", "c2", removed) && removed.text.rfind("awww", 0) == 0);
        CHECK(!store.RemoveMessage("carol", "c2", removed));        // once
        CHECK(store.GetConversation("carol", carol) && carol.unreadCount == 1);
        CHECK(carol.lastMessageSnippet == "ÜBERSEE again, see www.example.org/lunch");
        CHECK(store.UnreadIncoming("carol").size() == 1 && store.IsReadReported("carol", "c1"));
        CHECK(store.RemoveMessage("carol", "c1", removed));
        CHECK(Ids(find("", "", UltraIMSearchKind::Links)) == "b2");  // no longer found by its link
        CHECK(store.GetConversation("carol", carol) && carol.lastMessageSnippet.empty() && carol.unreadCount == 1);
        add("carol", "c1", "ÜBERSEE again, see www.example.org/lunch");     // (back, for what follows)

        OutboxEntry entry;
        entry.conversation = "dm";
        entry.recipient = "bob";
        entry.body = "{}";
        for (const char* id : {"b4", "c-file-b4-0", "c-file-b4-1", "c-file-b40-0", "other"}) {
            entry.clientId = id;
            store.AddOutbox(entry);
        }
        store.AddPart("file-b4", 0, "AAAA");
        CHECK(!store.IsDeleted(Store::DeletedFileKey("file-b4")));
        CHECK(store.RemoveMessage("bob", "b4", removed) && removed.attachment.fileName == "ferry.mp4");
        CHECK(store.Outbox().size() == 2);                          // another file's part, another message
        CHECK(store.CountParts("file-b4") == 0);
        CHECK(store.IsDeleted(Store::DeletedFileKey("file-b4")) && !store.IsDeleted(Store::DeletedFileKey("file-b5")));
        CHECK(Ids(find("bob", "", UltraIMSearchKind::Media)) == "b3");
        store.RemoveOutbox("c-file-b40-0", "bob");
        store.RemoveOutbox("other", "bob");
        store.NoteDeleted("m/bob/bob/late", 1);
        CHECK(store.IsDeleted("m/bob/bob/late") && !store.IsDeleted("m/bob/bob/other"));
    }

    // A song sent as a file is sound: Audio finds it, Files does not.
    {
        UltraIMMessage song;
        song.conversationId = "dave";
        song.clientMessageId = "d1";
        song.messageId = "d1";
        song.senderId = "dave";
        song.timestampMs = 9000;
        song.type = UltraIMMessageType::File;
        song.attachment.fileName = "Song.mp3";
        song.attachment.mimeType = "audio/mpeg";
        song.attachment.remoteUrl = "file-d1";
        CHECK(store.AddMessage(song));
        CHECK(Ids(find("dave", "", UltraIMSearchKind::Audio)) == "d1");
        CHECK(Ids(find("dave", "", UltraIMSearchKind::Files)).empty());
        CHECK(UltraIM_MessageMatchesSearch(song, UltraIMMessageSearch{"", "", UltraIMSearchKind::Audio, "", 50}));
        UltraIMMessage removed;
        CHECK(store.RemoveMessage("dave", "d1", removed));
    }

    // A conversation removed takes its links along.
    CHECK(store.RemoveConversation("carol"));
    CHECK(Ids(find("", "", UltraIMSearchKind::Links)) == "b2");
    store.Close();

    // A history from before the links table: opening it notes the messages
    // with a link, so they are found without being sent again.
    {
        UltraDbConnectionConfig config;
        config.name = "store-search-raw";
        config.driver = "sqlite";
        config.database = path;
        CHECK(UltraDb_RegisterConnection(config));
        CHECK(UltraDb_Exec("store-search-raw", "DROP TABLE links"));
        CHECK(UltraDb_Exec("store-search-raw", "DROP INDEX messages_by_type"));
        CHECK(UltraDb_Exec("store-search-raw", "DROP TABLE deleted"));
        CHECK(UltraDb_Exec("store-search-raw", "ALTER TABLE messages DROP COLUMN edited"));
        CHECK(UltraDb_Exec("store-search-raw", "DELETE FROM ultradb_schema_version WHERE version >= 3"));
        UltraDb_CloseConnection("store-search-raw");
    }
    Store reopened;
    CHECK(reopened.Open(path, "direct", error));
    UltraIMMessageSearch links;
    links.kind = UltraIMSearchKind::Links;
    CHECK(Ids(reopened.Search(links)) == "b2");
    links.conversationId = "bob";
    links.text = "menu";
    CHECK(Ids(reopened.Search(links)) == "b2");
    reopened.Close();
}

// ============================================================================
// END TO END
// ============================================================================

// Every event a provider raised, for the test to wait on.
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
    bool Any(const std::function<bool(const UltraIMEvent&)>& match) {
        std::lock_guard<std::mutex> lock(mutex);
        for (const auto& e : list) {
            if (match(e)) return true;
        }
        return false;
    }
    // Forgets what arrived so far: the next WaitFor sees only what follows.
    void Clear() {
        std::lock_guard<std::mutex> lock(mutex);
        list.clear();
    }
    bool WaitFor(const std::function<bool(const UltraIMEvent&)>& match, int seconds = 30) {
        return WaitFor(match, nullptr, seconds);
    }
    // The same, handing the first matching event back.
    bool WaitFor(const std::function<bool(const UltraIMEvent&)>& match, UltraIMEvent* found, int seconds) {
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

bool WaitResult(const std::function<void(UltraIMResultCallback)>& start, UltraIMResult& out, int seconds = 30) {
    std::mutex mutex;
    std::condition_variable cv;
    bool done = false;
    start([&](const UltraIMResult& r) {
        std::lock_guard<std::mutex> lock(mutex);
        out = r;
        done = true;
        cv.notify_all();
    });
    std::unique_lock<std::mutex> lock(mutex);
    return cv.wait_for(lock, std::chrono::seconds(seconds), [&]() { return done; });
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
        if (!r) std::fprintf(stderr, "  conversation call failed: %s\n", r.message.c_str());
        done = true;
        cv.notify_all();
    });
    std::unique_lock<std::mutex> lock(mutex);
    cv.wait_for(lock, std::chrono::seconds(30), [&]() { return done; });
    return ok;
}

#if !defined(_WIN32)
// A loopback port nobody listens on, from the one given upwards. The pid
// alone chose the port before, and a build's test rows run several suites
// at once: another process held the port now and then, the relay's bind
// failed, and the end-to-end part failed with it.
int FreePort(int from) {
    for (int port = from; port < from + 100; ++port) {
        const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
        if (fd < 0) return port;
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        addr.sin_port = htons(static_cast<uint16_t>(port));
        const bool isFree = ::bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof addr) == 0;
        ::close(fd);
        if (isFree) return port;
    }
    return from;
}

// Why the relay's WebSocket cannot be used, or empty when it can. One raw
// upgrade of /v1/ws without a token: a relay that speaks WebSocket refuses
// it (403), while a uvicorn without a WebSocket library answers 404 (it says
// so once in its log, and every relayed check would fail after it: no
// presence, no push, no calls).
std::string WebSocketProblem(int port) {
    const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return "no socket for the WebSocket probe";
    timeval timeout{};
    timeout.tv_sec = 5;
    ::setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof timeout);
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(static_cast<uint16_t>(port));
    std::string problem;
    if (::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof addr) != 0) {
        problem = "the relay's port does not answer the WebSocket probe";
    } else {
        const std::string request = "GET /v1/ws HTTP/1.1\r\nHost: 127.0.0.1\r\nUpgrade: websocket\r\n"
                                    "Connection: Upgrade\r\nSec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n"
                                    "Sec-WebSocket-Version: 13\r\n\r\n";
        if (::send(fd, request.data(), request.size(), 0) != static_cast<ssize_t>(request.size())) {
            problem = "the WebSocket upgrade was not sent";
        } else {
            char buffer[256] = {};
            const ssize_t n = ::recv(fd, buffer, sizeof buffer - 1, 0);
            const std::string head = n > 0 ? std::string(buffer, static_cast<size_t>(n)) : std::string();
            if (head.rfind("HTTP/1.", 0) != 0 || head.size() < 12)
                problem = "no HTTP answer to the WebSocket upgrade";
            else if (head.compare(9, 3, "404") == 0)
                problem = "the relay's uvicorn has no WebSocket library: pip install 'uvicorn[standard]'";
        }
    }
    ::close(fd);
    return problem;
}

struct Relay {
    pid_t pid = -1;
    std::string url;
    std::string problem;   // why Start failed, for the one line that reports it

    bool Start(const fs::path& dataDir) {
        if (std::system("python3 -c 'import fastapi, uvicorn, cryptography' >/dev/null 2>&1") != 0) {
            problem = "no python3 with fastapi, uvicorn, cryptography";
            return false;
        }
        // Three tries: the port is probed free, but another process can
        // still take it between the probe and the relay's bind.
        for (int attempt = 0; attempt < 3; ++attempt) {
            const int port = FreePort(20000 + static_cast<int>(::getpid() % 20000) + attempt * 101);
            url = "http://127.0.0.1:" + std::to_string(port);
            pid = fork();
            if (pid == 0) {
                if (chdir(ULTRAIM_RELAY_DIR) != 0) _exit(127);
                setenv("CHATCUBE_RELAY_PORT", std::to_string(port).c_str(), 1);
                setenv("CHATCUBE_RELAY_DB", UltraCanvas::PathToUtf8(dataDir / "relay.sqlite3").c_str(), 1);
                // The Telegram application's keys a relay hands its users.
                setenv("CHATCUBE_RELAY_TELEGRAM_API_ID", "1017053", 1);
                setenv("CHATCUBE_RELAY_TELEGRAM_API_HASH", "0123456789abcdef0123456789abcdef", 1);
                // Account recovery: its codes go to a file the test reads.
                setenv("CHATCUBE_RELAY_OUTBOX", UltraCanvas::PathToUtf8(dataDir / "outbox.jsonl").c_str(), 1);
                setenv("CHATCUBE_RELAY_RECOVERY_KEY", "MDEyMzQ1Njc4OWFiY2RlZjAxMjM0NTY3ODlhYmNkZWY=", 1);
                execlp("python3", "python3", "-m", "chatcube_relay", static_cast<char*>(nullptr));
                _exit(127);
            }
            for (int i = 0; i < 100; ++i) {
                UltraNetResponse response;
                UltraNetHttpOptions options;
                options.timeoutMs = 1000;
                if (UltraNet_HttpGet(url + "/healthz", response, options) && response.statusCode == 200) {
                    problem = WebSocketProblem(port);
                    if (problem.empty()) return true;
                    Stop();   // no port can mend a missing library
                    return false;
                }
                int status = 0;
                if (waitpid(pid, &status, WNOHANG) == pid) { pid = -1; break; }   // gone: the bind failed, or no module
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
            Stop();
            std::printf("DirectProviderTests: the relay did not come up on port %d (try %d)\n", port, attempt + 1);
        }
        problem = "the relay did not come up";
        return false;
    }
    void Stop() {
        if (pid > 0) {
            kill(pid, SIGTERM);
            waitpid(pid, nullptr, 0);
            pid = -1;
        }
    }
};

// Answers every request with a 301 to the same path on the relay, as an
// nginx in front of it does from http:// to https://.
struct Redirector {
    pid_t pid = -1;
    std::string url;

    bool Start(const std::string& target) {
        const int port = FreePort(40000 + static_cast<int>(::getpid() % 20000));
        url = "http://127.0.0.1:" + std::to_string(port);
        const std::string script =
            "import sys\n"
            "from http.server import BaseHTTPRequestHandler, HTTPServer\n"
            "class H(BaseHTTPRequestHandler):\n"
            "    def go(self):\n"
            "        n = int(self.headers.get('Content-Length') or 0)\n"
            "        if n: self.rfile.read(n)\n"
            "        self.send_response(301)\n"
            "        self.send_header('Location', sys.argv[2] + self.path)\n"
            "        self.send_header('Content-Length', '0')\n"
            "        self.end_headers()\n"
            "    do_GET = do_POST = go\n"
            "    def log_message(self, *a): pass\n"
            "HTTPServer(('127.0.0.1', int(sys.argv[1])), H).serve_forever()\n";
        pid = fork();
        if (pid == 0) {
            execlp("python3", "python3", "-c", script.c_str(), std::to_string(port).c_str(), target.c_str(),
                   static_cast<char*>(nullptr));
            _exit(127);
        }
        for (int i = 0; i < 100; ++i) {
            UltraNetResponse response;
            UltraNetHttpOptions options;
            options.timeoutMs = 1000;
            options.followRedirects = false;
            if (UltraNet_HttpGet(url + "/healthz", response, options) && response.statusCode == 301) return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        Stop();
        return false;
    }
    void Stop() {
        if (pid > 0) {
            kill(pid, SIGTERM);
            waitpid(pid, nullptr, 0);
            pid = -1;
        }
    }
};

// A relay behind a redirect: the client follows it with the body (libcurl
// would drop a POST's body, and the relay answer 422) and keeps the new
// address; a bare host is https://.
void TestRelayRedirect(const std::string& relayUrl) {
    RelayClient bare;
    bare.SetBaseUrl("relay.example.org/");
    CHECK(bare.GetBaseUrl() == "https://relay.example.org");

    Redirector redirector;
    CHECK(redirector.Start(relayUrl));
    RelayClient client;
    client.SetBaseUrl(redirector.url);
    std::mutex mutex;
    std::condition_variable cv;
    bool done = false;
    RelayResponse answer;
    UltraCanvas::JSONValue body = UltraCanvas::JSONValue::MakeObject();
    body.Set("public_key", UltraCanvas::JSONValue("not base64!"));
    body.Set("display_name", UltraCanvas::JSONValue("Carol"));
    body.Set("signature", UltraCanvas::JSONValue("not base64!"));
    client.Request("POST", "/v1/register", &body, [&](const RelayResponse& r) {
        std::lock_guard<std::mutex> lock(mutex);
        answer = r;
        done = true;
        cv.notify_all();
    });
    {
        std::unique_lock<std::mutex> lock(mutex);
        CHECK(cv.wait_for(lock, std::chrono::seconds(30), [&]() { return done; }));
    }
    // The relay read the body: it refuses the key (400), not the request (422).
    CHECK(answer.status == 400);
    CHECK(answer.body["error"].GetString() == "invalid_request");
    CHECK(client.GetBaseUrl() == relayUrl);
    client.Stop();
    redirector.Stop();
}
#endif

bool IsDelivered(const UltraIMEvent& e, const std::string& clientId, UltraIMDeliveryStatus status) {
    return e.type == UltraIMEventType::MessageDelivered && e.message.clientMessageId == clientId &&
           e.deliveryStatus == status;
}

// A file of `size` bytes that is not all the same, under `path`.
std::vector<uint8_t> WritePattern(const fs::path& path, size_t size, uint8_t seed) {
    std::vector<uint8_t> bytes(size);
    for (size_t i = 0; i < size; ++i) bytes[i] = static_cast<uint8_t>((i * 31 + seed) ^ (i >> 3));
    std::FILE* f = UltraCanvas::OpenFileUtf8(UltraCanvas::PathToUtf8(path), "wb");
    if (f) {
        std::fwrite(bytes.data(), 1, bytes.size(), f);
        std::fclose(f);
    }
    return bytes;
}

std::vector<uint8_t> ReadBytes(const std::string& path) {
    std::vector<uint8_t> out;
    std::FILE* f = UltraCanvas::OpenFileUtf8(path, "rb");
    if (!f) return out;
    uint8_t buffer[4096];
    size_t n = 0;
    while ((n = std::fread(buffer, 1, sizeof(buffer), f)) > 0) out.insert(out.end(), buffer, buffer + n);
    std::fclose(f);
    return out;
}

bool WaitAttachment(const std::function<void(UltraIMAttachmentCallback)>& start, UltraIMAttachment& out,
                    int seconds = 30) {
    std::mutex mutex;
    std::condition_variable cv;
    bool done = false, ok = false;
    start([&](const UltraIMResult& r, const UltraIMAttachment& a) {
        std::lock_guard<std::mutex> lock(mutex);
        out = a;
        ok = r.success;
        done = true;
        cv.notify_all();
    });
    std::unique_lock<std::mutex> lock(mutex);
    cv.wait_for(lock, std::chrono::seconds(seconds), [&]() { return done; });
    return ok;
}

// A picture from `from` to `to` in the conversation, received whole: the
// message first, then the file (several parts), read back byte for byte.
bool PictureArrives(DirectProvider& from, DirectProvider& to, Events& toEvents, const std::string& conversation,
                    const std::string& path, const std::vector<uint8_t>& bytes, const std::string& caption) {
    UltraIMSendOptions o;
    o.clientMessageId = "pic-" + UltraIM_NewClientMessageId();
    if (!from.SendImage(conversation, path, caption, o)) return false;
    UltraIMEvent got, here;
    if (!toEvents.WaitFor([&](const UltraIMEvent& e) {
            return e.type == UltraIMEventType::MessageReceive && e.message.clientMessageId == o.clientMessageId;
        }, &got, 60))
        return false;
    if (got.message.type != UltraIMMessageType::Image || got.message.text != caption ||
        got.message.attachment.fileSizeBytes != static_cast<int64_t>(bytes.size()))
        return false;
    if (!toEvents.WaitFor([&](const UltraIMEvent& e) {
            return e.type == UltraIMEventType::MessageUpdate && e.message.clientMessageId == o.clientMessageId &&
                   e.message.attachment.isDownloaded;
        }, &here, 120))
        return false;
    // And from the store, as history brings it back.
    UltraIMAttachment fetched;
    if (!WaitAttachment([&](UltraIMAttachmentCallback cb) { to.DownloadAttachment(got.conversationId, o.clientMessageId, cb); },
                        fetched))
        return false;
    return fetched.localPath == here.message.attachment.localPath && ReadBytes(fetched.localPath) == bytes;
}

bool IsReceived(const UltraIMEvent& e, const std::string& text) {
    return e.type == UltraIMEventType::MessageReceive && e.message.text == text;
}

#if !defined(_WIN32)
bool IsCallState(const UltraIMEvent& e, const std::string& callId, UltraIMCallState state) {
    return e.type == UltraIMEventType::CallStateChange && e.callId == callId && e.callState == state;
}

// 1:1 voice calls between two signed-in providers: declined, then answered
// with audio both ways, then hung up.
// A group after it is made (Alice made it, with Bob): renamed by Bob, which
// Alice hears of; Bob may not take Alice out, the owner may take Bob out and
// add him back; Bob leaves. Every change reaches the other side.
void TestGroupManagement(DirectProvider& alice, Events& aliceEvents, DirectProvider& bob, Events& bobEvents,
                         const std::string& groupId, const std::string& aliceId, const std::string& bobId) {
    const auto isUpdate = [&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::ConversationUpdate && e.conversationId == groupId;
    };
    const auto isRemove = [&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::ConversationRemove && e.conversationId == groupId;
    };

    aliceEvents.Clear();
    UltraIMConversation renamed;
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { bob.RenameGroup(groupId, "Crew", cb); }, renamed));
    CHECK(renamed.title == "Crew" && renamed.ownerId == aliceId);
    // The members by name: Bob's own and Alice (a contact of his) - not just ids.
    CHECK(renamed.memberNames.count(bobId) && renamed.memberNames.count(aliceId));
    // Bob's own record of the group says "Crew" as well, and goes on saying
    // it: the group as it was made, pushed on the socket, can arrive after
    // the rename's reply - its revision is older, and it is dropped (relay
    // 1.6). Before revisions it overwrote the new title for a moment.
    bool crewKept = false;
    bob.FetchConversations([&](const UltraIMResult&, const std::vector<UltraIMConversation>& l) {
        for (const auto& c : l) {
            if (c.conversationId == groupId) crewKept = c.title == "Crew";
        }
    });
    CHECK(crewKept);
    UltraIMEvent seen;
    CHECK(aliceEvents.WaitFor([&](const UltraIMEvent& e) { return isUpdate(e) && e.conversation.title == "Crew"; },
                              &seen, 30));
    CHECK(seen.conversation.ownerId == aliceId);
    // Every update of the group names its owner - also the ones made from
    // the store (read, sent, received), which does not keep it.
    aliceEvents.Clear();
    CHECK(alice.MarkRead(groupId, ""));
    CHECK(aliceEvents.WaitFor(isUpdate, &seen, 30));
    CHECK(seen.conversation.ownerId == aliceId);

    // Only the owner takes someone else out.
    UltraIMResult refused;
    CHECK(WaitResult([&](UltraIMResultCallback cb) { bob.RemoveGroupMember(groupId, aliceId, cb); }, refused));
    CHECK(!refused && refused.code == UltraIMResultCode::PermissionDenied);
    UltraIMConversation none;
    CHECK(!WaitConversation([&](UltraIMConversationCallback cb) { alice.AddGroupMembers(groupId, {"not an id"}, cb); },
                            none));

    bobEvents.Clear();
    UltraIMResult removed;
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.RemoveGroupMember(groupId, bobId, cb); }, removed));
    CHECK(removed.success);
    CHECK(bobEvents.WaitFor(isRemove));

    bobEvents.Clear();
    UltraIMConversation back;
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { alice.AddGroupMembers(groupId, {bobId}, cb); }, back));
    CHECK(back.memberIds.size() == 2);
    CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) { return isUpdate(e) && e.conversation.memberIds.size() == 2; }));

    aliceEvents.Clear();
    bobEvents.Clear();
    UltraIMResult left;
    CHECK(WaitResult([&](UltraIMResultCallback cb) { bob.LeaveConversation(groupId, cb); }, left));
    CHECK(left.success);
    CHECK(bobEvents.Any(isRemove));
    CHECK(aliceEvents.WaitFor([&](const UltraIMEvent& e) { return isUpdate(e) && e.conversation.memberIds.size() == 1; }));
    std::vector<UltraIMConversation> list;
    bob.FetchConversations([&](const UltraIMResult&, const std::vector<UltraIMConversation>& l) { list = l; });
    for (const auto& c : list) CHECK(c.conversationId != groupId);
}

// A public group: listed for everyone, joined with no invitation, its
// messages still sealed for each member; the owner's ban; private again.
void TestPublicGroups(DirectProvider& alice, Events& aliceEvents, DirectProvider& bob, Events& bobEvents,
                      const std::string& aliceId, const std::string& bobId) {
    const auto Directory = [](DirectProvider& p, const std::string& query, UltraIMResult* result = nullptr) {
        std::vector<UltraIMPublicGroup> out;
        std::mutex mutex;
        std::condition_variable cv;
        bool done = false;
        p.FetchPublicGroups(query, [&](const UltraIMResult& r, const std::vector<UltraIMPublicGroup>& list) {
            std::lock_guard<std::mutex> lock(mutex);
            out = list;
            if (result) *result = r;
            done = true;
            cv.notify_all();
        });
        std::unique_lock<std::mutex> lock(mutex);
        cv.wait_for(lock, std::chrono::seconds(30), [&]() { return done; });
        return out;
    };
    UltraIMConversation lounge;
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { alice.CreateGroup("Public lounge", {}, cb); }, lounge));
    CHECK(!lounge.isPublic && lounge.memberIds.size() == 1);
    const std::string id = lounge.conversationId;
    // Private: Bob does not see it, and cannot join it.
    for (const auto& g : Directory(bob, "")) CHECK(g.conversationId != id);
    UltraIMConversation none;
    UltraIMResult refused;
    CHECK(!WaitConversation([&](UltraIMConversationCallback cb) { bob.JoinGroup(id, cb); }, none, &refused));
    CHECK(refused.code == UltraIMResultCode::NotFound);

    UltraIMConversation made;
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { alice.SetGroupPublic(id, true, cb); }, made));
    CHECK(made.isPublic);
    UltraIMResult listed;
    auto found = Directory(bob, "lounge", &listed);
    CHECK(listed.success && found.size() == 1);
    if (found.size() == 1) {
        CHECK(found[0].conversationId == id && found[0].title == "Public lounge");
        CHECK(found[0].memberCount == 1 && !found[0].joined && found[0].ownerId == aliceId);
    }
    CHECK(Directory(bob, "nothing like it").empty());
    // Not the owner: Bob cannot change it.
    CHECK(!WaitConversation([&](UltraIMConversationCallback cb) { bob.SetGroupPublic(id, false, cb); }, none));

    // Bob joins: the conversation is his, Alice sees him come in.
    aliceEvents.Clear();
    UltraIMConversation joined;
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { bob.JoinGroup(id, cb); }, joined));
    CHECK(joined.conversationId == id && joined.isPublic && joined.isGroup && joined.memberIds.size() == 2);
    CHECK(aliceEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::ConversationUpdate && e.conversationId == id && e.conversation.memberIds.size() == 2;
    }));
    found = Directory(bob, "");
    for (const auto& g : found) {
        if (g.conversationId == id) CHECK(g.joined && g.memberCount == 2);
    }
    // And writes into it: sealed for Alice, as in any group.
    UltraIMSendOptions o;
    o.clientMessageId = "msg-public";
    CHECK(bob.SendText(id, "hello everyone", o));
    CHECK(aliceEvents.WaitFor([&](const UltraIMEvent& e) {
        return IsReceived(e, "hello everyone") && e.conversationId == id && e.message.senderId == bobId;
    }));

    // A description: the owner's in a public group; every member hears of it,
    // and the directory shows it.
    UltraIMConversation described;
    CHECK(!WaitConversation([&](UltraIMConversationCallback cb) { bob.SetGroupDescription(id, "Bob's", cb); }, none,
                            &refused));
    CHECK(refused.code == UltraIMResultCode::PermissionDenied);
    bobEvents.Clear();
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) {
        alice.SetGroupDescription(id, "Questions and news about ULTRA OS", cb);
    }, described));
    CHECK(described.description == "Questions and news about ULTRA OS");
    CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::ConversationUpdate && e.conversationId == id &&
               e.conversation.description == "Questions and news about ULTRA OS";
    }));
    for (const auto& g : Directory(bob, "lounge")) CHECK(g.description == "Questions and news about ULTRA OS");
    CHECK(!WaitConversation([&](UltraIMConversationCallback cb) { alice.SetGroupDescription(id, std::string(501, 'x'), cb); },
                            none));

    // Removed by the owner: may join again.
    bobEvents.Clear();
    UltraIMResult removed;
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.RemoveGroupMember(id, bobId, cb); }, removed));
    CHECK(removed.success);
    CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::ConversationRemove && e.conversationId == id;
    }));
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { bob.JoinGroup(id, cb); }, joined));

    // Blocked: out, listed for the owner alone, not back by Join - until unblocked.
    const auto Blocked = [](DirectProvider& p, const std::string& group, UltraIMResult* result = nullptr) {
        std::vector<UltraIMContact> out;
        std::mutex mutex;
        std::condition_variable cv;
        bool done = false;
        p.FetchBlockedMembers(group, [&](const UltraIMResult& r, const std::vector<UltraIMContact>& list) {
            std::lock_guard<std::mutex> lock(mutex);
            out = list;
            if (result) *result = r;
            done = true;
            cv.notify_all();
        });
        std::unique_lock<std::mutex> lock(mutex);
        cv.wait_for(lock, std::chrono::seconds(30), [&]() { return done; });
        return out;
    };
    CHECK(WaitResult([&](UltraIMResultCallback cb) { bob.BlockGroupMember(id, aliceId, cb); }, refused));
    CHECK(!refused && refused.code == UltraIMResultCode::PermissionDenied);
    bobEvents.Clear();
    UltraIMResult blockedResult;
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.BlockGroupMember(id, bobId, cb); }, blockedResult));
    CHECK(blockedResult.success);
    CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::ConversationRemove && e.conversationId == id;
    }));
    auto blockedList = Blocked(alice, id);
    CHECK(blockedList.size() == 1 && blockedList[0].contactId == bobId && !blockedList[0].displayName.empty());
    UltraIMResult notOwner;
    Blocked(bob, id, &notOwner);
    CHECK(!notOwner.success);
    CHECK(!WaitConversation([&](UltraIMConversationCallback cb) { bob.JoinGroup(id, cb); }, none, &refused));
    CHECK(refused.code == UltraIMResultCode::PermissionDenied);
    UltraIMResult unblocked;
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.UnblockGroupMember(id, bobId, cb); }, unblocked));
    CHECK(unblocked.success && Blocked(alice, id).empty());
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { bob.JoinGroup(id, cb); }, joined));

    // Private again: off the list.
    UltraIMConversation privateAgain;
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { alice.SetGroupPublic(id, false, cb); }, privateAgain));
    CHECK(!privateAgain.isPublic);
    for (const auto& g : Directory(bob, "")) CHECK(g.conversationId != id);
}

void TestCalls(DirectProvider& alice, Events& aliceEvents, DirectProvider& bob, Events& bobEvents,
               const std::string& aliceId, const std::string& bobId) {
    alice.SetCallUseDevices(false);
    bob.SetCallUseDevices(false);
    CHECK(alice.CanCall(bobId, false));
    CHECK(alice.CanCall(bobId, true) == UltraRtc_GetCapabilities().video);
    CHECK((alice.GetCapabilities() & UltraIMCapabilityFlags::VoiceCalls) == UltraIMCapabilityFlags::VoiceCalls);

    // Declined.
    std::string declined;
    CHECK(alice.StartCall(bobId, false, declined) && declined.rfind("call:", 0) == 0);
    CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::CallReceive && e.callId == declined && e.contactId == aliceId && !e.isVideo;
    }));
    CHECK(bob.EndCall(declined));
    CHECK(aliceEvents.WaitFor([&](const UltraIMEvent& e) {
        return IsCallState(e, declined, UltraIMCallState::Ended) && e.errorText == "declined";
    }));
    CHECK(!alice.EndCall(declined));                // over

    // Answered: audio flows both ways.
    std::string callId;
    CHECK(alice.StartCall(bobId, false, callId));
    std::string second;
    CHECK(alice.StartCall(bobId, false, second).code == UltraIMResultCode::InvalidState);
    CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::CallReceive && e.callId == callId;
    }));
    CHECK(bob.AcceptCall(callId, false));
    CHECK(aliceEvents.WaitFor([&](const UltraIMEvent& e) { return IsCallState(e, callId, UltraIMCallState::Active); }));
    CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) { return IsCallState(e, callId, UltraIMCallState::Active); }));

    std::atomic<int> bobHeard{0};
    std::atomic<int> aliceHeard{0};
    auto loud = [](const UltraRtcAudioFrame& f) {
        double sum = 0;
        for (int16_t v : f.samples) sum += static_cast<double>(v) * v;
        return !f.samples.empty() && std::sqrt(sum / static_cast<double>(f.samples.size())) > 3000.0;
    };
    const UltraRtcHandle aliceTrack = alice.GetCallAudioTrack(callId);
    const UltraRtcHandle bobTrack = bob.GetCallAudioTrack(callId);
    CHECK(aliceTrack != UltraRtcInvalidHandle && bobTrack != UltraRtcInvalidHandle);
    UltraRtc_SetAudioFrameCallback(bobTrack, [&](const UltraRtcAudioFrame& f) { if (loud(f)) ++bobHeard; });
    UltraRtc_SetAudioFrameCallback(aliceTrack, [&](const UltraRtcAudioFrame& f) { if (loud(f)) ++aliceHeard; });
    constexpr double kPi = 3.14159265358979323846;     // M_PI is not standard C++
    UltraRtcAudioFrame tone;
    tone.samples.resize(960);
    for (size_t i = 0; i < tone.samples.size(); ++i)
        tone.samples[i] = static_cast<int16_t>(10000.0 * std::sin(2.0 * kPi * 400.0 * static_cast<double>(i) / 48000.0));
    for (int i = 0; i < 25; ++i) {
        UltraRtc_SendAudioFrame(aliceTrack, tone);
        UltraRtc_SendAudioFrame(bobTrack, tone);
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    std::printf("  call: Bob heard %d loud frames, Alice %d\n", bobHeard.load(), aliceHeard.load());
    CHECK(bobHeard.load() >= 15);
    CHECK(aliceHeard.load() >= 15);

    // Muted: Bob hears nothing more from Alice.
    CHECK(alice.SetCallMuted(callId, true));
    const int heardBefore = bobHeard.load();
    for (int i = 0; i < 10; ++i) {
        UltraRtc_SendAudioFrame(aliceTrack, tone);
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    CHECK(bobHeard.load() == heardBefore);

    // Alice hangs up: Bob's call ends too.
    CHECK(alice.EndCall(callId));
    CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) {
        return IsCallState(e, callId, UltraIMCallState::Ended) && e.errorText.empty();
    }));
    CHECK(aliceEvents.WaitFor([&](const UltraIMEvent& e) { return IsCallState(e, callId, UltraIMCallState::Ended); }));
    CHECK(bob.GetCallAudioTrack(callId) == UltraRtcInvalidHandle);

    // Bob offline: the relay cannot deliver the invite and the call ends.
    bob.SignOut();
    CHECK(!bob.CanCall(aliceId, false));            // no relay socket
    std::string unreachable;
    CHECK(alice.StartCall(bobId, false, unreachable));
    CHECK(aliceEvents.WaitFor([&](const UltraIMEvent& e) {
        return IsCallState(e, unreachable, UltraIMCallState::Ended) && e.errorText == "offline";
    }));
}

// A 1:1 video call: pictures fed into Alice's track reach Bob's remote
// sink, Bob's camera going off reaches Alice, then Alice hangs up.
void TestVideoCall(DirectProvider& alice, Events& aliceEvents, DirectProvider& bob, Events& bobEvents,
                   const std::string& bobId) {
    UltraRtcVideoConfig small;
    small.width = 320;
    small.height = 240;
    small.fps = 25;
    small.bitrateKbps = 400;
    alice.SetCallVideoConfig(small);
    bob.SetCallVideoConfig(small);
    CHECK(alice.CanCall(bobId, true));

    std::string callId;
    CHECK(alice.StartCall(bobId, true, callId));
    CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::CallReceive && e.callId == callId && e.isVideo;
    }));
    std::mutex mutex;
    int bobSaw = 0, bobWidth = 0;
    uint8_t bobCentre[3] = {0, 0, 0};
    CHECK(bob.SetCallVideoSinks(callId, [&](const uint8_t* rgba, int width, int height) {
        std::lock_guard<std::mutex> lock(mutex);
        ++bobSaw;
        bobWidth = width;
        const size_t at = (static_cast<size_t>(height / 2) * static_cast<size_t>(width) + static_cast<size_t>(width / 2)) * 4;
        bobCentre[0] = rgba[at];
        bobCentre[1] = rgba[at + 1];
        bobCentre[2] = rgba[at + 2];
    }, nullptr));
    CHECK(bob.AcceptCall(callId, true));
    CHECK(aliceEvents.WaitFor([&](const UltraIMEvent& e) { return IsCallState(e, callId, UltraIMCallState::Active); }));
    CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) { return IsCallState(e, callId, UltraIMCallState::Active); }));
    const UltraRtcHandle aliceVideo = alice.GetCallVideoTrack(callId);
    CHECK(aliceVideo != UltraRtcInvalidHandle);

    // Alice's "camera": purple pictures, paced like one.
    UltraRtcVideoFrame picture;
    picture.width = 320;
    picture.height = 240;
    picture.rgba.resize(320 * 240 * 4);
    for (size_t i = 0; i < picture.rgba.size(); i += 4) {
        picture.rgba[i] = 150;
        picture.rgba[i + 1] = 40;
        picture.rgba[i + 2] = 200;
        picture.rgba[i + 3] = 255;
    }
    // The video track may open a moment after the audio one.
    for (int i = 0; i < 50 && !UltraRtc_IsTrackOpen(aliceVideo); ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    for (int i = 0; i < 25; ++i) {
        UltraRtc_SendVideoFrame(aliceVideo, picture);
        std::this_thread::sleep_for(std::chrono::milliseconds(40));
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    {
        std::lock_guard<std::mutex> lock(mutex);
        std::printf("  video call: Bob saw %d pictures, %d wide, centre %d,%d,%d\n", bobSaw, bobWidth,
                    bobCentre[0], bobCentre[1], bobCentre[2]);
        CHECK(bobSaw >= 15 && bobWidth == 320);
        CHECK(bobCentre[0] > 120 && bobCentre[0] < 180 && bobCentre[2] > 170);
    }

    // Bob's camera goes off: Alice hears of it.
    CHECK(bob.SetCallCamera(callId, false));
    CHECK(aliceEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::CallMediaChange && e.callId == callId && !e.isVideo;
    }));
    // Sinks removed: nothing is called after this returns.
    CHECK(bob.SetCallVideoSinks(callId, nullptr, nullptr));

    CHECK(alice.EndCall(callId));
    CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) { return IsCallState(e, callId, UltraIMCallState::Ended); }));
    // The media connection closing before the relayed hang-up arrives is a
    // hang-up for Bob too, not a lost call.
    std::this_thread::sleep_for(std::chrono::milliseconds(2000));
    CHECK(!bobEvents.Any([&](const UltraIMEvent& e) { return IsCallState(e, callId, UltraIMCallState::Failed); }));
}
#endif

// ============================================================================
// THE LOCAL NETWORK, NO RELAY
// ============================================================================
#if !defined(_WIN32)

bool WaitUntil(const std::function<bool()>& condition, int seconds = 20) {
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(seconds);
    while (std::chrono::steady_clock::now() < end) {
        if (condition()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    return condition();
}

std::vector<UltraIMContact> Nearby(DirectProvider& provider) {
    std::vector<UltraIMContact> out;
    provider.FetchNearbyContacts([&](const UltraIMResult&, const std::vector<UltraIMContact>& list) { out = list; });
    return out;
}

bool HasNearby(DirectProvider& provider, const std::string& userId) {
    for (const auto& c : Nearby(provider)) {
        if (c.contactId == userId) return true;
    }
    return false;
}

// Carol and Dave sign in with no relay server at all. Dave is told Carol's
// address (mDNS is the next test): the connection proves who each is, they
// add each other, chat peer to peer, call, and a message waits for Dave
// while he is away.
void TestLocalNetwork() {
    const fs::path base = TempDir("lan");
    ProviderTimings timings;
    timings.lanDiscoveryMs = 0;             // addresses only here
    Events carolEvents, daveEvents;
    auto carol = std::make_unique<DirectProvider>("carol");
    auto dave = std::make_unique<DirectProvider>("dave");
    carol->SetTimings(timings);
    dave->SetTimings(timings);
    carol->SetCallUseDevices(false);
    dave->SetCallUseDevices(false);
    UltraIMConfig carolConfig, daveConfig;
    carolConfig.dataDirectory = UltraCanvas::PathToUtf8(base / "carol");
    daveConfig.dataDirectory = UltraCanvas::PathToUtf8(base / "dave");
    CHECK(carol->Initialize(carolConfig, carolEvents.Sink()));
    CHECK(dave->Initialize(daveConfig, daveEvents.Sink()));
    CHECK(!carol->HasStoredSession() && !dave->HasStoredSession());

    UltraIMCredentials login;
    login.loginType = UltraIMLoginType::KeyPair;
    login.createAccount = true;             // and no server: the local network only
    login.displayName = "Carol";
    UltraIMResult r;
    CHECK(WaitResult([&](UltraIMResultCallback cb) { carol->SignIn(login, cb); }, r) && r);
    login.displayName = "Dave";
    CHECK(WaitResult([&](UltraIMResultCallback cb) { dave->SignIn(login, cb); }, r) && r);
    CHECK(carol->GetConnectionState() == UltraIMConnectionState::Connected);
    const std::string carolId = carol->GetLocalUserId();
    const std::string daveId = dave->GetLocalUserId();
    CHECK(carol->GetLanPort() > 0 && dave->GetLanPort() > 0);
    // The next start signs in by itself - also with a second provider's vault
    // in the same process (DeviceKeyVault::Use takes turns).
    CHECK(carol->HasStoredSession() && dave->HasStoredSession());
    // An application asks this at every event (UltraIM_GetProviderInfo), so
    // the vault is not opened for it - which would wait while another one is
    // open, and derive the vault's key each time: 230 messages at once froze
    // ChatCube for minutes.
    {
        UltraVault::DeviceKeyVault other(UltraCanvas::PathToUtf8(base / "other-vault"), {"other.vault", "test.other."});
        std::future<bool> answer;
        bool atOnce = false;
        CHECK(other.Use([&](UltraVault::DeviceKeyVault&) {
            answer = std::async(std::launch::async, [&]() { return carol->HasStoredSession(); });
            atOnce = answer.wait_for(std::chrono::seconds(3)) == std::future_status::ready;
        }));
        CHECK(atOnce && answer.get());
    }

    // Without a relay nobody far away can be found, and groups need one.
    UltraIMConversation none;
    CHECK(!WaitConversation([&](UltraIMConversationCallback cb) {
        carol->AddContact("0123456789abcdef0123456789abcdef", cb);
    }, none));
    CHECK(!WaitConversation([&](UltraIMConversationCallback cb) { carol->CreateGroup("Team", {daveId}, cb); }, none));

    dave->AddLanAddress("127.0.0.1", carol->GetLanPort());
    CHECK(WaitUntil([&]() { return carol->IsOnLan(daveId) && dave->IsOnLan(carolId); }));
    CHECK(HasNearby(*carol, daveId));
    CHECK(HasNearby(*dave, carolId));
    {
        auto nearby = Nearby(*carol);
        CHECK(nearby.size() == 1 && nearby[0].displayName == "Dave");
    }

    UltraIMConversation withDave, withCarol;
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { carol->AddContact(daveId, cb); }, withDave));
    // Dave is told: Carol's chat is in his list before she writes.
    CHECK(daveEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::ConversationUpdate && e.conversationId == carolId &&
               e.conversation.title == "Carol";
    }));
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { dave->AddContact(carolId, cb); }, withCarol));
    CHECK(withDave.title == "Dave" && withCarol.title == "Carol");
    CHECK(withDave.presence == UltraIMPresence::Online);
    CHECK(!HasNearby(*carol, daveId));      // a contact now, not a stranger nearby

    // A message: the data channel is set up through the local connection.
    UltraIMSendOptions o1;
    o1.clientMessageId = "lan-1";
    CHECK(carol->SendText(daveId, "hello across the room", o1));
    CHECK(daveEvents.WaitFor([](const UltraIMEvent& e) { return IsReceived(e, "hello across the room"); }));
    // A picture over the local connection, with no relay anywhere.
    {
        const std::vector<uint8_t> lanBytes = WritePattern(base / "lan.png", 80000, 3);
        CHECK(PictureArrives(*carol, *dave, daveEvents, daveId, UltraCanvas::PathToUtf8(base / "lan.png"), lanBytes, "nearby"));
    }
    CHECK(carolEvents.WaitFor([](const UltraIMEvent& e) { return IsDelivered(e, "lan-1", UltraIMDeliveryStatus::Delivered); }));
    CHECK(carol->CountSentOverLink() >= 1 && carol->CountSentOverRelay() == 0);
    CHECK(dave->MarkRead(carolId, ""));
    CHECK(carolEvents.WaitFor([](const UltraIMEvent& e) { return IsDelivered(e, "lan-1", UltraIMDeliveryStatus::Read); }));

    // A call over the local network.
    if (UltraRtc_GetCapabilities().audio) {
        CHECK(carol->CanCall(daveId, false));
        std::string callId;
        CHECK(carol->StartCall(daveId, false, callId));
        CHECK(daveEvents.WaitFor([&](const UltraIMEvent& e) {
            return e.type == UltraIMEventType::CallReceive && e.callId == callId;
        }));
        CHECK(dave->AcceptCall(callId, false));
        CHECK(carolEvents.WaitFor([&](const UltraIMEvent& e) { return IsCallState(e, callId, UltraIMCallState::Active); }));
        CHECK(carol->EndCall(callId));
        CHECK(daveEvents.WaitFor([&](const UltraIMEvent& e) { return IsCallState(e, callId, UltraIMCallState::Ended); }));
    }

    // Dave goes away: Carol sees him offline, and her message waits.
    dave->SignOut();
    CHECK(carolEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::PresenceChange && e.contactId == daveId &&
               e.presence == UltraIMPresence::Offline;
    }));
    UltraIMSendOptions o2;
    o2.clientMessageId = "lan-2";
    CHECK(carol->SendText(daveId, "when you are back", o2));
    std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    CHECK(!carolEvents.Any([](const UltraIMEvent& e) { return IsDelivered(e, "lan-2", UltraIMDeliveryStatus::Delivered); }));
    // Back (the stored identity, no server): he dials Carol again and gets it.
    UltraIMCredentials again;
    again.loginType = UltraIMLoginType::KeyPair;
    CHECK(WaitResult([&](UltraIMResultCallback cb) { dave->SignIn(again, cb); }, r) && r);
    CHECK(dave->GetLocalUserId() == daveId);
    CHECK(daveEvents.WaitFor([](const UltraIMEvent& e) { return IsReceived(e, "when you are back"); }));
    CHECK(carolEvents.WaitFor([](const UltraIMEvent& e) { return IsDelivered(e, "lan-2", UltraIMDeliveryStatus::Delivered); }));

    carol->Shutdown();
    dave->Shutdown();
    std::error_code ec;
    fs::remove_all(base, ec);
}

// Finding each other over mDNS (_chatcube._tcp), with no address given.
// Needs the system's mDNS responder (Avahi, Bonjour, Windows 10 1703+).
void TestLocalNetworkDiscovery() {
    const fs::path base = TempDir("mdns");
    ProviderTimings timings;
    timings.lanDiscoveryMs = 1000;
    Events eveEvents, frankEvents;
    auto eve = std::make_unique<DirectProvider>("eve");
    auto frank = std::make_unique<DirectProvider>("frank");
    eve->SetTimings(timings);
    frank->SetTimings(timings);
    UltraIMConfig eveConfig, frankConfig;
    eveConfig.dataDirectory = UltraCanvas::PathToUtf8(base / "eve");
    frankConfig.dataDirectory = UltraCanvas::PathToUtf8(base / "frank");
    CHECK(eve->Initialize(eveConfig, eveEvents.Sink()));
    CHECK(frank->Initialize(frankConfig, frankEvents.Sink()));
    UltraIMCredentials login;
    login.loginType = UltraIMLoginType::KeyPair;
    login.createAccount = true;
    login.displayName = "Eve";
    UltraIMResult r;
    CHECK(WaitResult([&](UltraIMResultCallback cb) { eve->SignIn(login, cb); }, r) && r);
    login.displayName = "Frank";
    CHECK(WaitResult([&](UltraIMResultCallback cb) { frank->SignIn(login, cb); }, r) && r);
    const std::string eveId = eve->GetLocalUserId();
    const std::string frankId = frank->GetLocalUserId();

    const bool found = WaitUntil([&]() { return HasNearby(*eve, frankId) && HasNearby(*frank, eveId); }, 15);
    const bool required = !UltraCanvas::GetEnvUtf8("ULTRAIM_TEST_MDNS_REQUIRED").empty();
    if (!found && !required) {
        std::printf("  mDNS discovery: SKIP (no mDNS responder answered - Avahi not running?)\n");
    } else {
        CHECK(found);
        CHECK(eveEvents.Any([](const UltraIMEvent& e) { return e.type == UltraIMEventType::NearbyChange; }));
        // Added from the nearby list alone: the connection is made, then proven.
        UltraIMConversation withFrank;
        CHECK(WaitConversation([&](UltraIMConversationCallback cb) { eve->AddContact(frankId, cb); }, withFrank));
        CHECK(withFrank.title == "Frank");
        CHECK(eve->IsOnLan(frankId));
        std::printf("  mDNS discovery: found each other, %s added %s\n", "Eve", withFrank.title.c_str());
    }
    eve->Shutdown();
    frank->Shutdown();
    std::error_code ec;
    fs::remove_all(base, ec);
}
#endif

#if !defined(_WIN32)
// How many messages the relay wrote to its outbox for `to` on `channel`,
// waiting up to `seconds` for `count` of them.
int OutboxCount(const fs::path& outbox, const std::string& channel, const std::string& to, int count,
                int seconds = 10) {
    int found = 0;
    for (int waited = 0; waited < seconds * 10; ++waited) {
        std::ifstream in(outbox);
        std::string line;
        found = 0;
        while (std::getline(in, line)) {
            if (line.find("\"channel\": \"" + channel + "\"") != std::string::npos &&
                line.find("\"to\": \"" + to + "\"") != std::string::npos)
                ++found;
        }
        if (found >= count) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    return found;
}

// The last code the relay wrote to its outbox for `to` on `channel`
// ("email" / "phone"), at most `seconds` waiting for the `count`th message.
std::string OutboxCode(const fs::path& outbox, const std::string& channel, const std::string& to, int count,
                       int seconds = 10) {
    for (int waited = 0; waited < seconds * 10; ++waited) {
        std::ifstream in(outbox);
        std::string line, last;
        int found = 0;
        while (std::getline(in, line)) {
            if (line.find("\"channel\": \"" + channel + "\"") == std::string::npos) continue;
            if (line.find("\"to\": \"" + to + "\"") == std::string::npos) continue;
            ++found;
            last = line;
        }
        if (found >= count) {
            for (size_t i = 0; i + 6 <= last.size(); ++i) {
                bool six = true;
                for (size_t k = 0; k < 6; ++k) six = six && std::isdigit(static_cast<unsigned char>(last[i + k]));
                const bool alone = (i == 0 || !std::isdigit(static_cast<unsigned char>(last[i - 1]))) &&
                                   (i + 6 == last.size() || !std::isdigit(static_cast<unsigned char>(last[i + 6])));
                if (six && alone) return last.substr(i, 6);
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    return std::string();
}

UltraIMAccountProfile FetchProfile(DirectProvider& provider) {
    UltraIMAccountProfile out;
    std::mutex mutex;
    std::condition_variable cv;
    bool done = false;
    provider.FetchAccountProfile([&](const UltraIMResult&, const UltraIMAccountProfile& p) {
        std::lock_guard<std::mutex> lock(mutex);
        out = p;
        done = true;
        cv.notify_all();
    });
    std::unique_lock<std::mutex> lock(mutex);
    cv.wait_for(lock, std::chrono::seconds(10), [&]() { return done; });
    return out;
}

// The last link the relay e-mailed to `to` (the outbox's JSON line, its
// text), at most `seconds` waiting for the `count`th message.
std::string OutboxLink(const fs::path& outbox, const std::string& to, int count, int seconds = 10) {
    for (int waited = 0; waited < seconds * 10; ++waited) {
        std::ifstream in(outbox);
        std::string line, last;
        int found = 0;
        while (std::getline(in, line)) {
            if (line.find("\"channel\": \"email\"") == std::string::npos) continue;
            if (line.find("\"to\": \"" + to + "\"") == std::string::npos) continue;
            ++found;
            last = line;
        }
        if (found >= count) {
            const size_t start = last.find("http");
            if (start == std::string::npos) return std::string();
            size_t end = start;
            while (end < last.size() && last[end] != '\\' && last[end] != '"' && last[end] != ' ') ++end;
            return last.substr(start, end - start);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    return std::string();
}

// A link opened in a browser: its page (GET), and the page's form sent (POST).
int OpenLink(const std::string& link, std::string* page = nullptr) {
    UltraNetResponse response;
    UltraNetHttpOptions options;
    options.timeoutMs = 5000;
    UltraNet_HttpGet(link, response, options);          // a 410 is an answer too
    if (page) *page = response.GetBodyAsString();
    return response.statusCode;
}

int ApproveRecovery(const std::string& relayUrl, const std::string& link) {
    const size_t at = link.find("token=");
    if (at == std::string::npos) return 0;
    const std::string form = link.substr(at);        // token_urlsafe: nothing to escape
    UltraNetResponse response;
    UltraNetHttpOptions options;
    options.timeoutMs = 5000;
    UltraNet_HttpPost(relayUrl + "/recover", std::vector<uint8_t>(form.begin(), form.end()), response, options);
    return response.statusCode;
}

// Confirming the e-mail (the link the relay e-mails) and the phone (the code
// it texts), recovery on, and the ID brought back on a computer that never
// had it - by the link the relay e-mails, approved on its page.
void TestRecovery(const std::string& relayUrl, const fs::path& base) {
    const fs::path outbox = base / "outbox.jsonl";
    UltraIMResult r;
    std::string userId;
    {
        Events events;
        DirectProvider rita("rita");
        UltraIMConfig config;
        config.dataDirectory = UltraCanvas::PathToUtf8(base / "rita");
        CHECK(rita.Initialize(config, events.Sink()));
        UltraIMCredentials create;
        create.loginType = UltraIMLoginType::KeyPair;
        create.server = relayUrl;
        create.createAccount = true;
        create.displayName = "Rita";
        create.email = "rita@example.org";
        create.phoneNumber = "+49 151 2345 6789";
        CHECK(WaitResult([&](UltraIMResultCallback cb) { rita.SignIn(create, cb); }, r) && r);
        userId = rita.GetLocalUserId();
        // The sign-in sent the e-mail and phone: a link to the one, a code to the other.
        UltraIMAccountProfile profile;
        for (int i = 0; i < 50 && !(profile = FetchProfile(rita)).recoveryAvailable; ++i)
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        CHECK(profile.recoveryAvailable && profile.phoneCodesAvailable);
        CHECK(!profile.emailVerified && !profile.recoveryEnabled);
        // Not before the address is confirmed; and it takes no code.
        CHECK(WaitResult([&](UltraIMResultCallback cb) { rita.SetRecoveryEnabled(true, cb); }, r) && !r);
        CHECK(WaitResult([&](UltraIMResultCallback cb) { rita.VerifyContact(UltraIMContactChannel::Email, "000000", cb); }, r) && !r);
        const std::string confirmLink = OutboxLink(outbox, "rita@example.org", 1);
        CHECK(confirmLink.find("/confirm-email?token=") != std::string::npos);
        std::string page;
        CHECK(OpenLink(confirmLink, &page) == 200 && page.find("is confirmed") != std::string::npos);
        CHECK(OpenLink(confirmLink) == 410);                // once
        const std::string phoneCode = OutboxCode(outbox, "phone", "+4915123456789", 1);
        CHECK(phoneCode.size() == 6);
        CHECK(WaitResult([&](UltraIMResultCallback cb) { rita.VerifyContact(UltraIMContactChannel::Phone, phoneCode, cb); }, r) && r);
        CHECK(WaitResult([&](UltraIMResultCallback cb) { rita.SetRecoveryEnabled(true, cb); }, r) && r);
        profile = FetchProfile(rita);
        CHECK(profile.emailVerified && profile.phoneVerified && profile.recoveryEnabled);
        // A computer with an ID refuses to recover one.
        bool started = false;
        std::mutex mutex;
        std::condition_variable cv;
        bool done = false;
        rita.StartRecovery(relayUrl, "rita@example.org", [&](const UltraIMResult& res, const UltraIMRecoveryChallenge&) {
            std::lock_guard<std::mutex> lock(mutex);
            started = res.success;
            done = true;
            cv.notify_all();
        });
        {
            std::unique_lock<std::mutex> lock(mutex);
            cv.wait_for(lock, std::chrono::seconds(10), [&]() { return done; });
        }
        CHECK(done && !started);
        rita.Shutdown();
    }
    {
        // Another computer: nothing in its data folder.
        Events events;
        DirectProvider again("rita");
        UltraIMConfig config;
        config.dataDirectory = UltraCanvas::PathToUtf8(base / "rita-new-computer");
        CHECK(again.Initialize(config, events.Sink()));
        CHECK(!again.HasStoredSession());
        UltraIMRecoveryChallenge challenge;
        std::mutex mutex;
        std::condition_variable cv;
        bool done = false;
        UltraIMResult started;
        again.StartRecovery(relayUrl, " Rita@Example.org ", [&](const UltraIMResult& res, const UltraIMRecoveryChallenge& c) {
            std::lock_guard<std::mutex> lock(mutex);
            started = res;
            challenge = c;
            done = true;
            cv.notify_all();
        });
        {
            std::unique_lock<std::mutex> lock(mutex);
            cv.wait_for(lock, std::chrono::seconds(15), [&]() { return done; });
        }
        CHECK(started && !challenge.recoveryId.empty() && challenge.expiresInSeconds > 0);
        UltraIMRecoveryAnswer answer;
        answer.server = relayUrl;
        answer.recoveryId = challenge.recoveryId;
        // Waiting for the link to be opened.
        CHECK(WaitResult([&](UltraIMResultCallback cb) { again.FinishRecovery(answer, cb); }, r) &&
              r.code == UltraIMResultCode::NeedsInput);
        const std::string link = OutboxLink(outbox, "rita@example.org", 2);
        CHECK(link.find("/recover?token=") != std::string::npos);
        // Opening it only asks.
        std::string page;
        CHECK(OpenLink(link, &page) == 200 && page.find("method=\"post\"") != std::string::npos);
        CHECK(WaitResult([&](UltraIMResultCallback cb) { again.FinishRecovery(answer, cb); }, r) &&
              r.code == UltraIMResultCode::NeedsInput);
        // Another recovery id is not this computer's.
        UltraIMRecoveryAnswer other = answer;
        other.recoveryId = "not-the-one-started";
        CHECK(WaitResult([&](UltraIMResultCallback cb) { again.FinishRecovery(other, cb); }, r) && !r &&
              r.code == UltraIMResultCode::InvalidArgument);
        CHECK(ApproveRecovery(relayUrl, link) == 200);
        CHECK(WaitResult([&](UltraIMResultCallback cb) { again.FinishRecovery(answer, cb); }, r) && r);
        CHECK(again.HasStoredSession());
        // And it signs in as Rita, with no more than the stored session.
        UltraIMCredentials stored;
        stored.loginType = UltraIMLoginType::KeyPair;
        CHECK(WaitResult([&](UltraIMResultCallback cb) { again.SignIn(stored, cb); }, r) && r);
        CHECK(again.GetLocalUserId() == userId);
        const UltraIMAccountProfile profile = FetchProfile(again);
        CHECK(profile.displayName == "Rita" && profile.email == "rita@example.org" && profile.recoveryEnabled);
        // Rita heard of it: a third e-mail (the confirmation, the recovery
        // link, the notice).
        CHECK(OutboxCount(outbox, "email", "rita@example.org", 3) >= 3);
        again.Shutdown();
    }
}

// The owner's profile picture: Alice sets one, Bob (her contact) gets it
// sealed, through the link or the relay's queue, and sees it on her chat, in
// his contacts and beside her messages; one too large or no picture at all
// is refused and changes nothing; an update without pictureChanged leaves it;
// removing it takes it away at Bob's too; Carol, added after it was set, gets
// it once she is a contact. (POSIX only, as the end-to-end test that calls it.)
bool HasPicture(const UltraIMEvent& e, const std::string& conversationId, bool present) {
    return e.type == UltraIMEventType::ConversationUpdate && e.conversationId == conversationId &&
           e.conversation.avatarPath.empty() != present;
}

void TestProfilePicture(DirectProvider& alice, Events& aliceEvents, DirectProvider& bob, Events& bobEvents,
                        const std::string& aliceId, const std::string& bobId, const std::string& relayUrl,
                        const fs::path& base, const ProviderTimings& timings) {
    UltraIMAccountProfile profile = FetchProfile(alice);
    CHECK(profile.pictureSupported && profile.picturePath.empty());

    // A JPEG's first bytes, and the rest a pattern: Direct checks the kind,
    // never decodes it.
    std::vector<uint8_t> jpeg = WritePattern(base / "me.jpg", 6000, 7);
    jpeg[0] = 0xFF;
    jpeg[1] = 0xD8;
    jpeg[2] = 0xFF;
    {
        std::FILE* f = UltraCanvas::OpenFileUtf8(UltraCanvas::PathToUtf8(base / "me.jpg"), "wb");
        if (f) {
            std::fwrite(jpeg.data(), 1, jpeg.size(), f);
            std::fclose(f);
        }
    }
    UltraIMResult r;
    bobEvents.Clear();
    profile.pictureChanged = true;
    profile.picturePath = UltraCanvas::PathToUtf8(base / "me.jpg");
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.UpdateAccountProfile(profile, cb); }, r) && r);
    // Alice keeps a copy of her own; the file handed over may go.
    const std::string kept = FetchProfile(alice).picturePath;
    CHECK(!kept.empty() && kept != profile.picturePath && ReadBytes(kept) == jpeg);

    UltraIMEvent got;
    CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) { return HasPicture(e, aliceId, true); }, &got, 60));
    const std::string atBob = got.conversation.avatarPath;
    CHECK(ReadBytes(atBob) == jpeg);
    // In Bob's list of chats and of contacts, and beside her messages.
    std::vector<UltraIMConversation> chats;
    bob.FetchConversations([&](const UltraIMResult&, const std::vector<UltraIMConversation>& list) { chats = list; });
    bool listed = false;
    for (const auto& c : chats) listed = listed || (c.conversationId == aliceId && c.avatarPath == atBob);
    CHECK(listed);
    bool contact = false;
    bob.FetchContacts([&](const UltraIMResult&, const std::vector<UltraIMContact>& list) {
        for (const auto& c : list) contact = contact || (c.contactId == aliceId && c.avatarPath == atBob);
    });
    CHECK(contact);
    UltraIMSendOptions say;
    say.clientMessageId = "msg-with-face";
    CHECK(alice.SendText(bobId, "with my face", say));
    CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) {
        return IsReceived(e, "with my face") && e.message.senderAvatarPath == atBob;
    }));
    // Taken away again (unread, so for both), leaving the history the rest
    // of the test counts as it was.
    CHECK(alice.DeleteMessage(bobId, "msg-with-face", UltraIMDeleteScope::ForEveryone));
    CHECK(bobEvents.WaitFor([](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::MessageDelete && e.message.messageId == "msg-with-face";
    }));

    // Refused, and nothing changes: too large, not a picture.
    WritePattern(base / "big.jpg", 40000, 9);
    profile.picturePath = UltraCanvas::PathToUtf8(base / "big.jpg");
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.UpdateAccountProfile(profile, cb); }, r));
    CHECK(!r && r.code == UltraIMResultCode::InvalidArgument);
    WritePattern(base / "words.jpg", 3000, 2);
    profile.picturePath = UltraCanvas::PathToUtf8(base / "words.jpg");
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.UpdateAccountProfile(profile, cb); }, r));
    CHECK(!r && r.code == UltraIMResultCode::InvalidArgument);
    CHECK(FetchProfile(alice).picturePath == kept);
    // An update without pictureChanged (a new name, say) leaves the picture.
    UltraIMAccountProfile renamed = FetchProfile(alice);
    renamed.picturePath.clear();
    renamed.pictureChanged = false;
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.UpdateAccountProfile(renamed, cb); }, r) && r);
    CHECK(FetchProfile(alice).picturePath == kept);

    // Carol, a contact made after the picture was set, gets it then.
    Events carolEvents;
    DirectProvider carol("carol");
    carol.SetTimings(timings);
    UltraIMConfig carolConfig;
    carolConfig.dataDirectory = UltraCanvas::PathToUtf8(base / "carol");
    CHECK(carol.Initialize(carolConfig, carolEvents.Sink()));
    UltraIMCredentials carolLogin;
    carolLogin.loginType = UltraIMLoginType::KeyPair;
    carolLogin.server = relayUrl;
    carolLogin.displayName = "Carol";
    carolLogin.createAccount = true;
    CHECK(WaitResult([&](UltraIMResultCallback cb) { carol.SignIn(carolLogin, cb); }, r) && r);
    const std::string carolId = carol.GetLocalUserId();
    // Carol adds Alice and writes: Alice knows her only as someone who wrote
    // (the relay's contact.added makes her a contact of Alice's, though -
    // so Alice adding her below is what any later contact would see).
    UltraIMConversation toAlice;
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { carol.AddContact(aliceId, cb); }, toAlice));
    UltraIMConversation withCarol;
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { alice.AddContact(carolId, cb); }, withCarol));
    CHECK(carolEvents.WaitFor([&](const UltraIMEvent& e) { return HasPicture(e, aliceId, true); }, &got, 60));
    CHECK(ReadBytes(got.conversation.avatarPath) == jpeg);
    carol.SignOut();
    carol.Shutdown();

    // Removed: gone at Bob's too, file and all.
    bobEvents.Clear();
    aliceEvents.Clear();
    profile.picturePath.clear();
    profile.pictureChanged = true;
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.UpdateAccountProfile(profile, cb); }, r) && r);
    CHECK(FetchProfile(alice).picturePath.empty() && !fs::exists(UltraCanvas::PathFromUtf8(kept)));
    CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) { return HasPicture(e, aliceId, false); }, nullptr, 60));
    CHECK(!fs::exists(UltraCanvas::PathFromUtf8(atBob)));
    std::printf("  profile picture: set, shared, refused when too large or no picture, sent to a later contact, removed\n");
}

// One person of the delivery test: a provider with its events, signed up.
struct Person {
    Events events;
    std::unique_ptr<DirectProvider> provider;
    UltraIMCredentials login;       // to sign in again with (no createAccount, the relay remembered)
    std::string id;

    bool Join(const std::string& name, const std::string& relayUrl, const fs::path& base,
              const ProviderTimings& timings) {
        provider = std::make_unique<DirectProvider>(name);
        provider->SetTimings(timings);
        UltraIMConfig config;
        config.dataDirectory = UltraCanvas::PathToUtf8(base / name);
        if (!provider->Initialize(config, events.Sink())) return false;
        login.loginType = UltraIMLoginType::KeyPair;
        login.server = relayUrl;
        login.displayName = name;
        login.createAccount = true;
        UltraIMResult r;
        if (!WaitResult([&](UltraIMResultCallback cb) { provider->SignIn(login, cb); }, r) || !r) return false;
        id = provider->GetLocalUserId();
        login.createAccount = false;
        login.server.clear();
        return id.size() == 32;
    }
    bool Back() {
        UltraIMResult r;
        return WaitResult([&](UltraIMResultCallback cb) { provider->SignIn(login, cb); }, r) && r;
    }
};

// A file Direct takes for a picture: a JPEG's first bytes, the rest a pattern.
std::vector<uint8_t> WriteJpeg(const fs::path& path, size_t size, uint8_t seed) {
    std::vector<uint8_t> bytes = WritePattern(path, size, seed);
    bytes[0] = 0xFF;
    bytes[1] = 0xD8;
    bytes[2] = 0xFF;
    std::FILE* f = UltraCanvas::OpenFileUtf8(UltraCanvas::PathToUtf8(path), "wb");
    if (f) {
        std::fwrite(bytes.data(), 1, bytes.size(), f);
        std::fclose(f);
    }
    return bytes;
}

bool SetPicture(DirectProvider& who, const fs::path& file) {
    UltraIMAccountProfile profile = FetchProfile(who);
    profile.pictureChanged = true;
    profile.picturePath = UltraCanvas::PathToUtf8(file);
    UltraIMResult r;
    return WaitResult([&](UltraIMResultCallback cb) { who.UpdateAccountProfile(profile, cb); }, r) && r;
}

// What goes wrong between a picture set and a picture seen. Dora has two
// contacts, Erik and Fred:
//  - a second picture replaces the first at Erik's, the first one's file gone;
//  - the chat AddContact hands back has the picture (a host writes that
//    chat over the row it shows);
//  - Fred's ID is not on the relay any more (as someone met on the local
//    network, or an ID of another relay): the request with his copy and
//    Erik's is refused as a whole, and Erik gets his all the same;
//  - Erik's file of the picture is lost: Dora's next message says which
//    version she has, Erik asks for it, and has it again;
//  - the pictures are kept with the data ("pictures"), and so is a file
//    that arrived ("media"); what an older ChatCube left in the cache's
//    media folder is moved there at the start, the message's record too;
//  - a phone number longer than the relay takes is refused before anything
//    is stored.
// (POSIX only, as the end-to-end test that calls it.)
void TestProfilePictureDelivery(const std::string& relayUrl, const fs::path& base, const ProviderTimings& timings) {
    Person dora, erik, fred;
    CHECK(dora.Join("dora", relayUrl, base, timings));
    CHECK(erik.Join("erik", relayUrl, base, timings));
    CHECK(fred.Join("fred", relayUrl, base, timings));
    const auto chatWithDora = [&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::ConversationUpdate && e.conversationId == dora.id;
    };
    UltraIMConversation chat;
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { dora.provider->AddContact(erik.id, cb); }, chat));
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { dora.provider->AddContact(fred.id, cb); }, chat));
    CHECK(erik.events.WaitFor(chatWithDora));
    CHECK(fred.events.WaitFor(chatWithDora));

    // A picture, then another: Erik shows the second, the first one's file gone.
    const std::vector<uint8_t> first = WriteJpeg(base / "dora-1.jpg", 5000, 3);
    CHECK(SetPicture(*dora.provider, base / "dora-1.jpg"));
    UltraIMEvent got;
    CHECK(erik.events.WaitFor([&](const UltraIMEvent& e) { return HasPicture(e, dora.id, true); }, &got, 60));
    const std::string firstAtErik = got.conversation.avatarPath;
    CHECK(ReadBytes(firstAtErik) == first);
    // With the data, not in the cache: the contact's, and Dora's own.
    CHECK(UltraCanvas::PathFromUtf8(firstAtErik).parent_path().filename() == "pictures");
    CHECK(UltraCanvas::PathFromUtf8(FetchProfile(*dora.provider).picturePath).parent_path().filename() == "pictures");
    const std::vector<uint8_t> second = WriteJpeg(base / "dora-2.jpg", 7000, 4);
    CHECK(SetPicture(*dora.provider, base / "dora-2.jpg"));
    CHECK(erik.events.WaitFor([&](const UltraIMEvent& e) {
        return HasPicture(e, dora.id, true) && e.conversation.avatarPath != firstAtErik;
    }, &got, 60));
    const std::string secondAtErik = got.conversation.avatarPath;
    CHECK(ReadBytes(secondAtErik) == second);
    CHECK(!fs::exists(UltraCanvas::PathFromUtf8(firstAtErik)));

    // Dora added once more: the chat handed back has her picture.
    UltraIMConversation again;
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { erik.provider->AddContact(dora.id, cb); }, again));
    CHECK(again.avatarPath == secondAtErik);

    // Both away, and Fred's ID gone from the relay.
    dora.events.Clear();
    erik.provider->SignOut();
    fred.provider->SignOut();
    for (const std::string& gone : {erik.id, fred.id}) {
        CHECK(dora.events.WaitFor([&](const UltraIMEvent& e) {
            return e.type == UltraIMEventType::PresenceChange && e.contactId == gone &&
                   e.presence != UltraIMPresence::Online;
        }));
    }
    {
        UltraDbConnectionConfig config;
        config.name = "relay-raw";
        config.driver = "sqlite";
        config.database = UltraCanvas::PathToUtf8(base / "relay.sqlite3");
        CHECK(UltraDb_RegisterConnection(config));
        UltraDb_Exec("relay-raw", "PRAGMA foreign_keys=OFF");
        CHECK(UltraDb_Exec("relay-raw", "UPDATE users SET user_id='gone-' || user_id WHERE user_id=?", {fred.id}));
        UltraDb_CloseConnection("relay-raw");
    }
    // A third picture: the relay refuses the request that holds Fred's copy;
    // Erik's is taken on its own, and waits for him.
    const std::vector<uint8_t> third = WriteJpeg(base / "dora-3.jpg", 6000, 5);
    CHECK(SetPicture(*dora.provider, base / "dora-3.jpg"));
    erik.events.Clear();
    CHECK(erik.Back());
    CHECK(erik.events.WaitFor([&](const UltraIMEvent& e) {
        return HasPicture(e, dora.id, true) && e.conversation.avatarPath != secondAtErik;
    }, &got, 60));
    const std::string thirdAtErik = got.conversation.avatarPath;
    CHECK(ReadBytes(thirdAtErik) == third);

    // The file lost at Erik's (a cache emptied): Dora writes, her message
    // says which picture she has, Erik asks, and the file is there again.
    std::error_code ec;
    CHECK(fs::remove(UltraCanvas::PathFromUtf8(thirdAtErik), ec));
    UltraIMSendOptions say;
    say.clientMessageId = "msg-after-loss";
    CHECK(dora.provider->SendText(erik.id, "can you still see me?", say));
    CHECK(erik.events.WaitFor([](const UltraIMEvent& e) { return IsReceived(e, "can you still see me?"); }, 60));
    bool back = false;
    for (int i = 0; i < 300 && !back; ++i) {
        back = ReadBytes(thirdAtErik) == third;
        if (!back) std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    CHECK(back);

    // A file from Dora: kept with Erik's data, as her picture is.
    const std::vector<uint8_t> fileBytes = WritePattern(base / "dora-file.png", 9000, 6);
    CHECK(PictureArrives(*dora.provider, *erik.provider, erik.events, erik.id,
                         UltraCanvas::PathToUtf8(base / "dora-file.png"), fileBytes, "for you"));

    // A phone number the relay would refuse (more than 24 characters after
    // the +) is refused here, and nothing of it is kept.
    {
        UltraIMAccountProfile wide = FetchProfile(*dora.provider);
        const std::string phoneBefore = wide.phoneNumber;
        wide.phoneNumber = "+49 151 2345 6789    0    1";
        UltraIMResult r;
        CHECK(WaitResult([&](UltraIMResultCallback cb) { dora.provider->UpdateAccountProfile(wide, cb); }, r));
        CHECK(!r && r.code == UltraIMResultCode::InvalidArgument);
        CHECK(FetchProfile(*dora.provider).phoneNumber == phoneBefore);
    }

    dora.provider->SignOut();
    erik.provider->SignOut();
    dora.provider->Shutdown();
    erik.provider->Shutdown();
    fred.provider->Shutdown();

    // As an older ChatCube left it: Dora's picture and her file at Erik's in
    // the cache's media folder. The next start moves the picture to the
    // pictures and the file to the data's media folder, records and all.
    {
        const fs::path erikDir = base / "erik" / "erik";
        const fs::path legacy = base / "erik-cache" / "erik" / "media";
        fs::create_directories(legacy, ec);
        Store store;
        std::string error;
        CHECK(store.Open(UltraCanvas::PathToUtf8(erikDir / "direct.sqlite3"), "erik", error));
        UltraIMMessage withFile;
        for (const UltraIMMessage& m : store.Messages(dora.id, "", 50)) {
            if (m.type == UltraIMMessageType::Image && !m.attachment.localPath.empty()) withFile = m;
        }
        const fs::path fileNow = UltraCanvas::PathFromUtf8(withFile.attachment.localPath);
        CHECK(fileNow.parent_path() == erikDir / "media");
        const fs::path pictureInCache = legacy / UltraCanvas::PathFromUtf8(thirdAtErik).filename();
        const fs::path fileInCache = legacy / fileNow.filename();
        fs::rename(UltraCanvas::PathFromUtf8(thirdAtErik), pictureInCache, ec);
        CHECK(!ec);
        fs::rename(fileNow, fileInCache, ec);
        CHECK(!ec);
        store.SetSetting("contact_picture/" + dora.id, UltraCanvas::PathToUtf8(pictureInCache));
        store.SetSetting("pictures_with_data", "0");
        UltraIMAttachment inCache = withFile.attachment;
        inCache.localPath = UltraCanvas::PathToUtf8(fileInCache);
        CHECK(store.UpdateAttachment(dora.id, withFile.clientMessageId, inCache));
        store.SetSetting("media_with_data", "0");
        store.Close();

        Events events;
        DirectProvider again("erik");
        UltraIMConfig erikConfig;
        erikConfig.dataDirectory = UltraCanvas::PathToUtf8(base / "erik");
        erikConfig.cacheDirectory = UltraCanvas::PathToUtf8(base / "erik-cache");
        CHECK(again.Initialize(erikConfig, events.Sink()));
        std::vector<UltraIMConversation> chats;
        again.FetchConversations([&](const UltraIMResult&, const std::vector<UltraIMConversation>& list) { chats = list; });
        std::string moved;
        for (const auto& c : chats) {
            if (c.conversationId == dora.id) moved = c.avatarPath;
        }
        CHECK(UltraCanvas::PathFromUtf8(moved).parent_path() == erikDir / "pictures");
        CHECK(ReadBytes(moved) == third);
        std::vector<UltraIMMessage> history;
        again.FetchMessages(dora.id, "", 50,
                            [&](const UltraIMResult&, const std::vector<UltraIMMessage>& list) { history = list; });
        std::string fileMoved;
        for (const UltraIMMessage& m : history) {
            if (m.clientMessageId == withFile.clientMessageId) fileMoved = m.attachment.localPath;
        }
        CHECK(UltraCanvas::PathFromUtf8(fileMoved) == erikDir / "media" / fileNow.filename());
        CHECK(ReadBytes(fileMoved) == fileBytes);
        CHECK(!fs::exists(legacy));
        again.Shutdown();
    }
    std::printf("  profile picture delivery: replaced, on a chat handed back, past a recipient the relay refuses, "
                "asked for again when lost, kept with the data (a file too)\n");
}

// When Hans was last online, as Gina is told it: not while he is online, from
// the relay once he is gone, nothing once he keeps it to himself - at once,
// not at her next start - and again after he shares it again. And what
// changed while Gina was away is told when she is back.
// (POSIX only, as the end-to-end test that calls it.)
void TestLastSeen(const std::string& relayUrl, const fs::path& base, const ProviderTimings& timings) {
    const auto nowMs = []() {
        return std::chrono::duration_cast<std::chrono::milliseconds>(
                   std::chrono::system_clock::now().time_since_epoch()).count();
    };
    Person gina, hans;
    CHECK(gina.Join("gina", relayUrl, base, timings));
    CHECK(hans.Join("hans", relayUrl, base, timings));
    UltraIMConversation chat;
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { gina.provider->AddContact(hans.id, cb); }, chat));
    const auto hansIs = [&](UltraIMPresence presence, bool withTime) {
        return [&, presence, withTime](const UltraIMEvent& e) {
            return e.type == UltraIMEventType::PresenceChange && e.contactId == hans.id && e.presence == presence &&
                   (e.lastSeenMs > 0) == withTime;
        };
    };
    // What a list fetched now says of him.
    const auto listed = [&]() {
        UltraIMConversation out;
        gina.provider->FetchConversations([&](const UltraIMResult&, const std::vector<UltraIMConversation>& all) {
            for (const auto& c : all) if (c.conversationId == hans.id) out = c;
        });
        return out;
    };
    const auto share = [&](bool shared) {
        UltraIMResult r;
        return WaitResult([&](UltraIMResultCallback cb) { hans.provider->SetLastSeenShared(shared, cb); }, r) && r;
    };
    for (int i = 0; i < 50 && listed().presence != UltraIMPresence::Online; ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    CHECK(listed().presence == UltraIMPresence::Online && listed().lastSeenMs == 0);
    UltraIMAccountProfile profile = FetchProfile(*hans.provider);
    CHECK(profile.lastSeenSupported && profile.lastSeenShared);

    // Gone: with the time.
    gina.events.Clear();
    hans.provider->SignOut();
    UltraIMEvent got;
    CHECK(gina.events.WaitFor(hansIs(UltraIMPresence::Offline, true), &got, 30));
    CHECK(std::abs(got.lastSeenMs - nowMs()) < 15000);
    CHECK(listed().presence == UltraIMPresence::Offline && listed().lastSeenMs == got.lastSeenMs);
    {
        int64_t atContacts = 0;
        gina.provider->FetchContacts([&](const UltraIMResult&, const std::vector<UltraIMContact>& all) {
            for (const auto& c : all) if (c.contactId == hans.id) atContacts = c.lastSeenMs;
        });
        CHECK(atContacts == got.lastSeenMs);
    }

    // Signed out, the switch cannot be set - and says so.
    UltraIMResult refused;
    CHECK(WaitResult([&](UltraIMResultCallback cb) { hans.provider->SetLastSeenShared(false, cb); }, refused));
    CHECK(!refused && refused.code == UltraIMResultCode::NotConnected);

    // Back, and kept to himself: gone again, Gina learns that he is, not since when.
    CHECK(hans.Back());
    CHECK(gina.events.WaitFor(hansIs(UltraIMPresence::Online, false)));
    CHECK(share(false));
    CHECK(!FetchProfile(*hans.provider).lastSeenShared);
    gina.events.Clear();
    hans.provider->SignOut();
    CHECK(gina.events.WaitFor(hansIs(UltraIMPresence::Offline, false)));
    CHECK(listed().presence == UltraIMPresence::Offline && listed().lastSeenMs == 0);

    // Shared again, he leaves while Gina is away: she is told when she is back.
    CHECK(hans.Back());
    CHECK(share(true));
    gina.provider->SignOut();
    hans.provider->SignOut();
    gina.events.Clear();
    CHECK(gina.Back());
    CHECK(gina.events.WaitFor(hansIs(UltraIMPresence::Offline, true)));
    CHECK(listed().lastSeenMs > 0);

    hans.provider->Shutdown();
    gina.provider->Shutdown();
    std::printf("  last online: told once gone, hidden and shown again, told after being away\n");
}
#endif

void TestEndToEnd() {
#if defined(_WIN32)
    std::printf("DirectProviderTests: end-to-end part skipped on Windows\n");
#else
    const fs::path base = TempDir("e2e");
    UltraNet_Initialize();
    Relay relay;
    if (!relay.Start(base)) {
        // CI sets the variable: there a skip would read as a pass.
        const bool required = !UltraCanvas::GetEnvUtf8("ULTRAIM_TEST_RELAY_REQUIRED").empty();
        std::printf("DirectProviderTests: %s end to end (%s)\n", required ? "FAIL" : "SKIP", relay.problem.c_str());
        CHECK(!required);
        return;
    }
    CHECK(UltraRtc_Initialize());
    TestRelayRedirect(relay.url);

    ProviderTimings fast;
    fast.relayFallbackMs = 4000;
    fast.linkTimeoutMs = 8000;

    Events aliceEvents, bobEvents;
    auto alice = std::make_unique<DirectProvider>("alice");
    auto bob = std::make_unique<DirectProvider>("bob");
    alice->SetTimings(fast);
    bob->SetTimings(fast);
    UltraIMConfig aliceConfig, bobConfig;
    aliceConfig.dataDirectory = UltraCanvas::PathToUtf8(base / "alice");
    bobConfig.dataDirectory = UltraCanvas::PathToUtf8(base / "bob");
    CHECK(alice->Initialize(aliceConfig, aliceEvents.Sink()));
    CHECK(bob->Initialize(bobConfig, bobEvents.Sink()));

    UltraIMCredentials aliceLogin;
    aliceLogin.loginType = UltraIMLoginType::KeyPair;
    aliceLogin.server = relay.url;
    aliceLogin.displayName = "Alice";
    UltraIMCredentials bobLogin = aliceLogin;
    bobLogin.displayName = "Bob";

    UltraIMResult r;
    // Without createAccount there is no identity to sign in with.
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice->SignIn(aliceLogin, cb); }, r));
    CHECK(!r && r.code == UltraIMResultCode::NotAuthenticated);
    aliceLogin.createAccount = bobLogin.createAccount = true;
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice->SignIn(aliceLogin, cb); }, r) && r);
    CHECK(WaitResult([&](UltraIMResultCallback cb) { bob->SignIn(bobLogin, cb); }, r) && r);
    const std::string aliceId = alice->GetLocalUserId();
    const std::string bobId = bob->GetLocalUserId();
    CHECK(aliceId.size() == 32 && bobId.size() == 32 && aliceId != bobId);

    // The relay keeps the Telegram application's keys for its users.
    {
        std::mutex mutex;
        std::condition_variable cv;
        bool done = false;
        UltraIMResult got;
        UltraIMCredentials keys;
        auto fetch = [&](const std::string& forProvider) {
            done = false;
            alice->FetchSharedCredentials(forProvider, [&](const UltraIMResult& r, const UltraIMCredentials& c) {
                std::lock_guard<std::mutex> lock(mutex);
                got = r;
                keys = c;
                done = true;
                cv.notify_all();
            });
            std::unique_lock<std::mutex> lock(mutex);
            return cv.wait_for(lock, std::chrono::seconds(10), [&]() { return done; });
        };
        CHECK(fetch("telegram"));
        CHECK(got && keys.apiId == "1017053" && keys.apiHash == "0123456789abcdef0123456789abcdef");
        CHECK(keys.loginType == UltraIMLoginType::PhoneOTP);
        CHECK(fetch("xmpp"));
        CHECK(!got && got.code == UltraIMResultCode::CapabilityMissing);
    }

    UltraIMConversation withBob, withAlice;
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { alice->AddContact(bobId, cb); }, withBob));
    // Bob is told through the relay (contact.added): Alice's chat is in his
    // list before she writes.
    CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::ConversationUpdate && e.conversationId == aliceId &&
               e.conversation.title == "Alice";
    }));
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { bob->AddContact(aliceId, cb); }, withAlice));
    CHECK(withBob.conversationId == bobId && withBob.title == "Bob");

    // Both online: the message goes peer to peer and comes back delivered.
    CHECK(aliceEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::PresenceChange && e.contactId == bobId &&
               e.presence == UltraIMPresence::Online;
    }) || bob->GetConnectionState() == UltraIMConnectionState::Connected);
    UltraIMSendOptions o1;
    o1.clientMessageId = "msg-p2p";
    CHECK(alice->SendText(bobId, "hello over the data channel", o1));
    CHECK(bobEvents.WaitFor([](const UltraIMEvent& e) { return IsReceived(e, "hello over the data channel"); }));
    CHECK(aliceEvents.WaitFor([](const UltraIMEvent& e) {
        return IsDelivered(e, "msg-p2p", UltraIMDeliveryStatus::Delivered);
    }));
    CHECK(alice->CountSentOverLink() >= 1);
    CHECK(alice->IsLinkOpen(bobId));
    std::printf("  P2P: %d copies over the link, %d over the relay\n", alice->CountSentOverLink(),
                alice->CountSentOverRelay());

    // A picture over the link: the message, then its parts, then the file.
    CHECK(UltraIM_HasCapability(alice->GetCapabilities(), UltraIMCapabilityFlags::ImageMessages));
    const std::vector<uint8_t> pictureBytes = WritePattern(base / "pic.png", 100000, 1);
    const std::string picture = UltraCanvas::PathToUtf8(base / "pic.png");
    CHECK(alice->SendImage(bobId, UltraCanvas::PathToUtf8(base / "missing.png"), "", UltraIMSendOptions()).code ==
          UltraIMResultCode::InvalidArgument);
    CHECK(PictureArrives(*alice, *bob, bobEvents, bobId, picture, pictureBytes, "look"));
    // Its parts were counted on the way: going out at Alice's, coming in at
    // Bob's, each ending at the whole file.
    const auto progressed = [](bool upload) {
        return [upload](const UltraIMEvent& e) {
            return e.type == UltraIMEventType::TransferProgress && e.isUpload == upload && e.totalBytes == 100000 &&
                   e.transferredBytes == 100000 && !e.message.clientMessageId.empty();
        };
    };
    CHECK(aliceEvents.WaitFor(progressed(true)));
    CHECK(bobEvents.WaitFor(progressed(false)));
    CHECK(bobEvents.Any([](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::TransferProgress && !e.isUpload && e.transferredBytes < e.totalBytes;
    }));
    std::printf("  picture: %d copies over the link, %d over the relay\n", alice->CountSentOverLink(),
                alice->CountSentOverRelay());

    // A message changed after it was sent, a reply to it and a voice note -
    // taken out again afterwards, so the history below is as it was.
    {
        UltraIMSendOptions first;
        first.clientMessageId = "msg-edit";
        CHECK(alice->SendText(bobId, "first words", first));
        CHECK(bobEvents.WaitFor([](const UltraIMEvent& e) { return IsReceived(e, "first words"); }));
        // Alice changes it: Bob's copy follows, marked edited.
        CHECK(UltraIM_HasCapability(alice->GetCapabilities(), UltraIMCapabilityFlags::EditMessage));
        CHECK(alice->EditMessage(bobId, "msg-edit", "changed words"));
        CHECK(bobEvents.WaitFor([](const UltraIMEvent& e) {
            return e.type == UltraIMEventType::MessageUpdate && e.message.clientMessageId == "msg-edit" &&
                   e.message.isEdited && e.message.text == "changed words";
        }));
        CHECK(bob->EditMessage(aliceId, "msg-edit", "not mine").code == UltraIMResultCode::PermissionDenied);
        CHECK(alice->EditMessage(bobId, "msg-edit", "").code == UltraIMResultCode::InvalidArgument);
        // Bob replies to it: Alice's copy quotes it, by Alice, in its new words.
        UltraIMSendOptions reply;
        reply.clientMessageId = "msg-reply";
        reply.replyToMessageId = "msg-edit";
        CHECK(bob->SendText(aliceId, "a reply", reply));
        UltraIMEvent got;
        CHECK(aliceEvents.WaitFor([](const UltraIMEvent& e) { return IsReceived(e, "a reply"); }, &got, 30));
        CHECK(got.message.replyTo.messageId == "msg-edit");
        CHECK(got.message.replyTo.textSnippet == "changed words");
        CHECK(got.message.replyTo.senderName == "Alice");
        // A voice note: kind audio, its length with it.
        CHECK(UltraIM_HasCapability(alice->GetCapabilities(), UltraIMCapabilityFlags::VoiceNotes));
        WritePattern(base / "voice.wav", 30000, 3);
        UltraIMSendOptions voice;
        voice.clientMessageId = "msg-voice";
        voice.durationSeconds = 4.25;
        CHECK(alice->SendVoiceNote(bobId, UltraCanvas::PathToUtf8(base / "voice.wav"), voice));
        CHECK(bobEvents.WaitFor([](const UltraIMEvent& e) {
            return e.type == UltraIMEventType::MessageReceive && e.message.clientMessageId == "msg-voice";
        }, &got, 60));
        CHECK(got.message.type == UltraIMMessageType::Audio);
        CHECK(got.message.attachment.durationSeconds > 4.2 && got.message.attachment.durationSeconds < 4.3);
        CHECK(bobEvents.WaitFor([](const UltraIMEvent& e) {
            return e.type == UltraIMEventType::MessageUpdate && e.message.clientMessageId == "msg-voice" &&
                   e.message.attachment.isDownloaded;
        }, nullptr, 120));
        for (const char* id : {"msg-edit", "msg-reply", "msg-voice"}) {
            CHECK(alice->DeleteMessage(bobId, id, UltraIMDeleteScope::ForMe));
            CHECK(bob->DeleteMessage(aliceId, id, UltraIMDeleteScope::ForMe));
        }
    }

    // Bob reads it: Alice sees the read receipt.
    CHECK(bob->MarkRead(aliceId, ""));
    CHECK(aliceEvents.WaitFor([](const UltraIMEvent& e) { return IsDelivered(e, "msg-p2p", UltraIMDeliveryStatus::Read); }));

    // Bob goes offline: the next message waits in the relay queue.
    bob->SignOut();
    const int relayedBefore = alice->CountSentOverRelay();
    UltraIMSendOptions o2;
    o2.clientMessageId = "msg-offline";
    CHECK(alice->SendText(bobId, "while you were away", o2));
    CHECK(aliceEvents.WaitFor([](const UltraIMEvent& e) { return IsDelivered(e, "msg-offline", UltraIMDeliveryStatus::Sent); }));
    CHECK(alice->CountSentOverRelay() > relayedBefore);
    // Back with the stored identity (no createAccount), Bob gets it.
    bobLogin.createAccount = false;
    bobLogin.server.clear();                // remembered
    CHECK(WaitResult([&](UltraIMResultCallback cb) { bob->SignIn(bobLogin, cb); }, r) && r);
    CHECK(bob->GetLocalUserId() == bobId);
    CHECK(bobEvents.WaitFor([](const UltraIMEvent& e) { return IsReceived(e, "while you were away"); }));
    CHECK(aliceEvents.WaitFor([](const UltraIMEvent& e) {
        return IsDelivered(e, "msg-offline", UltraIMDeliveryStatus::Delivered);
    }));

    // A file while Bob is away: its parts wait in the relay's queue too.
    bob->SignOut();
    const std::vector<uint8_t> notesBytes = WritePattern(base / "notes.pdf", 50000, 2);
    const std::string notes = UltraCanvas::PathToUtf8(base / "notes.pdf");
    UltraIMSendOptions oFile;
    oFile.clientMessageId = "msg-file-offline";
    CHECK(alice->SendFile(bobId, notes, oFile));
    CHECK(aliceEvents.WaitFor([](const UltraIMEvent& e) {
        return IsDelivered(e, "msg-file-offline", UltraIMDeliveryStatus::Sent);
    }, 60));
    CHECK(WaitResult([&](UltraIMResultCallback cb) { bob->SignIn(bobLogin, cb); }, r) && r);
    UltraIMEvent fileGot;
    CHECK(bobEvents.WaitFor([](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::MessageReceive && e.message.clientMessageId == "msg-file-offline";
    }, &fileGot, 60));
    CHECK(fileGot.message.type == UltraIMMessageType::File && fileGot.message.attachment.fileName == "notes.pdf");
    UltraIMAttachment fetched;
    CHECK(WaitAttachment([&](UltraIMAttachmentCallback cb) { bob->DownloadAttachment(aliceId, "msg-file-offline", cb); },
                         fetched, 120));
    CHECK(fetched.isDownloaded && ReadBytes(fetched.localPath) == notesBytes);

    // A group: through the relay, and only once at Bob's.
    UltraIMConversation group;
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { alice->CreateGroup("Team", {bobId}, cb); }, group));
    CHECK(group.isGroup && group.memberIds.size() == 2);
    UltraIMSendOptions o3;
    o3.clientMessageId = "msg-group";
    CHECK(alice->SendText(group.conversationId, "hello team", o3));
    CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) {
        return IsReceived(e, "hello team") && e.conversationId == group.conversationId;
    }));
    CHECK(!bob->CanCall(group.conversationId, false));
    // A picture to the group goes through the relay, a copy per member.
    CHECK(PictureArrives(*alice, *bob, bobEvents, group.conversationId, picture, pictureBytes, "for the team"));
    // A group of its own: the rest of the test goes on in "Team", with Bob in it.
    UltraIMConversation managed;
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { alice->CreateGroup("Managed", {bobId}, cb); }, managed));
    TestGroupManagement(*alice, aliceEvents, *bob, bobEvents, managed.conversationId, aliceId, bobId);
    TestPublicGroups(*alice, aliceEvents, *bob, bobEvents, aliceId, bobId);
    TestProfilePicture(*alice, aliceEvents, *bob, bobEvents, aliceId, bobId, relay.url, base, fast);
    TestProfilePictureDelivery(relay.url, base, fast);
    TestLastSeen(relay.url, base, fast);

    if (UltraRtc_GetCapabilities().audio && UltraRtc_GetCapabilities().video) {
        TestVideoCall(*alice, aliceEvents, *bob, bobEvents, bobId);
    } else {
        std::printf("  video call skipped: this build has no Opus or no VP8\n");
    }
    if (UltraRtc_GetCapabilities().audio) {
        TestCalls(*alice, aliceEvents, *bob, bobEvents, aliceId, bobId);
    } else {
        std::printf("  calls skipped: this build has no Opus\n");
    }

    // History is local: Bob's store holds what arrived, oldest first, the
    // files with their attachments.
    std::vector<UltraIMMessage> history;
    bob->FetchMessages(aliceId, "", 50, [&](const UltraIMResult&, const std::vector<UltraIMMessage>& m) { history = m; });
    CHECK(history.size() == 4);
    if (history.size() == 4) {
        CHECK(history[0].text == "hello over the data channel");
        CHECK(history[1].type == UltraIMMessageType::Image && history[1].attachment.isDownloaded);
        CHECK(history[3].type == UltraIMMessageType::File && history[3].attachment.fileName == "notes.pdf");
    }
    // And searched there: by words, by kind, across every conversation.
    CHECK(UltraIM_HasCapability(bob->GetCapabilities(), UltraIMCapabilityFlags::SearchMessages));
    {
        UltraIMResult result;
        UltraIMSearchPage found;
        const auto take = [&](const UltraIMResult& r, const UltraIMSearchPage& p) {
            result = r;
            found = p;
        };
        UltraIMMessageSearch search;
        search.conversationId = aliceId;
        search.text = "DATA channel";
        bob->SearchMessages(search, take);
        CHECK(result && found.messages.size() == 1 && found.nextCursor.empty());
        if (!found.messages.empty()) CHECK(found.messages[0].text == "hello over the data channel");
        search.text.clear();
        search.kind = UltraIMSearchKind::Files;
        bob->SearchMessages(search, take);
        CHECK(result && found.messages.size() == 1);
        if (!found.messages.empty()) CHECK(found.messages[0].attachment.fileName == "notes.pdf");
        search.kind = UltraIMSearchKind::AnyKind;
        search.conversationId.clear();
        search.text = "hello";
        bob->SearchMessages(search, take);         // the direct chat and the group
        CHECK(result && found.messages.size() == 2);
        search.conversationId = "nobody";
        bob->SearchMessages(search, take);
        CHECK(!result && result.code == UltraIMResultCode::NotFound && found.messages.empty());
    }

    // Deleting, by ChatCube's rules. For oneself: always. For everyone, by
    // the sender: a text until it was read, a file at any time, anything in
    // a group - and the other side lets go only of what those rules allow.
    CHECK(UltraIM_HasCapability(alice->GetCapabilities(), UltraIMCapabilityFlags::DeleteMessage));
    {
        // (The calls ended with Bob away.)
        if (bob->GetConnectionState() != UltraIMConnectionState::Connected)
            CHECK(WaitResult([&](UltraIMResultCallback cb) { bob->SignIn(bobLogin, cb); }, r) && r);
        const auto deleted = [](const std::string& conversation, const std::string& id) {
            return [conversation, id](const UltraIMEvent& e) {
                return e.type == UltraIMEventType::MessageDelete && e.conversationId == conversation &&
                       e.message.messageId == id;
            };
        };
        const auto ids = [](DirectProvider& p, const std::string& conversation) {
            std::string out;
            p.FetchMessages(conversation, "", 50, [&](const UltraIMResult&, const std::vector<UltraIMMessage>& m) {
                for (const auto& message : m) out += message.messageId + " ";
            });
            return out;
        };
        const auto has = [&](DirectProvider& p, const std::string& conversation, const std::string& id) {
            return ids(p, conversation).find(id + " ") != std::string::npos;
        };
        const std::string pictureId = history.size() == 4 ? history[1].messageId : std::string();
        const std::string bobsCopy = history.size() == 4 ? history[1].attachment.localPath : std::string();
        CHECK(!pictureId.empty() && fs::exists(UltraCanvas::PathFromUtf8(bobsCopy)));

        // A text Bob has read: Alice's to delete for herself only.
        UltraIMDeleteChoices choices = alice->GetDeleteChoices(bobId, "msg-p2p");
        CHECK(choices.forMe && !choices.forEveryone);
        CHECK(alice->DeleteMessage(bobId, "msg-p2p", UltraIMDeleteScope::ForEveryone).code ==
              UltraIMResultCode::PermissionDenied);
        CHECK(has(*alice, bobId, "msg-p2p"));
        CHECK(alice->DeleteMessage(bobId, "msg-p2p", UltraIMDeleteScope::ForMe));
        CHECK(aliceEvents.WaitFor(deleted(bobId, "msg-p2p")));
        CHECK(!has(*alice, bobId, "msg-p2p"));
        CHECK(!alice->GetDeleteChoices(bobId, "msg-p2p").forMe);       // gone: nothing to offer
        CHECK(alice->DeleteMessage(bobId, "msg-p2p", UltraIMDeleteScope::ForMe).code == UltraIMResultCode::NotFound);

        // What someone else sent is theirs to delete for everyone.
        choices = bob->GetDeleteChoices(aliceId, "msg-offline");
        CHECK(choices.forMe && !choices.forEveryone);
        CHECK(bob->DeleteMessage(aliceId, "msg-offline", UltraIMDeleteScope::ForEveryone).code ==
              UltraIMResultCode::PermissionDenied);

        // A text not read yet: gone from both.
        choices = alice->GetDeleteChoices(bobId, "msg-offline");
        CHECK(choices.forMe && choices.forEveryone);
        CHECK(alice->DeleteMessage(bobId, "msg-offline", UltraIMDeleteScope::ForEveryone));
        CHECK(aliceEvents.WaitFor(deleted(bobId, "msg-offline")));
        CHECK(bobEvents.WaitFor(deleted(aliceId, "msg-offline")));
        CHECK(!has(*alice, bobId, "msg-offline") && !has(*bob, aliceId, "msg-offline"));

        // A picture, read long ago: still the sender's to take back, and
        // Bob's copy of the file goes with it - Alice's own file does not.
        choices = alice->GetDeleteChoices(bobId, pictureId);
        CHECK(choices.forMe && choices.forEveryone);
        CHECK(alice->DeleteMessage(bobId, pictureId, UltraIMDeleteScope::ForEveryone));
        CHECK(bobEvents.WaitFor(deleted(aliceId, pictureId)));
        CHECK(!has(*bob, aliceId, pictureId) && !has(*alice, bobId, pictureId));
        CHECK(!fs::exists(UltraCanvas::PathFromUtf8(bobsCopy)));
        CHECK(fs::exists(UltraCanvas::PathFromUtf8(picture)));
        // Bob kept the text Alice deleted for herself alone, and the file.
        CHECK(has(*bob, aliceId, "msg-p2p") && has(*bob, aliceId, "msg-file-offline"));
        UltraIMConversation withAlice;
        bob->FetchConversations([&](const UltraIMResult&, const std::vector<UltraIMConversation>& list) {
            for (const auto& c : list) {
                if (c.conversationId == aliceId) withAlice = c;
            }
        });
        CHECK(withAlice.lastMessageSnippet == "[file] notes.pdf");      // the last message left

        // Read while the read receipt could not reach Alice (Bob is away):
        // to her it is unread, so she may ask - and Bob's side, which knows
        // better, keeps it. The rule holds where the reading happened.
        UltraIMSendOptions oRead;
        oRead.clientMessageId = "msg-read";
        CHECK(alice->SendText(bobId, "read me", oRead));
        CHECK(bobEvents.WaitFor([](const UltraIMEvent& e) { return IsReceived(e, "read me"); }));
        bob->SignOut();
        CHECK(bob->MarkRead(aliceId, ""));
        CHECK(alice->GetDeleteChoices(bobId, "msg-read").forEveryone);
        CHECK(alice->DeleteMessage(bobId, "msg-read", UltraIMDeleteScope::ForEveryone));
        UltraIMSendOptions oAfter;
        oAfter.clientMessageId = "msg-after";
        CHECK(alice->SendText(bobId, "after that", oAfter));
        CHECK(WaitResult([&](UltraIMResultCallback cb) { bob->SignIn(bobLogin, cb); }, r) && r);
        CHECK(bobEvents.WaitFor([](const UltraIMEvent& e) { return IsReceived(e, "after that"); }));
        CHECK(has(*bob, aliceId, "msg-read") && !has(*alice, bobId, "msg-read"));
        // Once Alice knows it was read, the menu says so too.
        CHECK(bob->MarkRead(aliceId, ""));
        CHECK(aliceEvents.WaitFor([](const UltraIMEvent& e) { return IsDelivered(e, "msg-after", UltraIMDeliveryStatus::Read); }));
        choices = alice->GetDeleteChoices(bobId, "msg-after");
        CHECK(choices.forMe && !choices.forEveryone);

        // In a group the sender may at any time.
        choices = alice->GetDeleteChoices(group.conversationId, "msg-group");
        CHECK(choices.forMe && choices.forEveryone);
        CHECK(!bob->GetDeleteChoices(group.conversationId, "msg-group").forEveryone);
        CHECK(bob->MarkRead(group.conversationId, ""));
        CHECK(alice->DeleteMessage(group.conversationId, "msg-group", UltraIMDeleteScope::ForEveryone));
        CHECK(bobEvents.WaitFor(deleted(group.conversationId, "msg-group")));
        CHECK(!has(*bob, group.conversationId, "msg-group") && !has(*alice, group.conversationId, "msg-group"));
    }

    // Bob deletes his chat with Alice: gone from his list and his store, the
    // contact kept; Alice's side is untouched.
    bobEvents.Clear();
    UltraIMResult deleted;
    CHECK(WaitResult([&](UltraIMResultCallback cb) { bob->LeaveConversation(aliceId, cb); }, deleted));
    CHECK(deleted.success);
    CHECK(bobEvents.Any([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::ConversationRemove && e.conversationId == aliceId;
    }));
    bob->FetchMessages(aliceId, "", 50, [&](const UltraIMResult&, const std::vector<UltraIMMessage>& m) { history = m; });
    CHECK(history.empty());
    std::vector<UltraIMContact> bobContacts;
    bob->FetchContacts([&](const UltraIMResult&, const std::vector<UltraIMContact>& c) { bobContacts = c; });
    bool stillContact = false;
    for (const auto& c : bobContacts) stillContact = stillContact || c.contactId == aliceId;
    CHECK(stillContact);
    alice->FetchMessages(bobId, "", 50, [&](const UltraIMResult&, const std::vector<UltraIMMessage>& m) { history = m; });
    CHECK(!history.empty());

    alice->Shutdown();
    bob->Shutdown();
    TestRecovery(relay.url, base);
    UltraRtc_Shutdown();
    relay.Stop();
    std::error_code ec;
    fs::remove_all(base, ec);
#endif
}

} // namespace

#if !defined(_WIN32)
// The code an authenticator that scanned `uri` shows `offsetSeconds` from now.
std::string CodeFor(const std::string& uri, int64_t offsetSeconds) {
    UltraCanvas::Otp::Parameters params;
    UltraCryptSecureBuffer secret;
    if (!UltraCanvas::Otp::ParseOtpAuthUri(uri, params, secret)) return std::string();
    const int64_t now = std::chrono::duration_cast<std::chrono::seconds>(
                            std::chrono::system_clock::now().time_since_epoch()).count();
    std::string code;
    UltraCanvas::Otp::GenerateTotp(secret, params, now + offsetSeconds, code);
    return code;
}

// Waits, when fewer than `seconds` are left in the current 30-second TOTP
// step, for the next one. A code made for the step before (CodeFor(uri, -30))
// is accepted only while the checking side is still in this step: the window
// is one step either way. SetSignInProtection derives a key from the password
// before it looks at the code, which takes seconds on a slow runner, so a
// boundary passing in between refused the code - and the wrong codes counted
// from then on paused every later check.
void WaitForRoomInTotpStep(int64_t seconds) {
    const int64_t now = std::chrono::duration_cast<std::chrono::seconds>(
                            std::chrono::system_clock::now().time_since_epoch()).count();
    const int64_t left = 30 - now % 30;
    if (left < seconds) std::this_thread::sleep_for(std::chrono::seconds(left + 1));
}

UltraIMAccountProfile ProfileOf(DirectProvider& provider) {
    UltraIMAccountProfile out;
    std::mutex mutex;
    std::condition_variable cv;
    bool done = false;
    provider.FetchAccountProfile([&](const UltraIMResult&, const UltraIMAccountProfile& p) {
        std::lock_guard<std::mutex> lock(mutex);
        out = p;
        done = true;
        cv.notify_all();
    });
    std::unique_lock<std::mutex> lock(mutex);
    cv.wait_for(lock, std::chrono::seconds(10), [&]() { return done; });
    return out;
}

// The profile and the ways of signing in, on the local network alone (no
// relay needed): each step through a restart of the provider, as a new
// start of ChatCube would.
void TestSignInProtection() {
    const fs::path base = TempDir("protection");
    ProviderTimings timings;
    timings.lanDiscoveryMs = 0;
    UltraIMConfig config;
    config.dataDirectory = UltraCanvas::PathToUtf8(base / "erin");
    auto start = [&](Events& events) {
        auto provider = std::make_unique<DirectProvider>("erin");
        provider->SetTimings(timings);
        provider->SetCallUseDevices(false);
        CHECK(provider->Initialize(config, events.Sink()));
        return provider;
    };
    using P = UltraIMSignInProtection;
    UltraIMResult r;
    std::string uri;
    // Codes are good once each: the one taken at the set-up and at the
    // sign-in are kept, to show them refused again (out of the window, too,
    // should the clock pass a step boundary meanwhile).
    std::string setupCode, signInCode;
    {
        Events events;
        auto erin = start(events);
        UltraIMCredentials create;
        create.loginType = UltraIMLoginType::KeyPair;
        create.createAccount = true;
        create.displayName = "Erin";
        create.email = "not an address";
        CHECK(WaitResult([&](UltraIMResultCallback cb) { erin->SignIn(create, cb); }, r) &&
              r.code == UltraIMResultCode::InvalidArgument);
        create.email = " erin@example.org ";
        create.phoneNumber = "+49 151 2345 6789";
        CHECK(WaitResult([&](UltraIMResultCallback cb) { erin->SignIn(create, cb); }, r) && r);
        UltraIMAccountProfile profile = ProfileOf(*erin);
        CHECK(profile.displayName == "Erin" && profile.email == "erin@example.org" &&
              profile.phoneNumber == "+49 151 2345 6789");
        CHECK(erin->GetSignInProtection() == P::DeviceKey);
        profile.phoneNumber = "0151 2345";              // no country code
        CHECK(WaitResult([&](UltraIMResultCallback cb) { erin->UpdateAccountProfile(profile, cb); }, r) &&
              r.code == UltraIMResultCode::InvalidArgument);
        profile.phoneNumber = "+44 20 7946 0000";
        profile.displayName = "Erin K.";
        CHECK(WaitResult([&](UltraIMResultCallback cb) { erin->UpdateAccountProfile(profile, cb); }, r) && r);

        // A password: too short, then one.
        UltraIMProtectionChange change;
        change.protection = P::Password;
        change.newPassword = "short";
        CHECK(WaitResult([&](UltraIMResultCallback cb) { erin->SetSignInProtection(change, cb); }, r) &&
              r.code == UltraIMResultCode::InvalidArgument);
        change.newPassword = "correct horse battery";
        CHECK(WaitResult([&](UltraIMResultCallback cb) { erin->SetSignInProtection(change, cb); }, r) && r);
        CHECK(erin->GetSignInProtection() == P::Password);

        // And an authenticator: proven with the current password and the
        // new authenticator's first code.
        CHECK(erin->StartAuthenticatorSetup(uri) && uri.rfind("otpauth://totp/ChatCube%3AErin", 0) == 0);
        change = UltraIMProtectionChange();
        change.protection = P::PasswordAndAuthenticatorCode;
        change.newCode = CodeFor(uri, -30);
        CHECK(WaitResult([&](UltraIMResultCallback cb) { erin->SetSignInProtection(change, cb); }, r) &&
              r.code == UltraIMResultCode::InvalidArgument);         // no current password
        change.currentPassword = "wrong horse";
        CHECK(WaitResult([&](UltraIMResultCallback cb) { erin->SetSignInProtection(change, cb); }, r) &&
              r.code == UltraIMResultCode::AuthFailed);
        change.currentPassword = "correct horse battery";
        change.newCode = "000000";
        CHECK(WaitResult([&](UltraIMResultCallback cb) { erin->SetSignInProtection(change, cb); }, r) && !r);
        // The step before, so that the sign-in code (this step) and the
        // change back (the next) each come after it - a spent step is
        // refused - all three within the window of one step either way.
        WaitForRoomInTotpStep(15);
        setupCode = CodeFor(uri, -30);
        change.newCode = setupCode;
        CHECK(WaitResult([&](UltraIMResultCallback cb) { erin->SetSignInProtection(change, cb); }, r) && r);
        CHECK(erin->GetSignInProtection() == P::PasswordAndAuthenticatorCode);
        erin->Shutdown();
    }
    {
        // The next start asks for the password, then for the code.
        Events events;
        auto erin = start(events);
        CHECK(erin->HasStoredSession());
        CHECK(erin->GetSignInProtection() == P::PasswordAndAuthenticatorCode);
        UltraIMCredentials stored;
        stored.loginType = UltraIMLoginType::KeyPair;
        CHECK(WaitResult([&](UltraIMResultCallback cb) { erin->SignIn(stored, cb); }, r) &&
              r.code == UltraIMResultCode::NeedsInput && erin->GetAuthStep() == UltraIMAuthStep::Password);
        stored.password = "wrong horse";
        CHECK(WaitResult([&](UltraIMResultCallback cb) { erin->SignIn(stored, cb); }, r) &&
              r.code == UltraIMResultCode::AuthFailed && erin->GetAuthStep() == UltraIMAuthStep::Password);
        CHECK(erin->GetConnectionState() != UltraIMConnectionState::Connected);
        stored.password = "correct horse battery";
        CHECK(WaitResult([&](UltraIMResultCallback cb) { erin->SignIn(stored, cb); }, r) &&
              r.code == UltraIMResultCode::NeedsInput && erin->GetAuthStep() == UltraIMAuthStep::Code);
        UltraIMCredentials code;
        code.loginType = UltraIMLoginType::KeyPair;
        code.otpCode = "123 456";
        CHECK(WaitResult([&](UltraIMResultCallback cb) { erin->SignIn(code, cb); }, r) &&
              r.code == UltraIMResultCode::AuthFailed && erin->GetAuthStep() == UltraIMAuthStep::Code);
        code.otpCode = setupCode;                       // used already
        CHECK(WaitResult([&](UltraIMResultCallback cb) { erin->SignIn(code, cb); }, r) &&
              r.code == UltraIMResultCode::AuthFailed);
        signInCode = CodeFor(uri, 0);
        code.otpCode = signInCode;
        CHECK(WaitResult([&](UltraIMResultCallback cb) { erin->SignIn(code, cb); }, r) && r);
        CHECK(erin->GetConnectionState() == UltraIMConnectionState::Connected);
        CHECK(erin->GetAuthStep() == UltraIMAuthStep::Idle);
        const UltraIMAccountProfile profile = ProfileOf(*erin);
        CHECK(profile.displayName == "Erin K." && profile.email == "erin@example.org" &&
              profile.phoneNumber == "+44 20 7946 0000");          // from the vault, behind the password

        // Back to the device key: proven with both.
        UltraIMProtectionChange change;
        change.protection = P::DeviceKey;
        change.currentPassword = "correct horse battery";
        change.currentCode = signInCode;                // spent
        CHECK(WaitResult([&](UltraIMResultCallback cb) { erin->SetSignInProtection(change, cb); }, r) &&
              r.code == UltraIMResultCode::AuthFailed);
        change.currentCode = CodeFor(uri, 30);
        CHECK(WaitResult([&](UltraIMResultCallback cb) { erin->SetSignInProtection(change, cb); }, r) && r);
        CHECK(erin->GetSignInProtection() == P::DeviceKey);
        erin->Shutdown();
    }
    {
        Events events;
        auto erin = start(events);
        CHECK(erin->GetSignInProtection() == P::DeviceKey);
        UltraIMCredentials stored;
        stored.loginType = UltraIMLoginType::KeyPair;
        CHECK(WaitResult([&](UltraIMResultCallback cb) { erin->SignIn(stored, cb); }, r) && r);
        CHECK(ProfileOf(*erin).email == "erin@example.org");
        erin->Shutdown();
    }
    std::error_code ec;
    fs::remove_all(base, ec);
}
#endif

int main() {
    TestEnvelope();
    TestStore();
    TestStoreSearch();
    TestEndToEnd();
#if !defined(_WIN32)
    UltraNet_Initialize();
    UltraNet_SetPluginDirectory(ULTRAIM_NET_PLUGIN_DIR);     // the mDNS plug-in of this build
    UltraRtc_Initialize();
    TestLocalNetwork();
    TestLocalNetworkDiscovery();
    TestSignInProtection();
    UltraRtc_Shutdown();
#endif
    std::printf("DirectProviderTests: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
