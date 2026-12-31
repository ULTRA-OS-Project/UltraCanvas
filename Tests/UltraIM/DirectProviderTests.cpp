// Tests/UltraIM/DirectProviderTests.cpp
// ChatCube Direct: the envelope, the store, and two providers end to end
// through a local relay (P2P, read receipts, offline queue, groups, calls),
// and two on the local network with no relay at all
// Version: 0.2.10 - a recovery by the phone number given up by the computer that asked (CancelRecovery)
// Version: 0.2.9 - TestPuzzle: UltraShield's puzzle, with the relay's own answers; every ID the tests make solves one
// Version: 0.2.8 - what an SMS costs (relay 1.19): no code for a phone number without a paid plan's pass, and the
//                  ID back by the link texted to its number - stopped by its owner's device, and handed over after
//                  the wait to a computer that was closed meanwhile
// Version: 0.2.7 - TestASocketClosedAtOnce: a relay that closes the socket in the moment it is connected
// Version: 0.2.6 - a message changed before it left, and a caption: the edit comes after its message
// Version: 0.2.5 - TestCodeNotSent: an e-mail and an SMS the relay could not send are in the profile, told by an
//                  event, and an error when asked for again
// Version: 0.2.4 - TestRelayOutOfReach: started with no relay to reach, the chats are there, the local network
//                  stays through every try again, and what was written goes once the relay is back
// Version: 0.2.3 - TestCallOtherDevices: one account on two ChatCubes - the other stops ringing
// Version: 0.2.2 - TestVideoCallWithoutVideo: a video call to a ChatCube without video goes on as a voice call
// Version: 0.2.1 - TestScreenShare: a voice call carries a shared screen, sharper than a camera, and stops
// Version: 0.2.0 - people accept each other first (contact requests); what the suites share is
//                  DirectTestSupport.h; what someone who means harm can do is DirectSecurityTests.cpp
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
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework

#include "DirectTestSupport.h"
#include "DirectPuzzle.h"
#include <set>

namespace {

// ============================================================================
// UNITS
// ============================================================================

// UltraShield's puzzle (DirectPuzzle.h): the work a relay asks before it makes
// an ID. The same answers as the relay's own solver finds
// (Server/ChatCubeRelay/chatcube_relay/shield.py, solve) for the same puzzle -
// the two were written apart - and how fast this computer does it.
void TestPuzzle() {
    const std::string challenge = "UltraShield test challenge.v1";
    CHECK(PuzzleZeroBits({0x00, 0x00, 0x1f}) == 19 && PuzzleZeroBits({0x80}) == 0);
    CHECK(PuzzleZeroBits({0x00, 0x00, 0x00, 0x00}) == 32 && PuzzleZeroBits({}) == 0);
    std::string nonce;
    CHECK(SolvePuzzle(challenge, 8, nullptr, nonce) && nonce == "229");
    CHECK(SolvePuzzle(challenge, 16, nullptr, nonce) && nonce == "34848");
    CHECK(PuzzleSolved(challenge, 16, "34848") && PuzzleSolved(challenge, 8, "34848"));
    CHECK(!PuzzleSolved(challenge, 16, "34847") && !PuzzleSolved(challenge + "x", 16, "34848"));
    // What is no number is no solution, whatever it hashes to.
    for (const char* wrong : {"", "34848 ", "+34848", "0x8820", "123456789012345678901"}) CHECK(!PuzzleSolved(challenge, 0, wrong));
    CHECK(PuzzleSolved(challenge, 0, "0"));
    // From where it is told to start; and it stops when asked.
    CHECK(SolvePuzzle(challenge, 8, nullptr, nonce, 230) && nonce != "229" && PuzzleSolved(challenge, 8, nonce));
    int asked = 0;
    CHECK(!SolvePuzzle(challenge, 30, [&]() { return ++asked > 3; }, nonce) && nonce.empty() && asked == 4);
    // No relay gets more work than an ID is worth.
    CHECK(!SolvePuzzle(challenge, kPuzzleMostBits + 1, nullptr, nonce) && !SolvePuzzle(challenge, -1, nullptr, nonce));
    // A relay's starting puzzle (20 bits, a million tries on average).
    const auto began = std::chrono::steady_clock::now();
    CHECK(SolvePuzzle(challenge, 20, nullptr, nonce) && nonce == "1129200");
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
    std::printf("  a puzzle of 20 bits: %.2f s here (%.1f million tries a second)\n", seconds,
                seconds > 0 ? 1.1292 / seconds : 0.0);
}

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
    // A signal is signed over who sends it and to whom - the devices too.
    const std::string sig = Sign(alice, SignalMessage(alice.userId, "a1", bob.userId, "b1", "s", "offer", "x"));
    CHECK(Verify(alice.signPublic, SignalMessage(alice.userId, "a1", bob.userId, "b1", "s", "offer", "x"), sig));
    CHECK(!Verify(alice.signPublic, SignalMessage(alice.userId, "a1", bob.userId, "b1", "s", "answer", "x"), sig));
    CHECK(!Verify(alice.signPublic, SignalMessage(alice.userId, "a2", bob.userId, "b1", "s", "offer", "x"), sig));
    CHECK(!Verify(alice.signPublic, SignalMessage(alice.userId, "a1", bob.userId, "b2", "s", "offer", "x"), sig));
    CHECK(!Verify(alice.signPublic, SignalMessage(alice.userId, "a1", eve.userId, "b1", "s", "offer", "x"), sig));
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
        const std::string sender = "someone";
        store.AddPart(sender, "file-b4", 0, {1, 2, 3}, 1);
        CHECK(!store.IsDeleted(Store::DeletedFileKey(sender, "file-b4")));
        CHECK(store.RemoveMessage("bob", "b4", removed) && removed.attachment.fileName == "ferry.mp4");
        CHECK(store.Outbox().size() == 2);                          // another file's part, another message
        CHECK(store.CountParts(sender, "file-b4") == 0);
        CHECK(store.IsDeleted(Store::DeletedFileKey(sender, "file-b4")));
        CHECK(!store.IsDeleted(Store::DeletedFileKey(sender, "file-b5")));
        CHECK(!store.IsDeleted(Store::DeletedFileKey("bob", "file-b4")));       // the same id from someone else
        CHECK(store.IsDeleted(Store::DeletedMessageKey("bob", sender, "b4")));  // it does not come back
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
        // (Nor a place for each message: schema 9.)
        CHECK(UltraDb_Exec("store-search-raw", "DROP INDEX messages_by_place"));
        CHECK(UltraDb_Exec("store-search-raw", "DROP INDEX messages_by_place_all"));
        CHECK(UltraDb_Exec("store-search-raw", "ALTER TABLE messages DROP COLUMN ord"));
        CHECK(UltraDb_Exec("store-search-raw", "DROP TABLE deleted"));
        CHECK(UltraDb_Exec("store-search-raw", "ALTER TABLE messages DROP COLUMN edited"));
        for (const char* column : {"messages DROP COLUMN edited_ms", "messages DROP COLUMN file_hash",
                                   "contacts DROP COLUMN state", "contacts DROP COLUMN they_accepted",
                                   "contacts DROP COLUMN verified_ms",
                                   "conversations DROP COLUMN request"})
            CHECK(UltraDb_Exec("store-search-raw", std::string("ALTER TABLE ") + column));
        for (const char* table : {"rosters", "prekeys", "peers", "sessions", "message_keys", "cloud_files"})
            CHECK(UltraDb_Exec("store-search-raw", std::string("DROP TABLE ") + table));
        for (const char* column : {"sent_ms", "list_seq", "list_upto"})
            CHECK(UltraDb_Exec("store-search-raw", std::string("ALTER TABLE outbox DROP COLUMN ") + column));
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
#if !defined(_WIN32)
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

// Stands where the relay does and takes WebSockets: the first `early` of them
// it closes as soon as they are there, as a relay does that is being
// restarted, the ones after that it greets and keeps. Its log says of each it
// closed: "released <n>" when the client let go of it as well, "held <n>" when
// it did not.
struct HastyRelay {
    pid_t pid = -1;
    std::string url;
    fs::path log;

    bool Start(const fs::path& base, int early) {
        log = base / "hasty.log";
        const std::string script =
            "import base64, hashlib, socket, sys, threading\n"
            "lock, count = threading.Lock(), [0]\n"
            "def say(text):\n"
            "    with lock, open(sys.argv[1], 'a') as f: f.write(text + '\\n')\n"
            "def serve(c):\n"
            "    data = b''\n"
            "    while b'\\r\\n\\r\\n' not in data:\n"
            "        part = c.recv(4096)\n"
            "        if not part: return c.close()\n"
            "        data += part\n"
            "    head = dict(l.split(': ', 1) for l in data.decode().split('\\r\\n')[1:] if ': ' in l)\n"
            "    key = {k.lower(): v for k, v in head.items()}['sec-websocket-key']\n"
            "    accept = base64.b64encode(hashlib.sha1((key + '258EAFA5-E914-47DA-95CA-C5AB0DC85B11').encode()).digest())\n"
            "    with lock:\n"
            "        count[0] += 1\n"
            "        n = count[0]\n"
            "    c.sendall(b'HTTP/1.1 101 Switching Protocols\\r\\nUpgrade: websocket\\r\\nConnection: Upgrade\\r\\n'\n"
            "              b'Sec-WebSocket-Accept: ' + accept + b'\\r\\n\\r\\n')\n"
            "    early = n <= int(sys.argv[2])\n"
            "    if early:\n"
            "        c.sendall(b'\\x88\\x02\\x03\\xe9')\n"
            "        c.settimeout(6)\n"
            "    else:\n"
            "        text = b'{\"type\":\"hello\"}'\n"
            "        c.sendall(bytes([0x81, len(text)]) + text)\n"
            "    try:\n"
            "        while c.recv(4096): pass\n"
            "        if early: say('released %d' % n)\n"
            "    except socket.timeout: say('held %d' % n)\n"
            "    except OSError: say('released %d' % n)\n"
            "s = socket.create_server(('127.0.0.1', 0))\n"
            "say('port %d' % s.getsockname()[1])\n"
            "while True: threading.Thread(target=serve, args=(s.accept()[0],), daemon=True).start()\n";
        pid = fork();
        if (pid == 0) {
            execlp("python3", "python3", "-c", script.c_str(), UltraCanvas::PathToUtf8(log).c_str(),
                   std::to_string(early).c_str(), static_cast<char*>(nullptr));
            _exit(127);
        }
        // The port the system gave it: no other test running beside this one has it.
        if (WaitUntil([&]() {
                std::ifstream in(log);
                std::string word, port;
                if (!(in >> word >> port) || word != "port" || in.eof()) return false;
                url = "http://127.0.0.1:" + port;
                return true;
            }))
            return true;
        Stop();
        return false;
    }
    bool Says(const std::string& line) const {
        std::ifstream in(log);
        for (std::string l; std::getline(in, l);) {
            if (l == line) return true;
        }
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

// A relay that closes the socket in the moment it is there: the client hears
// of it, lets go of it, and connects again, until it is connected and hears
// what the relay says. It waited on the closed socket for good: "Connected",
// and nothing came in.
void TestASocketClosedAtOnce() {
    const fs::path base = TempDir("socket");
    HastyRelay hasty;
    if (!hasty.Start(base, 2)) {
        const bool required = !UltraCanvas::GetEnvUtf8("ULTRAIM_TEST_RELAY_REQUIRED").empty();
        std::printf("DirectProviderTests: %s a socket closed at once (no python3 to run)\n", required ? "FAIL" : "SKIP");
        CHECK(!required);
        return;
    }
    RelayClient client;
    client.SetBaseUrl(hasty.url);
    client.SetToken("token");
    std::atomic<int> opened{0}, closed{0}, heard{0};
    client.onSocketOpen = [&]() { ++opened; };
    client.onSocketClose = [&]() { ++closed; };
    client.onFrame = [&](const UltraCanvas::JSONValue& frame) { heard += frame["type"].GetString() == "hello" ? 1 : 0; };
    // The close is read before the client goes on.
    client.afterConnect = []() { std::this_thread::sleep_for(std::chrono::milliseconds(300)); };
    client.StartSocket();
    CHECK(WaitUntil([&]() { return closed >= 1; }, 10));
    CHECK(WaitUntil([&]() { return heard == 1 && opened == 3; }, 20));
    CHECK(closed == 2 && client.IsSocketOpen());
    CHECK(hasty.Says("released 1") && hasty.Says("released 2"));
    client.Stop();
    CHECK(!client.IsSocketOpen());
    hasty.Stop();
    std::error_code ec;
    fs::remove_all(base, ec);
}
#endif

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

// A video call to a ChatCube that cannot show video (no VP8 codec there):
// answered as a voice call - both told so, no video track on either side -
// and the voice gets through, rather than the call failing.
void TestVideoCallWithoutVideo(DirectProvider& alice, Events& aliceEvents, DirectProvider& bob, Events& bobEvents,
                               const std::string& bobId) {
    bob.SetCallVideoCapable(false);
    std::string callId;
    CHECK(alice.StartCall(bobId, true, callId));
    CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::CallReceive && e.callId == callId && e.isVideo;
    }));
    CHECK(bob.AcceptCall(callId, true));
    CHECK(aliceEvents.WaitFor([&](const UltraIMEvent& e) { return IsCallState(e, callId, UltraIMCallState::Active); }));
    CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) { return IsCallState(e, callId, UltraIMCallState::Active); }));
    // Both now hold a voice call: the states say so, and there is no video track.
    CHECK(aliceEvents.Any([&](const UltraIMEvent& e) {
        return IsCallState(e, callId, UltraIMCallState::Connecting) && !e.isVideo;
    }));
    CHECK(bobEvents.Any([&](const UltraIMEvent& e) {
        return IsCallState(e, callId, UltraIMCallState::Connecting) && !e.isVideo;
    }));
    CHECK(alice.GetCallVideoTrack(callId) == UltraRtcInvalidHandle);
    CHECK(bob.GetCallVideoTrack(callId) == UltraRtcInvalidHandle);
    CHECK(alice.GetCallAudioTrack(callId) != UltraRtcInvalidHandle && UltraRtc_IsTrackOpen(alice.GetCallAudioTrack(callId)));
    CHECK(!bob.CanShareScreen(callId));
    CHECK(alice.EndCall(callId));
    CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) { return IsCallState(e, callId, UltraIMCallState::Ended); }));
    bob.SetCallVideoCapable(true);
    std::printf("  video call to a ChatCube without video: went on as a voice call\n");
}

// Two call managers wired to each other, the offer and the answer held back
// so the network candidates overtake them (as when the local network and the
// relay carry a call's signals at once): the candidates are kept until the
// description is there, and the call connects.
void TestCallCandidatesFirst() {
    using UltraIMDirect::CallManager;
    struct Side {
        CallManager calls;
        std::mutex mutex;
        std::condition_variable changed;
        std::vector<UltraIMEvent> events;
        bool Wait(const std::function<bool(const UltraIMEvent&)>& match, int ms = 15000) {
            std::unique_lock<std::mutex> lock(mutex);
            return changed.wait_for(lock, std::chrono::milliseconds(ms), [&]() {
                for (const UltraIMEvent& e : events)
                    if (match(e)) return true;
                return false;
            });
        }
    };
    auto a = std::make_shared<Side>();
    auto b = std::make_shared<Side>();
    std::atomic<int> inFlight{0};
    std::atomic<int> early{0};
    auto wire = [&inFlight, &early](const std::string& fromId, std::weak_ptr<Side> to) {
        return [fromId, to, &inFlight, &early](const std::string&, const std::string& kind, const std::string& session,
                                               const std::string& data) {
            const bool description = kind == "offer" || kind == "answer";
            if (kind == "ice") ++early;
            ++inFlight;
            std::thread([=, &inFlight]() {
                std::this_thread::sleep_for(std::chrono::milliseconds(description ? 600 : 5));
                if (auto side = to.lock()) side->calls.HandleSignal(fromId, kind, session, data);
                --inFlight;
            }).detach();
            return true;
        };
    };
    for (auto* side : {a.get(), b.get()}) {
        side->calls.SetUseDevices(false);
        side->calls.emit = [side](const UltraIMEvent& e) {
            std::lock_guard<std::mutex> lock(side->mutex);
            side->events.push_back(e);
            side->changed.notify_all();
        };
    }
    a->calls.SetLocalUserId("caller");
    b->calls.SetLocalUserId("callee");
    a->calls.sendSignal = wire("caller", b);
    b->calls.sendSignal = wire("callee", a);

    std::string callId;
    CHECK(a->calls.Start("callee", false, callId));
    CHECK(b->Wait([&](const UltraIMEvent& e) { return e.type == UltraIMEventType::CallReceive && e.callId == callId; }));
    CHECK(b->calls.Accept(callId, false));
    const bool aActive = a->Wait([&](const UltraIMEvent& e) { return IsCallState(e, callId, UltraIMCallState::Active); });
    const bool bActive = b->Wait([&](const UltraIMEvent& e) { return IsCallState(e, callId, UltraIMCallState::Active); });
    std::printf("  candidates before the offer and answer: %d candidates sent, caller %s, callee %s\n", early.load(),
                aActive ? "connected" : "not connected", bActive ? "connected" : "not connected");
    CHECK(early.load() > 0 && aActive && bActive);
    CHECK(a->calls.End(callId));
    CHECK(b->Wait([&](const UltraIMEvent& e) { return IsCallState(e, callId, UltraIMCallState::Ended); }));
    for (int i = 0; i < 200 && inFlight.load() > 0; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(10));
}

// One account on two ChatCubes, both rung: one answers, the other stops
// ringing ("answered elsewhere", not missed); then one declines, the other
// stops too ("declined elsewhere"). The calls connect between the caller and
// the one that answered.
void TestCallOtherDevices() {
    using UltraIMDirect::CallManager;
    struct Side {
        CallManager calls;
        std::mutex mutex;
        std::condition_variable changed;
        std::vector<UltraIMEvent> events;
        bool Wait(const std::function<bool(const UltraIMEvent&)>& match, int ms = 15000) {
            std::unique_lock<std::mutex> lock(mutex);
            return changed.wait_for(lock, std::chrono::milliseconds(ms), [&]() {
                for (const UltraIMEvent& e : events)
                    if (match(e)) return true;
                return false;
            });
        }
    };
    auto caller = std::make_shared<Side>();
    auto phone = std::make_shared<Side>();
    auto laptop = std::make_shared<Side>();
    std::atomic<int> inFlight{0};
    // Like the relay: to the callee, every one of its ChatCubes; to the caller,
    // the one; and only the kinds a relay forwards (SIGNAL_KINDS in
    // Server/ChatCubeRelay/chatcube_relay/app.py) - a new kind is dropped there.
    static const std::set<std::string> relayKinds = {"offer", "answer", "ice", "hangup", "call-invite",
                                                     "call-accept", "call-reject", "call-update"};
    auto deliver = [&inFlight](const std::string& fromId, std::vector<std::weak_ptr<Side>> to) {
        return [fromId, to, &inFlight](const std::string&, const std::string& kind, const std::string& session,
                                       const std::string& data) {
            if (!relayKinds.count(kind)) return false;
            for (const auto& target : to) {
                ++inFlight;
                std::thread([=, &inFlight]() {
                    if (auto side = target.lock()) side->calls.HandleSignal(fromId, kind, session, data);
                    --inFlight;
                }).detach();
            }
            return true;
        };
    };
    for (auto* side : {caller.get(), phone.get(), laptop.get()}) {
        side->calls.SetUseDevices(false);
        side->calls.emit = [side](const UltraIMEvent& e) {
            std::lock_guard<std::mutex> lock(side->mutex);
            side->events.push_back(e);
            side->changed.notify_all();
        };
    }
    caller->calls.SetLocalUserId("caller");
    phone->calls.SetLocalUserId("callee");
    laptop->calls.SetLocalUserId("callee");
    caller->calls.sendSignal = deliver("caller", {phone, laptop});
    phone->calls.sendSignal = deliver("callee", {caller});
    laptop->calls.sendSignal = deliver("callee", {caller});
    auto rung = [](Side& side, const std::string& id) {
        return side.Wait([&](const UltraIMEvent& e) { return e.type == UltraIMEventType::CallReceive && e.callId == id; });
    };
    auto ended = [](Side& side, const std::string& id, const std::string& why) {
        return side.Wait([&](const UltraIMEvent& e) {
            return IsCallState(e, id, UltraIMCallState::Ended) && e.errorText == why;
        });
    };

    std::string first;
    CHECK(caller->calls.Start("callee", false, first));
    CHECK(rung(*phone, first) && rung(*laptop, first));
    CHECK(phone->calls.Accept(first, false));
    CHECK(ended(*laptop, first, "answered elsewhere"));
    CHECK(caller->Wait([&](const UltraIMEvent& e) { return IsCallState(e, first, UltraIMCallState::Active); }));
    CHECK(phone->Wait([&](const UltraIMEvent& e) { return IsCallState(e, first, UltraIMCallState::Active); }));
    CHECK(!laptop->Wait([&](const UltraIMEvent& e) { return IsCallState(e, first, UltraIMCallState::Ended) && e.errorText == "missed"; }, 200));
    CHECK(caller->calls.End(first));
    CHECK(phone->Wait([&](const UltraIMEvent& e) { return IsCallState(e, first, UltraIMCallState::Ended); }));

    std::string second;
    CHECK(caller->calls.Start("callee", false, second));
    CHECK(rung(*phone, second) && rung(*laptop, second));
    CHECK(laptop->calls.End(second));       // declined
    CHECK(ended(*phone, second, "declined elsewhere"));
    CHECK(ended(*caller, second, "declined"));
    std::printf("  one account on two ChatCubes: the other stops ringing when one answers or declines\n");
    for (int i = 0; i < 200 && inFlight.load() > 0; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(10));
}

// What a shared area is sent as: never larger than 1080p, its proportions
// kept, a small one as it is.
void TestScreenVideoConfig() {
    const UltraRtcVideoConfig uhd = UltraIMDirect::CallManager::ScreenVideoConfig(3840, 2160);
    CHECK(uhd.width == 1920 && uhd.height == 1080 && uhd.fps == 10 && uhd.bitrateKbps == 2500);
    const UltraRtcVideoConfig tall = UltraIMDirect::CallManager::ScreenVideoConfig(1000, 3000);
    CHECK(tall.height == 1080 && tall.width == 360);
    const UltraRtcVideoConfig small = UltraIMDirect::CallManager::ScreenVideoConfig(801, 600);
    CHECK(small.width == 800 && small.height == 600 && small.bitrateKbps >= 400 && small.bitrateKbps < 2500);
    const UltraRtcVideoConfig tiny = UltraIMDirect::CallManager::ScreenVideoConfig(3, 3);
    CHECK(tiny.width == 16 && tiny.height == 16);
}

// A voice call, both ChatCubes able to show a screen: Alice shares an area
// of 1280 x 720, Bob is told it is a screen and gets its pictures at that
// size (not the camera's), then Alice stops and Bob is told that too.
void TestScreenShare(DirectProvider& alice, Events& aliceEvents, DirectProvider& bob, Events& bobEvents,
                     const std::string& bobId) {
    alice.SetCallUseDevices(false);
    bob.SetCallUseDevices(false);
    std::string callId;
    CHECK(alice.StartCall(bobId, false, callId));
    CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::CallReceive && e.callId == callId && !e.isVideo;
    }));
    std::mutex mutex;
    int bobSaw = 0, bobWidth = 0, bobHeight = 0;
    uint8_t bobCentre[3] = {0, 0, 0};
    CHECK(bob.SetCallVideoSinks(callId, [&](const uint8_t* rgba, int width, int height) {
        std::lock_guard<std::mutex> lock(mutex);
        ++bobSaw;
        bobWidth = width;
        bobHeight = height;
        const size_t at = (static_cast<size_t>(height / 2) * static_cast<size_t>(width) + static_cast<size_t>(width / 2)) * 4;
        bobCentre[0] = rgba[at];
        bobCentre[1] = rgba[at + 1];
        bobCentre[2] = rgba[at + 2];
    }, nullptr));
    CHECK(!alice.SendCallScreenFrame(callId, nullptr, 0, 0));
    CHECK(bob.AcceptCall(callId, false));
    CHECK(aliceEvents.WaitFor([&](const UltraIMEvent& e) { return IsCallState(e, callId, UltraIMCallState::Active); }));
    CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) { return IsCallState(e, callId, UltraIMCallState::Active); }));
    CHECK(alice.CanShareScreen(callId));
    CHECK(bob.CanShareScreen(callId));
    CHECK(!alice.CanShareScreen("call:nonsense"));
    // A voice call has its video track for the screen, with nothing on it yet.
    const UltraRtcHandle aliceVideo = alice.GetCallVideoTrack(callId);
    CHECK(aliceVideo != UltraRtcInvalidHandle);
    CHECK(alice.SendCallScreenFrame(callId, nullptr, 2, 2).code == UltraIMResultCode::InvalidArgument);

    UltraRtcVideoFrame screen;
    screen.width = 1280;
    screen.height = 720;
    screen.rgba.resize(1280 * 720 * 4);
    for (size_t i = 0; i < screen.rgba.size(); i += 4) {
        screen.rgba[i] = 230;
        screen.rgba[i + 1] = 120;
        screen.rgba[i + 2] = 30;
        screen.rgba[i + 3] = 255;
    }
    CHECK(alice.SendCallScreenFrame(callId, screen.rgba.data(), 1280, 720).code == UltraIMResultCode::InvalidState);
    CHECK(alice.SetCallScreenShare(callId, true, 1, 1).code == UltraIMResultCode::InvalidArgument);
    CHECK(alice.SetCallScreenShare(callId, true, 1280, 720));
    CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::CallMediaChange && e.callId == callId && e.isVideo && e.isScreenShare;
    }));
    for (int i = 0; i < 50 && !UltraRtc_IsTrackOpen(aliceVideo); ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    for (int i = 0; i < 20; ++i) {
        CHECK(alice.SendCallScreenFrame(callId, screen.rgba.data(), 1280, 720));
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(400));
    {
        std::lock_guard<std::mutex> lock(mutex);
        std::printf("  screen share: Bob saw %d pictures, %dx%d, centre %d,%d,%d\n", bobSaw, bobWidth, bobHeight,
                    bobCentre[0], bobCentre[1], bobCentre[2]);
        CHECK(bobSaw >= 8);
        CHECK(bobWidth == 1280 && bobHeight == 720);
        CHECK(bobCentre[0] > 200 && bobCentre[1] > 90 && bobCentre[1] < 150 && bobCentre[2] < 70);
    }

    // Stopped: Bob is told there is no picture any more, and none follow.
    CHECK(alice.SetCallScreenShare(callId, false, 0, 0));
    CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::CallMediaChange && e.callId == callId && !e.isVideo && !e.isScreenShare;
    }));
    CHECK(alice.SendCallScreenFrame(callId, screen.rgba.data(), 1280, 720).code == UltraIMResultCode::InvalidState);
    CHECK(alice.SetCallScreenShare(callId, false, 0, 0));        // already off: nothing to do

    CHECK(bob.SetCallVideoSinks(callId, nullptr, nullptr));
    CHECK(alice.EndCall(callId));
    CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) { return IsCallState(e, callId, UltraIMCallState::Ended); }));
    CHECK(!alice.CanShareScreen(callId));
}
#endif

// ============================================================================
// THE LOCAL NETWORK, NO RELAY
// ============================================================================
#if !defined(_WIN32)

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
               e.conversation.title == "Carol" && e.conversation.isRequest;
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

// The link in the `count`th SMS the relay texted to `to` (digits with "+"),
// "" when none came in time.
std::string OutboxTextLink(const fs::path& outbox, const std::string& to, int count, int seconds = 10) {
    for (int waited = 0; waited < seconds * 10; ++waited) {
        std::ifstream in(outbox);
        std::string line;
        int found = 0;
        while (std::getline(in, line)) {
            if (in.eof()) break;        // (a line still being written)
            if (line.find("\"channel\": \"phone\"") == std::string::npos) continue;
            if (line.find("\"to\": \"" + to + "\"") == std::string::npos) continue;
            const size_t start = line.find("http");
            if (start == std::string::npos || ++found < count) continue;
            size_t end = start;
            while (end < line.size() && line[end] != '\\' && line[end] != '"' && line[end] != ' ') ++end;
            return line.substr(start, end - start);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    return std::string();
}

int ApproveRecovery(const std::string& relayUrl, const std::string& link) {
    return SendLinkForm(relayUrl + "/recover", link);
}

// The address's link and the phone's code when the relay cannot send them: the
// sign-in tells it by an event, the profile has it, asking again fails - and
// once they go out again, none of that is left. A folder where the relay's outbox file should
// be is what it cannot write to: so before TestRecovery fills that file.
void TestCodeNotSent(const std::string& relayUrl, const fs::path& base) {
    const fs::path outbox = base / "outbox.jsonl";
    std::error_code ec;
    CHECK(!fs::exists(outbox) && fs::create_directory(outbox, ec));
    Events events;
    DirectProvider nora("nora");
    UltraIMConfig config;
    config.dataDirectory = UltraCanvas::PathToUtf8(base / "nora");
    CHECK(nora.Initialize(config, events.Sink()));
    UltraIMCredentials create;
    create.loginType = UltraIMLoginType::KeyPair;
    create.server = relayUrl;
    create.createAccount = true;
    create.displayName = "Nora";
    create.email = "nora@example.org";
    create.phoneNumber = "+49 151 9999 0001";
    UltraIMResult r;
    CHECK(WaitResult([&](UltraIMResultCallback cb) { nora.SignIn(create, cb); }, r) && r);
    const auto told = [](const UltraIMEvent& e) { return e.type == UltraIMEventType::ProfileChange; };
    CHECK(events.WaitFor(told));
    UltraIMAccountProfile profile = FetchProfile(nora);
    CHECK(profile.recoveryAvailable && profile.emailLinkFailed && !profile.emailVerified);
    const auto again = [&](UltraIMContactChannel channel) {
        return WaitResult([&](UltraIMResultCallback cb) { nora.ResendContactCode(channel, cb); }, r);
    };
    // No code was tried for the number: Nora's ID has no paid plan the relay
    // knows of (relay 1.19). With one, the code is tried - and cannot be sent.
    CHECK(profile.phoneCodesAvailable && !profile.paidPlan && !profile.phoneCodeFailed && !profile.phoneVerified);
    CHECK(again(UltraIMContactChannel::Phone) && !r && r.code == UltraIMResultCode::PermissionDenied);
    CHECK(WaitResult([&](UltraIMResultCallback cb) { nora.ShowPlanPass(PlanPassFor(base, nora.GetLocalUserId()), cb); }, r) && r);
    CHECK(again(UltraIMContactChannel::Phone) && !r);
    profile = FetchProfile(nora);
    CHECK(profile.paidPlan && profile.paidUntil > 0 && profile.phoneCodeFailed && !profile.phoneVerified);
    for (UltraIMContactChannel channel : {UltraIMContactChannel::Email, UltraIMContactChannel::Phone}) {
        CHECK(again(channel) && !r && r.code == UltraIMResultCode::InvalidArgument);
        CHECK(r.message.find("could not be sent") != std::string::npos);
    }
    // Another number, saved: taken, and told again that no code came of it.
    events.Clear();
    profile.phoneNumber = "+49 151 9999 0002";
    CHECK(WaitResult([&](UltraIMResultCallback cb) { nora.UpdateAccountProfile(profile, cb); }, r) && r);
    CHECK(events.WaitFor(told));
    CHECK(FetchProfile(nora).phoneCodeFailed);
    // The relay can send again: the code first - the link still is not there,
    // which the next save tells.
    CHECK(fs::remove(outbox, ec));
    events.Clear();
    CHECK(again(UltraIMContactChannel::Phone) && r);
    CHECK(OutboxCode(outbox, "phone", "+4915199990002", 1).size() == 6);
    profile = FetchProfile(nora);
    CHECK(profile.phoneCodesAvailable && !profile.phoneCodeFailed && profile.emailLinkFailed);
    CHECK(WaitResult([&](UltraIMResultCallback cb) { nora.UpdateAccountProfile(profile, cb); }, r) && r);
    CHECK(events.WaitFor(told));
    CHECK(again(UltraIMContactChannel::Email) && r);
    CHECK(OutboxLink(outbox, "nora@example.org", 1).find("/confirm-email?token=") != std::string::npos);
    profile = FetchProfile(nora);
    CHECK(!profile.phoneCodeFailed && !profile.emailLinkFailed);
    // A save after that has nothing to tell.
    events.Clear();
    CHECK(WaitResult([&](UltraIMResultCallback cb) { nora.UpdateAccountProfile(profile, cb); }, r) && r);
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    CHECK(!events.Any(told));
    nora.Shutdown();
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
        // The number got no code: the relay texts one only for an ID whose
        // owner pays for a plan (relay 1.19), and knows of none yet.
        CHECK(!profile.paidPlan && profile.phoneRecoveryAvailable && profile.recoveryWaitingUntil == 0);
        CHECK(OutboxCode(outbox, "phone", "+4915123456789", 1, 1).empty());
        CHECK(WaitResult([&](UltraIMResultCallback cb) { rita.ResendContactCode(UltraIMContactChannel::Phone, cb); }, r) &&
              !r && r.code == UltraIMResultCode::PermissionDenied);
        // Not anything is a pass; the one the owner's account gave for this ID is.
        CHECK(WaitResult([&](UltraIMResultCallback cb) { rita.ShowPlanPass("not.a.pass-of-anybody", cb); }, r) &&
              !r && r.code == UltraIMResultCode::PermissionDenied);
        CHECK(WaitResult([&](UltraIMResultCallback cb) {
                  rita.ShowPlanPass(PlanPassFor(base, std::string(32, 'a')), cb); }, r) &&
              !r && r.code == UltraIMResultCode::PermissionDenied);            // another ID's
        CHECK(!FetchProfile(rita).paidPlan);
        CHECK(WaitResult([&](UltraIMResultCallback cb) { rita.ShowPlanPass(PlanPassFor(base, userId), cb); }, r) && r);
        CHECK(FetchProfile(rita).paidPlan);
        CHECK(WaitResult([&](UltraIMResultCallback cb) { rita.ResendContactCode(UltraIMContactChannel::Phone, cb); }, r) && r);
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

        // ---- by the link texted to the ID's number (relay 1.19) -----------
        // A third computer asks with the number. Its link is confirmed, and
        // the ID is not handed over yet: Rita's device is told, and stops it.
        const auto told = [](const UltraIMEvent& e) { return e.type == UltraIMEventType::ProfileChange; };
        const auto finish = [&](DirectProvider& who, const std::string& recoveryId) {
            UltraIMRecoveryAnswer answer;
            answer.server = relayUrl;
            answer.recoveryId = recoveryId;
            return WaitResult([&](UltraIMResultCallback cb) { who.FinishRecovery(answer, cb); }, r);
        };
        const auto start = [&](DirectProvider& who, const std::string& address, UltraIMRecoveryChallenge& challenge) {
            std::mutex mutex;
            std::condition_variable cv;
            bool done = false;
            UltraIMResult result;
            who.StartRecovery(relayUrl, address, [&](const UltraIMResult& res, const UltraIMRecoveryChallenge& c) {
                std::lock_guard<std::mutex> lock(mutex);
                result = res;
                challenge = c;
                done = true;
                cv.notify_all();
            });
            std::unique_lock<std::mutex> lock(mutex);
            cv.wait_for(lock, std::chrono::seconds(10), [&]() { return done; });
            return result;
        };
        const fs::path thirdFolder = base / "rita-third-computer";
        UltraIMConfig thirdConfig;
        thirdConfig.dataDirectory = UltraCanvas::PathToUtf8(thirdFolder);
        UltraIMPendingRecovery pending;
        {
            Events thirdEvents;
            DirectProvider third("rita");
            CHECK(third.Initialize(thirdConfig, thirdEvents.Sink()));
            CHECK(!third.GetPendingRecovery(pending));
            UltraIMRecoveryChallenge challenge;
            // Not a number, and not an address either: the relay says so.
            CHECK(!start(third, "0151 2345", challenge));
            CHECK(start(third, " +49 (151) 2345-6789 ", challenge));
            CHECK(challenge.byPhone && challenge.waitSeconds == 4 && !challenge.recoveryId.empty());
            CHECK(third.GetPendingRecovery(pending) && pending.recoveryId == challenge.recoveryId &&
                  pending.releaseAt == 0 && pending.address == "+49 (151) 2345-6789");
            const std::string texted = OutboxTextLink(outbox, "+4915123456789", 1);
            CHECK(texted.find("/recover?token=") != std::string::npos);
            CHECK(finish(third, challenge.recoveryId) && r.code == UltraIMResultCode::NeedsInput);
            events.Clear();
            CHECK(ApproveRecovery(relayUrl, texted) == 200);
            // Confirmed - and Rita's device, signed in, hears of it at once.
            CHECK(events.WaitFor(told));
            const int64_t waitingUntil = FetchProfile(again).recoveryWaitingUntil;
            CHECK(waitingUntil > 0);
            CHECK(finish(third, challenge.recoveryId) && r.code == UltraIMResultCode::NeedsInput);
            CHECK(third.GetPendingRecovery(pending) && pending.releaseAt > 0 && std::llabs(pending.releaseAt - waitingUntil) <= 2);
            CHECK(!third.HasStoredSession());
            events.Clear();
            CHECK(WaitResult([&](UltraIMResultCallback cb) { again.StopRecovery(cb); }, r) && r);
            CHECK(events.WaitFor(told));
            CHECK(FetchProfile(again).recoveryWaitingUntil == 0);
            // Stopped: nothing comes, also after the wait.
            std::this_thread::sleep_for(std::chrono::seconds(5));
            CHECK(finish(third, challenge.recoveryId) && !r && r.code == UltraIMResultCode::AuthFailed &&
                  r.message.find("stopped") != std::string::npos);
            CHECK(!third.GetPendingRecovery(pending) && !third.HasStoredSession());

            // Asked again, confirmed, and given up by the computer that asked:
            // nothing of it is left there, and nothing comes to it - also
            // not to a ChatCube started anew, or by asking once more.
            CHECK(start(third, "+4915123456789", challenge) && challenge.byPhone);
            const std::string givenUp = challenge.recoveryId;
            CHECK(finish(third, givenUp) && r.code == UltraIMResultCode::NeedsInput);
            CHECK(ApproveRecovery(relayUrl, OutboxTextLink(outbox, "+4915123456789", 2)) == 200);
            CHECK(finish(third, givenUp) && r.code == UltraIMResultCode::NeedsInput);
            CHECK(third.GetPendingRecovery(pending) && pending.releaseAt > 0);
            third.CancelRecovery();
            CHECK(!third.GetPendingRecovery(pending));
            CHECK(finish(third, givenUp) && !r && r.code == UltraIMResultCode::InvalidArgument);
            third.CancelRecovery();                 // nothing to give up: nothing happens
            {
                DirectProvider later("rita");
                Events laterEvents;
                CHECK(later.Initialize(thirdConfig, laterEvents.Sink()));
                CHECK(!later.GetPendingRecovery(pending) && !later.HasStoredSession());
                later.Shutdown();
            }

            // Asked again, and this time nobody stops it. ChatCube is closed
            // while the link waits to be confirmed...
            CHECK(start(third, "+4915123456789", challenge) && challenge.byPhone);
            third.Shutdown();
        }
        {
            // ...and opened again: what it asked for is still its to fetch.
            Events thirdEvents;
            DirectProvider third("rita");
            CHECK(third.Initialize(thirdConfig, thirdEvents.Sink()));
            CHECK(third.GetPendingRecovery(pending) && pending.releaseAt == 0);
            const std::string recoveryId = pending.recoveryId;
            const std::string texted = OutboxTextLink(outbox, "+4915123456789", 3);
            CHECK(finish(third, recoveryId) && r.code == UltraIMResultCode::NeedsInput);
            events.Clear();
            CHECK(ApproveRecovery(relayUrl, texted) == 200);
            CHECK(events.WaitFor(told));
            CHECK(finish(third, recoveryId) && r.code == UltraIMResultCode::NeedsInput);
            CHECK(third.GetPendingRecovery(pending) && pending.releaseAt > 0);
            // Not before the wait is over; then the ID is here.
            std::this_thread::sleep_for(std::chrono::seconds(2));
            CHECK(finish(third, recoveryId) && r.code == UltraIMResultCode::NeedsInput && !third.HasStoredSession());
            bool back = false;
            for (int i = 0; i < 40 && !back; ++i) {
                std::this_thread::sleep_for(std::chrono::milliseconds(250));
                back = finish(third, recoveryId) && r;
            }
            CHECK(back && third.HasStoredSession() && !third.GetPendingRecovery(pending));
            UltraIMCredentials kept;
            kept.loginType = UltraIMLoginType::KeyPair;
            CHECK(WaitResult([&](UltraIMResultCallback cb) { third.SignIn(kept, cb); }, r) && r);
            CHECK(third.GetLocalUserId() == userId);
            third.Shutdown();
        }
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
    UltraIMResult accepted;
    CHECK(WaitResult([&](UltraIMResultCallback cb) { erik.provider->AcceptRequest(dora.id, cb); }, accepted) && accepted);
    CHECK(WaitResult([&](UltraIMResultCallback cb) { fred.provider->AcceptRequest(dora.id, cb); }, accepted) && accepted);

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
        const StoreKey key = KeyOfStore(erikDir, "erik");
        CHECK(key != nullptr);
        CHECK(store.Open(UltraCanvas::PathToUtf8(erikDir / "direct.sqlite3"), "erik", error, key));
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
        UltraIMResult in;
        CHECK(WaitResult([&](UltraIMResultCallback cb) { again.SignIn(erik.login, cb); }, in) && in);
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
    // Only asked so far: she is told neither whether he is online nor since when.
    CHECK(hans.events.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::ConversationUpdate && e.conversationId == gina.id && e.conversation.isRequest;
    }));
    CHECK(listed().presence == UltraIMPresence::Unknown && listed().lastSeenMs == 0);
    UltraIMResult accepted;
    CHECK(WaitResult([&](UltraIMResultCallback cb) { hans.provider->AcceptRequest(gina.id, cb); }, accepted) && accepted);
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
    // Another change of the chat says it too, or the window over it would forget the time.
    gina.events.Clear();
    UltraIMResult compared;
    CHECK(WaitResult([&](UltraIMResultCallback cb) { gina.provider->SetContactVerified(hans.id, true, cb); }, compared) &&
          compared);
    CHECK(gina.events.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::ConversationUpdate && e.conversationId == hans.id &&
               e.conversation.isVerified && e.conversation.presence == UltraIMPresence::Offline &&
               e.conversation.lastSeenMs == got.lastSeenMs;
    }));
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
// Iris starts while the relay is out of reach: she is told so, and has her
// chats all the same. She is on the local network, where Jan is, and trying
// the relay again leaves her there. What she writes to Kim, who is not, goes
// once the relay answers.
void TestRelayOutOfReach(const std::string& relayUrl, const fs::path& base, ProviderTimings timings) {
    timings.lanDiscoveryMs = 0;             // addresses only here
    Person iris, jan, kim;
    CHECK(iris.Join("iris", relayUrl, base, timings));
    CHECK(jan.Join("jan", relayUrl, base, timings));
    CHECK(kim.Join("kim", relayUrl, base, timings));
    for (Person* friendOfIris : {&jan, &kim}) {
        UltraIMConversation chat;
        CHECK(WaitConversation([&](UltraIMConversationCallback cb) {
            iris.provider->AddContact(friendOfIris->id, cb);
        }, chat));
        CHECK(friendOfIris->events.WaitFor([&](const UltraIMEvent& e) {
            return e.type == UltraIMEventType::ConversationUpdate && e.conversationId == iris.id && e.conversation.isRequest;
        }));
        UltraIMResult accepted;
        CHECK(WaitResult([&](UltraIMResultCallback cb) { friendOfIris->provider->AcceptRequest(iris.id, cb); }, accepted) &&
              accepted);
    }
    CHECK(Say(iris, kim.id, "before the relay was gone"));
    CHECK(kim.events.WaitFor([](const UltraIMEvent& e) { return IsReceived(e, "before the relay was gone"); }));

    // Both start again, she with an address where no relay is.
    iris.provider->SignOut();
    jan.provider->SignOut();
    iris.events.Clear();
    iris.login.localNetwork = jan.login.localNetwork = true;
    CHECK(jan.Back());
    iris.login.server = "http://127.0.0.1:" + std::to_string(FreePort(45000 + static_cast<int>(::getpid() % 5000)));
    UltraIMResult r;
    CHECK(WaitResult([&](UltraIMResultCallback cb) { iris.provider->SignIn(iris.login, cb); }, r));
    CHECK(!r && r.code == UltraIMResultCode::NetworkError && !r.message.empty());
    CHECK(iris.provider->GetConnectionState() == UltraIMConnectionState::Error);
    CHECK(iris.provider->GetLocalUserId() == iris.id);

    size_t chats = 0;
    iris.provider->FetchConversations([&](const UltraIMResult& f, const std::vector<UltraIMConversation>& all) {
        CHECK(f);
        for (const auto& c : all) chats += c.conversationId == jan.id || c.conversationId == kim.id ? 1 : 0;
    });
    CHECK(chats == 2);
    bool read = false;
    iris.provider->FetchMessages(kim.id, "", 20, [&](const UltraIMResult&, const std::vector<UltraIMMessage>& all) {
        for (const auto& m : all) read = read || m.text == "before the relay was gone";
    });
    CHECK(read);

    // The local network, through one more try.
    const int port = iris.provider->GetLanPort();
    CHECK(port > 0);
    jan.provider->AddLanAddress("127.0.0.1", port);
    CHECK(WaitUntil([&]() { return iris.provider->IsOnLan(jan.id) && jan.provider->IsOnLan(iris.id); }));
    CHECK(WaitResult([&](UltraIMResultCallback cb) { iris.provider->SignIn(iris.login, cb); }, r) && !r);
    CHECK(iris.provider->GetLanPort() == port);
    CHECK(iris.provider->IsOnLan(jan.id) && jan.provider->IsOnLan(iris.id));

    // Written now, sent when the relay is back - at another address here,
    // so by another client than the one that has it under way.
    CHECK(Say(iris, kim.id, "written without a relay"));
    // And changed while it waits, a text and a picture's caption: the edit
    // does not get there before what it changes.
    WritePattern(base / "waiting.png", 90000, 6);
    UltraIMSendOptions typo, picture;
    typo.clientMessageId = "iris-typo";
    picture.clientMessageId = "iris-picture";
    CHECK(iris.provider->SendImage(kim.id, UltraCanvas::PathToUtf8(base / "waiting.png"), "the see", picture));
    CHECK(iris.provider->SendText(kim.id, "helo", typo));
    CHECK(iris.provider->GetEditSupport().beforeSent && iris.provider->GetEditSupport().captions);
    for (const std::string words : {"hallo", "hello"}) CHECK(iris.provider->EditMessage(kim.id, "iris-typo", words));
    CHECK(iris.provider->EditMessage(kim.id, "iris-picture", "the sea"));
    CHECK(iris.events.WaitFor([](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::MessageUpdate && e.message.clientMessageId == "iris-picture" &&
               e.message.text == "the sea" && e.message.type == UltraIMMessageType::Image;
    }));
    iris.login.server = relayUrl;
    CHECK(iris.Back());
    CHECK(iris.provider->GetConnectionState() == UltraIMConnectionState::Connected);
    CHECK(iris.provider->GetLanPort() == port && iris.provider->IsOnLan(jan.id));
    CHECK(kim.events.WaitFor([](const UltraIMEvent& e) { return IsReceived(e, "written without a relay"); }));
    const auto reads = [&](Person& who, const std::string& chat, const std::string& id, const std::string& words) {
        return WaitUntil([&]() {
            bool same = false;
            who.provider->FetchMessages(chat, "", 20, [&](const UltraIMResult&, const std::vector<UltraIMMessage>& all) {
                for (const auto& m : all) same = same || (m.clientMessageId == id && m.text == words);
            });
            return same;
        });
    };
    CHECK(reads(kim, iris.id, "iris-typo", "hello") && reads(kim, iris.id, "iris-picture", "the sea"));
    CHECK(reads(iris, kim.id, "iris-typo", "hello") && reads(iris, kim.id, "iris-picture", "the sea"));

    iris.provider->Shutdown();
    jan.provider->Shutdown();
    kim.provider->Shutdown();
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
               e.conversation.title == "Alice" && e.conversation.isRequest;
    }));
    // A request until he adds her too.
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { bob->AddContact(aliceId, cb); }, withAlice));
    CHECK(withBob.conversationId == bobId && withBob.title == "Bob" && !withAlice.isRequest);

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
    TestRelayOutOfReach(relay.url, base, fast);

    if (UltraRtc_GetCapabilities().audio && UltraRtc_GetCapabilities().video) {
        TestVideoCall(*alice, aliceEvents, *bob, bobEvents, bobId);
        TestVideoCallWithoutVideo(*alice, aliceEvents, *bob, bobEvents, bobId);
        TestScreenVideoConfig();
        TestScreenShare(*alice, aliceEvents, *bob, bobEvents, bobId);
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
    TestCodeNotSent(relay.url, base);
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

// With names, only those parts run ("units", "relay", "socket", "lan", "vault", "calls"): side by
// side, for they share nothing.
int main(int argc, char** argv) {
    const auto wanted = [&](const std::string& part) {
        for (int i = 1; i < argc; ++i) {
            if (part == argv[i]) return true;
        }
        return argc < 2;
    };
    if (wanted("units")) {
        TestEnvelope();
        TestPuzzle();
        TestStore();
        TestStoreSearch();
    }
    if (wanted("relay")) TestEndToEnd();
#if !defined(_WIN32)
    UltraNet_Initialize();
    UltraNet_SetPluginDirectory(ULTRAIM_NET_PLUGIN_DIR);     // the mDNS plug-in of this build
    UltraRtc_Initialize();
    if (wanted("socket")) TestASocketClosedAtOnce();
    if (wanted("lan")) {
        TestLocalNetwork();
        TestLocalNetworkDiscovery();
    }
    if (wanted("vault")) TestSignInProtection();
    if (wanted("calls") && UltraRtc_GetCapabilities().audio) {
        TestCallCandidatesFirst();
        TestCallOtherDevices();
    }
    UltraRtc_Shutdown();
#endif
    std::printf("DirectProviderTests: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
