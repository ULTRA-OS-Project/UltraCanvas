// Tests/UltraIM/DirectSecurityTests.cpp
// ChatCube Direct against someone who means harm: a stranger who knows an ID,
// a member of a group, whoever runs the relay, whoever reads the disk.
//
// The relay is a real one (Server/ChatCubeRelay) on this computer; what its
// operator could do is done in its database. The stranger is a client of its
// own making (Stranger), so it sends what ChatCube would not.
// Version: 0.2.3 - somebody lets the owner in while the contacts are being read, and stays online (HoldingProxy)
// Version: 0.2.2 - the stranger solves the relay's puzzle for a new ID, as anybody can (UltraShield)
// Version: 0.2.1 - two people who add each other in the same moment
// Version: 0.2.0 - the security code two people compare
// Version: 0.2.0 - the stranger's client is a device too: its own key, signed in with it, its copies sealed in
//                  sessions for the main device of whom it writes to
// Version: 0.1.1 - what DirectSessionTests.cpp needs too moved to DirectTestSupport.h
// Version: 0.1.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework

#include "DirectTestSupport.h"
#include "DirectPuzzle.h"

#include "DirectDevices.h"
#include "DirectLinks.h"
#include "DirectRoster.h"
#include "DirectSessions.h"
#include "UltraDatabase/UltraDatabaseEncryption.h"

namespace {

using UltraCanvas::JSONValue;

StoreKey SomeKey(uint8_t seed) {
    const std::vector<uint8_t> bytes(32, seed);
    return std::make_shared<const UltraCryptSecureBuffer>(bytes.data(), bytes.size());
}

// Whether any file under `dir` holds `what`.
bool FolderHolds(const fs::path& dir, const std::string& what) {
    std::error_code ec;
    for (const auto& f : fs::recursive_directory_iterator(dir, ec)) {
        if (!f.is_regular_file()) continue;
        const std::vector<uint8_t> bytes = ReadBytes(UltraCanvas::PathToUtf8(f.path()));
        if (std::search(bytes.begin(), bytes.end(), what.begin(), what.end()) != bytes.end()) {
            std::fprintf(stderr, "  found in %s\n", UltraCanvas::PathToUtf8(f.path()).c_str());
            return true;
        }
    }
    return false;
}

// ============================================================================
// THE STORE
// ============================================================================

UltraIMMessage Incoming(const std::string& conversation, const std::string& id, const std::string& sender,
                        const std::string& text, int64_t at) {
    UltraIMMessage m;
    m.conversationId = conversation;
    m.clientMessageId = m.messageId = id;
    m.senderId = sender;
    m.text = text;
    m.timestampMs = at;
    return m;
}

void TestStoreRules() {
    Store store;
    std::string error;
    CHECK(store.Open(":memory:", "direct", error));
    for (const char* id : {"bob", "mal"}) {
        StoredContact c;
        c.userId = id;
        c.displayName = id;
        store.UpsertContact(c);
        UltraIMConversation chat;
        chat.conversationId = chat.directContactId = chat.title = id;
        store.UpsertConversation(chat);
    }
    // Only SetContactState, LetIn and AddRequest change how far someone is let in.
    CHECK(store.GetContactState("bob") == ContactState::Known && store.GetContactState("nobody") == ContactState::Known);
    store.SetContactState("bob", ContactState::Accepted);
    StoredContact again;
    again.userId = "bob";
    again.displayName = "Robert";
    again.state = ContactState::Blocked;
    store.UpsertContact(again);
    CHECK(store.GetContactState("bob") == ContactState::Accepted);
    CHECK(store.ListContacts(ContactState::Accepted).size() == 1 && store.ListContacts(ContactState::Blocked).empty());
    store.SetRequest("mal", true);
    CHECK(store.CountRequests() == 1);
    UltraIMConversation chat;
    CHECK(store.GetConversation("mal", chat) && chat.isRequest);
    CHECK(store.GetConversation("bob", chat) && !chat.isRequest);

    // An edit older than the one applied, or the same one again, changes nothing.
    CHECK(store.AddMessage(Incoming("bob", "price", "bob", "Price: 100", 10)));
    CHECK(store.EditText("bob", "price", "Price: 300", 30));
    CHECK(!store.EditText("bob", "price", "Price: 200", 20));
    CHECK(!store.EditText("bob", "price", "Price: 200", 30));
    UltraIMMessage price;
    CHECK(store.FindMessage("bob", "price", price) && price.text == "Price: 300" && price.isEdited);
    CHECK(store.EditedMs("bob", "price") == 30);

    // Parts are their sender's: the same file id from someone else is another file.
    UltraIMMessage file = Incoming("bob", "f1", "bob", "", 40);
    file.type = UltraIMMessageType::File;
    file.attachment.fileName = "contract.pdf";
    file.attachment.remoteUrl = "file-1";
    CHECK(store.AddMessage(file));
    store.AddPart("mal", "file-1", 0, {9, 9}, 1);
    store.AddPart("bob", "file-1", 0, {1, 2}, 1);
    CHECK(store.CountParts("bob", "file-1") == 1 && store.Parts("bob", "file-1").front() == std::vector<uint8_t>({1, 2}));
    UltraIMMessage found;
    CHECK(store.FindMessageByFile("bob", "file-1", found) && !store.FindMessageByFile("mal", "file-1", found));
    CHECK(store.CountOrphanParts("mal") == 1 && store.CountOrphanParts("bob") == 0);
    store.RemoveOrphanParts(2);
    CHECK(store.CountParts("mal", "file-1") == 0 && store.CountParts("bob", "file-1") == 1);

    // A line about the members: read back as it was, and nothing to read.
    UltraIMMessage notice = Incoming("bob", "n1", "bob", "Bob added Mal", 50);
    notice.type = UltraIMMessageType::SystemEvent;
    notice.notice = UltraIMNotice::MemberAdded;
    notice.noticeNames = {"Bob", "Mal"};
    CHECK(store.GetConversation("bob", chat));
    const int unread = chat.unreadCount;
    CHECK(store.AddMessage(notice) && !store.AddMessage(notice));
    CHECK(store.GetConversation("bob", chat) && chat.unreadCount == unread &&
          chat.lastMessageSnippet == "[file] contract.pdf");
    CHECK(store.FindMessage("bob", "n1", found) && found.notice == UltraIMNotice::MemberAdded &&
          found.noticeNames == std::vector<std::string>({"Bob", "Mal"}));

    // What is deleted stays deleted, a whole chat too.
    CHECK(store.RemoveConversation("bob"));
    CHECK(store.IsDeleted(Store::DeletedMessageKey("bob", "bob", "price")));
    CHECK(!store.IsDeleted(Store::DeletedMessageKey("bob", "mal", "price")));

    StoredRoster roster;
    CHECK(!store.GetRoster("group:x", roster));
    roster.conversationId = "group:x";
    roster.seq = 4;
    roster.head = "abc";
    roster.owner = "bob";
    roster.members = {"bob", "mal"};
    roster.unconfirmed = {"ghost"};
    store.PutRoster(roster);
    StoredRoster back;
    CHECK(store.GetRoster("group:x", back) && back.seq == 4 && back.head == "abc" && back.owner == "bob" &&
          back.members == roster.members && back.unconfirmed == roster.unconfirmed && !back.isPublic);
    store.Close();
    CHECK(!store.IsOpen() && store.GetContactState("bob") == ContactState::Known);
}

// Somebody asks to be let in, and the owner lets them in: in either order, and
// in the same moment, they are in, and their chat is no request.
void TestAskingAndLettingIn() {
    Store store;
    std::string error;
    CHECK(store.Open(":memory:", "direct", error));
    const auto chatWith = [&](const std::string& id) {
        StoredContact c;
        c.userId = id;
        store.UpsertContact(c);
        UltraIMConversation chat;
        chat.conversationId = chat.directContactId = chat.title = id;
        return chat;
    };
    const auto isRequest = [&](const std::string& id) {
        UltraIMConversation chat;
        CHECK(store.GetConversation(id, chat));
        return chat.isRequest;
    };
    bool added = false;
    CHECK(store.AddRequest(chatWith("asks"), added) && added);
    CHECK(store.GetContactState("asks") == ContactState::Request && isRequest("asks") && store.CountRequests() == 1);
    CHECK(store.AddRequest(chatWith("asks"), added) && !added);
    store.LetIn("asks");
    CHECK(store.GetContactState("asks") == ContactState::Accepted && !isRequest("asks"));

    const UltraIMConversation first = chatWith("in first");
    store.LetIn("in first");
    CHECK(store.AddRequest(first, added) && added);
    CHECK(store.GetContactState("in first") == ContactState::Accepted && !isRequest("in first"));

    const UltraIMConversation mal = chatWith("mal");
    store.SetContactState("mal", ContactState::Blocked);
    CHECK(!store.AddRequest(mal, added) && !added);
    UltraIMConversation none;
    CHECK(store.GetContactState("mal") == ContactState::Blocked && !store.GetConversation("mal", none));

    std::vector<UltraIMConversation> chats;
    for (int i = 0; i < 400; ++i) chats.push_back(chatWith("both " + std::to_string(i)));
    std::atomic<size_t> asking{0}, letting{0};
    // (Each waits for the other before every one of them, so that the two are in it together.)
    std::thread asks([&]() {
        for (size_t i = 0; i < chats.size(); ++i) {
            asking = i + 1;
            while (letting < i + 1) std::this_thread::yield();
            bool isNew = false;
            store.AddRequest(chats[i], isNew);
        }
    });
    for (size_t i = 0; i < chats.size(); ++i) {
        letting = i + 1;
        while (asking < i + 1) std::this_thread::yield();
        store.LetIn(chats[i].conversationId);
    }
    asks.join();
    int kept = 0;
    for (const UltraIMConversation& chat : chats)
        kept += store.GetContactState(chat.conversationId) == ContactState::Accepted && !isRequest(chat.conversationId);
    CHECK(kept == static_cast<int>(chats.size()) && store.CountRequests() == 0);
    store.Close();
}

// The database file: encrypted; one from before made so, with everything in
// it; unreadable with another key, and not lost for that.
// The digits two people compare: the same for both, others with anybody in between.
void TestSecurityCode() {
    Identity alice, bob, mal;
    std::string error;
    CHECK(CreateIdentity(alice, error) && CreateIdentity(bob, error) && CreateIdentity(mal, error));
    const std::vector<std::string> code = SecurityCode(alice.signPublic, bob.signPublic);
    CHECK(code.size() == 12 && code == SecurityCode(bob.signPublic, alice.signPublic));
    for (const std::string& group : code) {
        CHECK(group.size() == 5 && group.find_first_not_of("0123456789") == std::string::npos);
    }
    // Mal in between: Alice's screen and Bob's each show Mal's half, and never the same number.
    const std::vector<std::string> atAlice = SecurityCode(alice.signPublic, mal.signPublic);
    const std::vector<std::string> atBob = SecurityCode(mal.signPublic, bob.signPublic);
    CHECK(atAlice != code && atBob != code && atAlice != atBob);
    // One bit of a key changes its half, all of it.
    std::vector<uint8_t> other = bob.signPublic;
    other[31] ^= 1;
    CHECK(SecurityCode(alice.signPublic, other) != code);
    CHECK(SecurityCode(alice.signPublic, {}).empty() && SecurityCode({1, 2, 3}, bob.signPublic).empty());
    // Fixed keys, a fixed code (worked out by a program of its own): every version of ChatCube shows this one.
    std::vector<uint8_t> one(32), two(32);
    for (size_t i = 0; i < 32; ++i) {
        one[i] = static_cast<uint8_t>(i);
        two[i] = static_cast<uint8_t>(255 - i);
    }
    CHECK(SecurityCode(one, two) == std::vector<std::string>({"48780", "28718", "26287", "62850", "90405", "28920", "76155", "84607", "64064", "44323", "46582", "25571"}));

    // Kept with the key it was compared for, and shown on the conversation.
    Store store;
    CHECK(store.Open(":memory:", "direct", error));
    StoredContact c;
    c.userId = bob.userId;
    c.displayName = "Bob";
    c.publicKey = "key-1";
    store.UpsertContact(c);
    UltraIMConversation chat;
    chat.conversationId = chat.directContactId = bob.userId;
    chat.title = "Bob";
    store.UpsertConversation(chat);
    CHECK(store.VerifiedMs(bob.userId) == 0 && store.GetConversation(bob.userId, chat) && !chat.isVerified);
    store.SetVerified(bob.userId, 1234);
    CHECK(store.VerifiedMs(bob.userId) == 1234 && store.GetConversation(bob.userId, chat) && chat.isVerified);
    c.displayName = "Robert";
    store.UpsertContact(c);
    CHECK(store.VerifiedMs(bob.userId) == 1234 && store.ListConversations().front().isVerified);
    // A group is nobody's: its id beside a verified person's makes it no verified one.
    UltraIMConversation group;
    group.conversationId = "group:g";
    group.directContactId = bob.userId;
    group.isGroup = true;
    store.UpsertConversation(group);
    CHECK(store.GetConversation("group:g", group) && !group.isVerified);
    c.publicKey = "key-2";
    store.UpsertContact(c);
    CHECK(store.VerifiedMs(bob.userId) == 0 && store.GetConversation(bob.userId, chat) && !chat.isVerified);
}

void TestStoreAtRest() {
    const fs::path dir = TempDir("rest");
    const fs::path file = dir / "direct.sqlite3";
    const std::string path = UltraCanvas::PathToUtf8(file);
    std::string error;
    {
        Store plain;
        CHECK(plain.Open(path, "direct", error));
        for (const char* id : {"bob", "carol"}) {
            StoredContact c;
            c.userId = id;
            plain.UpsertContact(c);
        }
        UltraIMConversation chat;
        chat.conversationId = chat.directContactId = chat.title = "bob";
        plain.UpsertConversation(chat);
        CHECK(plain.AddMessage(Incoming("bob", "m1", "bob", "MEET-ME-AT-NOON", 10)));
        UltraIMMessage half = Incoming("bob", "f1", "bob", "", 20);
        half.type = UltraIMMessageType::File;
        half.attachment.fileName = "half-here.pdf";
        half.attachment.remoteUrl = "file-1";
        CHECK(plain.AddMessage(half));
        plain.SetSetting("relay_url", "https://relay.example.org");
        plain.Close();
    }
    // As ChatCube 0.1 left it: its columns, and a file half arrived.
    CHECK(Sql(file, {"DROP TABLE rosters", "DROP TABLE parts", "DROP TABLE prekeys", "DROP TABLE peers",
                     "DROP TABLE sessions", "DROP TABLE message_keys", "DROP TABLE cloud_files",
                     "ALTER TABLE outbox DROP COLUMN sent_ms",
                     "ALTER TABLE outbox DROP COLUMN list_seq", "ALTER TABLE outbox DROP COLUMN list_upto",
                     "CREATE TABLE parts(file_id TEXT NOT NULL, seq INTEGER NOT NULL, data TEXT NOT NULL, "
                     "PRIMARY KEY(file_id, seq))",
                     "INSERT INTO parts VALUES('file-1', 0, 'AQID')", "INSERT INTO parts VALUES('nobodys', 0, 'AQID')",
                     "ALTER TABLE contacts DROP COLUMN state", "ALTER TABLE contacts DROP COLUMN they_accepted",
                     "ALTER TABLE contacts DROP COLUMN verified_ms",
                     "ALTER TABLE conversations DROP COLUMN request", "ALTER TABLE messages DROP COLUMN edited_ms",
                     "ALTER TABLE messages DROP COLUMN file_hash",
                     "DROP INDEX messages_by_place", "DROP INDEX messages_by_place_all",
                     "ALTER TABLE messages DROP COLUMN ord",
                     "DELETE FROM ultradb_schema_version WHERE version >= 6"}));
    CHECK(FolderHolds(dir, "MEET-ME-AT-NOON"));
    CHECK(Store::SettingsOfPlainFile(path)["relay_url"] == "https://relay.example.org");
    {
        Store store;
        CHECK(store.Open(path, "direct", error, SomeKey(1)));
        CHECK(UltraDb_InspectSqliteFile(path) == UltraDbSqliteFileKind::Encrypted);
        CHECK(!FolderHolds(dir, "MEET-ME-AT-NOON"));        // also not in a file beside it
        UltraIMMessage m;
        CHECK(store.FindMessage("bob", "m1", m) && m.text == "MEET-ME-AT-NOON");
        // Whoever there is a chat with was a contact, and stays one.
        CHECK(store.GetContactState("bob") == ContactState::Accepted);
        CHECK(store.GetContactState("carol") == ContactState::Known);
        CHECK(store.CountParts("bob", "file-1") == 1 && store.Parts("bob", "file-1").front() == std::vector<uint8_t>({1, 2, 3}));
        CHECK(store.CountParts("bob", "nobodys") == 0);
        CHECK(store.AddMessage(Incoming("bob", "m2", "bob", "WRITTEN-ENCRYPTED", 30)));
        CHECK(!FolderHolds(dir, "WRITTEN-ENCRYPTED"));
#if !defined(_WIN32)
        for (const auto& f : fs::directory_iterator(dir))
            CHECK((fs::status(f.path()).permissions() & (fs::perms::group_all | fs::perms::others_all)) == fs::perms::none);
#endif
        store.Close();
    }
    CHECK(Store::SettingsOfPlainFile(path).empty());
    {
        Store store;
        CHECK(!store.Open(path, "direct", error));              // no key: not opened, not overwritten
        CHECK(store.Open(path, "direct", error, SomeKey(2)));   // another key: begun anew, the old one kept
        CHECK(store.ListConversations().empty() && fs::exists(dir / "direct.sqlite3.unreadable"));
        store.Close();
        CHECK(UltraDb_SqliteKeyOpens(UltraCanvas::PathToUtf8(dir / "direct.sqlite3.unreadable"), *SomeKey(1)));
    }
    std::error_code ec;
    fs::remove_all(dir, ec);
}

// ============================================================================
// A GROUP'S SIGNED LIST
// ============================================================================

void TestRoster() {
    Identity owner, bob, carol, mal;
    std::string error;
    CHECK(CreateIdentity(owner, error) && CreateIdentity(bob, error) && CreateIdentity(carol, error) &&
          CreateIdentity(mal, error));
    const std::string nonce = NewRosterNonce();
    const std::string group = SignedGroupId(owner.userId, nonce);
    CHECK(nonce.size() == 32 && group.size() == 40 && IsSignedGroupId(group) && !IsSignedGroupId(owner.userId));
    CHECK(SignedGroupId(mal.userId, nonce) != group);

    RosterState state;
    const auto entry = [&](const Identity& who, const std::string& action, const std::string& subject,
                           const std::string& note = "") {
        RosterEntry e;
        CHECK(MakeRosterEntry(who, group, state, action, subject, note, 1000, e));
        return e;
    };
    const auto holds = [&](const RosterEntry& e) {
        RosterState after = state;
        const bool ok = ApplyRosterEntry(group, e, after, error);
        // Refused, the state is as it was.
        CHECK(ok || (after.seq == state.seq && after.head == state.head && after.members == state.members));
        if (ok) state = after;
        return ok;
    };
    // Someone else's first entry for the group, and one that was changed.
    CHECK(!holds(entry(mal, "create", mal.userId, nonce)));
    CHECK(!holds(entry(mal, "adopt", mal.userId, mal.userId + ":private")));
    CHECK(!holds(entry(owner, "add", bob.userId)));
    RosterEntry first = entry(owner, "create", owner.userId + "," + bob.userId, nonce);
    RosterEntry changed = first;
    changed.subject += "," + mal.userId;
    CHECK(!holds(changed));
    // To and from the relay unchanged.
    CHECK(holds(RosterEntry::FromJson(first.ToJson())));
    CHECK(state.seq == 1 && state.owner == owner.userId && state.Has(bob.userId) && !state.Has(mal.userId));

    // A stranger adds themselves; a member's signature under a stranger's name.
    CHECK(!holds(entry(mal, "add", mal.userId)));
    CHECK(!holds(entry(mal, "join", mal.userId)));      // not public
    RosterEntry borrowed = entry(mal, "add", mal.userId);
    borrowed.actor = bob.userId;
    CHECK(!holds(borrowed));
    borrowed.key = Base64(bob.signPublic);
    CHECK(!holds(borrowed));
    CHECK(!holds(entry(bob, "remove", owner.userId)));
    CHECK(!holds(entry(bob, "public", bob.userId)));

    const RosterEntry addCarol = entry(bob, "add", carol.userId);
    CHECK(holds(addCarol) && state.Has(carol.userId));
    CHECK(!holds(addCarol));                            // once
    const RosterEntry removeCarol = entry(owner, "remove", carol.userId);
    CHECK(holds(removeCarol) && !state.Has(carol.userId));
    CHECK(!holds(addCarol) && !holds(removeCarol));     // played again
    CHECK(!holds(entry(carol, "add", mal.userId)));     // who is out adds nobody
    CHECK(holds(entry(owner, "public", owner.userId)) && state.isPublic);
    CHECK(holds(entry(mal, "join", mal.userId)) && state.Has(mal.userId));
    CHECK(holds(entry(mal, "leave", mal.userId)) && !state.Has(mal.userId));
    CHECK(holds(entry(owner, "private", owner.userId)) && !state.isPublic);

    // An older group's list is written down by one of its members, once.
    const std::string old = "0123456789abcdef0123456789abcdef";
    RosterState adopted;
    RosterEntry a;
    CHECK(MakeRosterEntry(bob, old, adopted, "adopt", owner.userId + "," + carol.userId, owner.userId + ":private", 1, a));
    CHECK(!ApplyRosterEntry(old, a, adopted, error));   // not in it himself
    CHECK(MakeRosterEntry(bob, old, adopted, "adopt", owner.userId + "," + bob.userId, owner.userId + ":private", 1, a));
    CHECK(ApplyRosterEntry(old, a, adopted, error) && adopted.owner == owner.userId && adopted.members.size() == 2);
}

#if !defined(_WIN32)
// ============================================================================
// AGAINST A RUNNING CHATCUBE
// ============================================================================

RelayResponse Call(RelayClient& client, const char* method, const std::string& path, const JSONValue* body) {
    struct Wait {
        std::mutex mutex;
        std::condition_variable cv;
        bool done = false;
        RelayResponse out;
    };
    auto wait = std::make_shared<Wait>();
    client.Request(method, path, body, [wait](const RelayResponse& r) {
        std::lock_guard<std::mutex> lock(wait->mutex);
        wait->out = r;
        wait->done = true;
        wait->cv.notify_all();
    });
    std::unique_lock<std::mutex> lock(wait->mutex);
    wait->cv.wait_for(lock, std::chrono::seconds(20), [&] { return wait->done; });
    return wait->out;
}

// Someone at the relay with a client of their own: an ID, one device of it
// with its own key, and the sessions that device has.
struct Stranger {
    Identity me;
    Identity device;
    Store store;
    Sessions sessions{store};
    RelayClient relay;
    LinkManager links;
    std::mutex mutex;
    std::map<std::string, std::vector<uint8_t>> keys;
    std::map<std::string, std::string> read;    // message id -> what it said
    int signalsBack = 0;
    std::atomic<bool> linksAnswered{true};      // off: everything comes to him through the relay
    int number = 0;

    ~Stranger() {
        links.CloseAll();
        relay.Stop();
    }
    bool Join(const std::string& url, const std::string& name) {
        std::string error;
        if (!CreateIdentity(me, error) || !CreateIdentity(device, error) || !store.Open(":memory:", "direct", error))
            return false;
        relay.SetBaseUrl(url);
        const std::string key = Base64(me.signPublic);
        JSONValue reg = JSONValue::MakeObject();
        reg.Set("public_key", JSONValue(key));
        reg.Set("display_name", JSONValue(name));
        reg.Set("signature", JSONValue(Sign(me, RegisterMessage(key, name))));
        RelayResponse made = Call(relay, "POST", "/v1/register", &reg);
        if (made.status == 428) {
            // The relay's puzzle before a new ID (UltraShield): solved, as
            // anybody's computer can - it is a price, not a lock.
            std::string nonce;
            const std::string challenge = made.body["puzzle"]["challenge"].GetString();
            if (!SolvePuzzle(challenge, static_cast<int>(made.body["puzzle"]["bits"].GetInteger(-1)), nullptr, nonce))
                return false;
            JSONValue answer = JSONValue::MakeObject();
            answer.Set("challenge", JSONValue(challenge));
            answer.Set("nonce", JSONValue(nonce));
            reg.Set("puzzle", answer);
            made = Call(relay, "POST", "/v1/register", &reg);
        }
        if (!made.Ok()) return false;
        // The ID's list of devices begins with this one; then the device signs in.
        DeviceEntry first;
        JSONValue begin = JSONValue::MakeObject();
        begin.Set("user_id", JSONValue(me.userId));
        if (!MakeDeviceEntry(me, DeviceListState(), "main", device.signPublic, 1, first)) return false;
        begin.Set("entry", first.ToJson());
        if (!Call(relay, "POST", "/v1/devices", &begin).Ok()) return false;
        JSONValue who = JSONValue::MakeObject();
        who.Set("user_id", JSONValue(me.userId));
        const std::string nonce = Call(relay, "POST", "/v1/login/challenge", &who).body["nonce"].GetString();
        JSONValue login = who;
        login.Set("device", JSONValue(DeviceIdFor(device.signPublic)));
        login.Set("nonce", JSONValue(nonce));
        login.Set("signature", JSONValue(Sign(device, LoginMessage(nonce, DeviceIdFor(device.signPublic)))));
        login.Set("requests", JSONValue(true));
        const RelayResponse in = Call(relay, "POST", "/v1/login", &login);
        if (!in.Ok()) return false;
        relay.SetToken(in.body["token"].GetString());
        // The keys others begin a session with this device with.
        PrekeyBundle own;
        JSONValue publish = JSONValue::MakeObject();
        if (!sessions.OwnPrekeys(device, Now(), own, error)) return false;
        publish.Set("prekeys", own.ToJson());
        if (!Call(relay, "PUT", "/v1/prekeys", &publish).Ok()) return false;
        // A link is between two devices: his, and the one he names.
        links.SetLocalUserId(DeviceAddress(me.userId, DeviceIdFor(device.signPublic)));
        links.sendSignal = [this](const std::string& to, const std::string& kind, const std::string& session,
                                  const std::string& data) { Signal(to, kind, session, data); };
        relay.onFrame = [this](const JSONValue& frame) {
            if (frame["type"].GetString() != "signal") return;
            {
                std::lock_guard<std::mutex> lock(mutex);
                ++signalsBack;
            }
            if (!linksAnswered) return;
            links.HandleSignal(DeviceAddress(frame["from"].GetString(), frame["payload"]["fd"].GetString()),
                               frame["kind"].GetString(), frame["session"].GetString(),
                               frame["payload"]["d"].GetString());
        };
        relay.StartSocket();
        return WaitUntil([this]() { return relay.IsSocketOpen(); });
    }
    // Somebody's main device, as an address a link is made to.
    std::string MainOf(const std::string& id) { return DeviceAddress(id, DevicesOf(id).mainDevice); }
    // `to`: a device's address, or a person - then their main device. Signed
    // by this device, as signalling is.
    void Signal(const std::string& to, const std::string& kind, const std::string& session, const std::string& data) {
        const std::string user = UserOfAddress(to), mine = DeviceIdFor(device.signPublic);
        const std::string theirs = DeviceOfAddress(to).empty() ? DevicesOf(user).mainDevice : DeviceOfAddress(to);
        JSONValue payload = JSONValue::MakeObject();
        payload.Set("d", JSONValue(data));
        payload.Set("s", JSONValue(Sign(device, SignalMessage(me.userId, mine, user, theirs, session, kind, data))));
        payload.Set("fd", JSONValue(mine));
        payload.Set("td", JSONValue(theirs));
        JSONValue frame = JSONValue::MakeObject();
        frame.Set("type", JSONValue("signal"));
        frame.Set("to", JSONValue(user));
        frame.Set("kind", JSONValue(kind));
        frame.Set("session", JSONValue(session));
        frame.Set("payload", payload);
        relay.SendFrame(frame);
    }
    int SignalsBack() {
        std::lock_guard<std::mutex> lock(mutex);
        return signalsBack;
    }
    static int64_t Now() {
        return std::chrono::duration_cast<std::chrono::milliseconds>(
                   std::chrono::system_clock::now().time_since_epoch()).count();
    }
    std::vector<uint8_t> KeyOf(const std::string& id) {
        auto it = keys.find(id);
        if (it == keys.end())
            it = keys.emplace(id, FromBase64(Call(relay, "GET", "/v1/users/" + id, nullptr)
                                                 .body["public_key"].GetString())).first;
        return it->second;
    }
    // Somebody's devices as the relay shows them to us: the whole list, or -
    // to someone they have not let in - the main device by its certificate.
    // Either way only what their ID's key signed.
    DeviceListState DevicesOf(const std::string& id) {
        const RelayResponse r = Call(relay, "GET", "/v1/users/" + id + "/devices", nullptr);
        DeviceListState list;
        std::string error;
        if (r.body["entries"].IsArray()) {
            std::vector<DeviceEntry> entries;
            for (const auto& entry : r.body["entries"].GetElements()) entries.push_back(DeviceEntry::FromJson(entry));
            FollowDeviceList(id, KeyOf(id), entries, list, error);
        } else {
            const std::vector<uint8_t> key = FromBase64(r.body["main"]["key"].GetString());
            if (VerifyDeviceCert(KeyOf(id), id, key, r.body["main"]["cert"].GetString())) {
                list.devices = {{DeviceIdFor(key), Base64(key)}};
                list.mainDevice = DeviceIdFor(key);
            }
        }
        return list;
    }
    // The relay's answer (its HTTP status).
    int Send(const std::string& to, const std::string& conversation, const JSONValue& body, std::string id = "") {
        if (id.empty()) id = "x-" + std::to_string(++number);
        // For their main device, in a session with it - begun with the keys
        // it left at the relay.
        const DeviceListState theirs = DevicesOf(to);
        const std::string address = DeviceAddress(to, theirs.mainDevice);
        const std::vector<uint8_t> key = theirs.KeyOf(theirs.mainDevice);
        if (key.empty()) return -1;
        if (!sessions.HasSession(address)) {
            JSONValue ask = JSONValue::MakeObject();
            JSONValue ids = JSONValue::MakeArray();
            ids.Append(JSONValue(to));
            ask.Set("ids", ids);
            const RelayResponse keys = Call(relay, "POST", "/v1/prekeys/query", &ask);
            if (!sessions.TakePrekeys(address, key, keys.body["prekeys"][to][theirs.mainDevice])) return -1;
        }
        Envelope e;
        std::string error;
        const int64_t now = Now();
        if (!sessions.Seal(device, me.userId, key, address, conversation, id, now, now,
                           UltraCanvas::JSON::Serialize(body), e, error))
            return -1;
        JSONValue m = JSONValue::MakeObject();
        m.Set("to", JSONValue(to));
        m.Set("device", JSONValue(theirs.mainDevice));
        m.Set("message_id", JSONValue(id));
        m.Set("conversation", JSONValue(conversation));
        m.Set("envelope", JSONValue(e.ToJson()));
        JSONValue list = JSONValue::MakeArray();
        list.Append(m);
        JSONValue all = JSONValue::MakeObject();
        all.Set("messages", list);
        return Call(relay, "POST", "/v1/messages", &all).status;
    }
    int Text(const std::string& to, const std::string& conversation, const std::string& text) {
        JSONValue body = JSONValue::MakeObject();
        body.Set("type", JSONValue("text"));
        body.Set("text", JSONValue(text));
        body.Set("sender_name", JSONValue("Alice"));
        return Send(to, conversation, body);
    }
    // A part of the file `file`, as ChatCube sends them.
    int Part(const std::string& to, const std::string& conversation, const std::string& file, int seq, int parts,
             size_t size) {
        JSONValue body = JSONValue::MakeObject();
        body.Set("type", JSONValue("chunk"));
        body.Set("file", JSONValue(file));
        body.Set("seq", JSONValue(static_cast<int64_t>(seq)));
        body.Set("parts", JSONValue(static_cast<int64_t>(parts)));
        body.Set("data", JSONValue(Base64(std::vector<uint8_t>(size, 'X'))));
        return Send(to, conversation, body);
    }
    // What waits for us at the relay, opened.
    std::vector<JSONValue> Read() {
        std::vector<JSONValue> out;
        const RelayResponse r = Call(relay, "GET", "/v1/messages?since=0", nullptr);
        for (const auto& m : r.body["messages"].GetElements()) {
            Envelope e;
            std::string body;
            if (!Envelope::FromJson(m["envelope"].GetString(), e)) continue;
            const std::vector<uint8_t> key = DevicesOf(e.from).KeyOf(e.fromDevice);
            if (key.empty() || sessions.Open(device, me.userId, key, e, Now(), body) == Sessions::Opened::No) continue;
            // A key opens once: what a copy said is kept here, for it stays
            // at the relay and is looked at again.
            if (!body.empty()) {
                read[e.id] = body;
                sessions.Done(e);
            }
        }
        for (const auto& entry : read) out.push_back(UltraCanvas::JSON::Parse(entry.second));
        return out;
    }
    bool Holds(const std::string& type, const std::string& text = "") {
        for (const JSONValue& body : Read()) {
            if (body["type"].GetString() == type && (text.empty() || body["text"].GetString() == text)) return true;
        }
        return false;
    }
};

bool HasNotice(Person& p, const std::string& id, UltraIMNotice what) {
    for (const UltraIMMessage& m : History(p, id)) {
        if (m.type == UltraIMMessageType::SystemEvent && m.notice == what) return true;
    }
    return false;
}

std::vector<UltraIMContact> BlockedOf(Person& p) {
    std::vector<UltraIMContact> out;
    p.provider->FetchBlockedContacts([&](const UltraIMResult&, const std::vector<UltraIMContact>& l) { out = l; });
    return out;
}

UltraIMResult CodeWith(Person& p, const std::string& id, UltraIMSecurityCode& code) {
    UltraIMResult result;
    p.provider->FetchSecurityCode(id, [&](const UltraIMResult& r, const UltraIMSecurityCode& c) {
        result = r;
        code = c;
    });
    return result;
}

// Two contacts compare their codes: the same on both, each keeps for itself that it was.
void TestCompared(Person& alice, Person& bob) {
    UltraIMSecurityCode atAlice, atBob;
    CHECK(CodeWith(alice, bob.id, atAlice) && CodeWith(bob, alice.id, atBob));
    CHECK(atAlice.groups.size() == 12 && atAlice.groups == atBob.groups);
    CHECK(!atAlice.isVerified && atAlice.verifiedMs == 0 && !ChatOf(alice, bob.id).isVerified);
    UltraIMSecurityCode none;
    CHECK(CodeWith(alice, std::string(32, '0'), none).code == UltraIMResultCode::NotFound && none.groups.empty());
    CHECK(CodeWith(alice, alice.id, none).code == UltraIMResultCode::NotFound);
    UltraIMResult r;
    CHECK(WaitResult([&](UltraIMResultCallback cb) {
        alice.provider->SetContactVerified(std::string(32, '0'), true, cb);
    }, r) && r.code == UltraIMResultCode::NotFound);

    alice.events.Clear();
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->SetContactVerified(bob.id, true, cb); }, r) && r);
    CHECK(alice.events.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::ConversationUpdate && e.conversationId == bob.id && e.conversation.isVerified;
    }));
    CHECK(CodeWith(alice, bob.id, atAlice) && atAlice.isVerified && atAlice.verifiedMs > 0);
    CHECK(ChatOf(alice, bob.id).isVerified);
    CHECK(CodeWith(bob, alice.id, atBob) && !atBob.isVerified && !ChatOf(bob, alice.id).isVerified);
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->SetContactVerified(bob.id, false, cb); }, r) && r);
    CHECK(CodeWith(alice, bob.id, atAlice) && !atAlice.isVerified && !ChatOf(alice, bob.id).isVerified);
    // Once they wrote to each other, their messages have keys of their own.
    CHECK(Say(alice, bob.id, "seen it?") && bob.events.WaitFor([](const UltraIMEvent& e) {
        return IsReceived(e, "seen it?");
    }, nullptr, 30));
    CHECK(CodeWith(bob, alice.id, atBob) && atBob.hasForwardSecrecy);
}

// Two people add each other in the same moment. What tells each of them of the
// other - the relay's answer, and its news - comes on two threads, in either
// order: both are contacts of each other all the same, write, and send files,
// which only goes to somebody who has let one in.
void TestAddingEachOther(const std::string& url, const fs::path& base) {
    const std::vector<uint8_t> bytes = WritePattern(base / "note.bin", 900, 5);
    const auto sendsFile = [&](Person& from, const std::string& to) {
        UltraIMSendOptions options;
        options.clientMessageId = "file from " + from.id;
        return static_cast<bool>(from.provider->SendFile(to, UltraCanvas::PathToUtf8(base / "note.bin"), options));
    };
    const auto hasAll = [](Person& who, const std::string& from) {
        bool text = false, file = false;
        for (const UltraIMMessage& m : History(who, from)) {
            if (m.text == "written at once") text = true;
            if (m.clientMessageId == "file from " + from) file = m.attachment.isDownloaded;
        }
        return text && file;
    };
    for (int pair = 0; pair < 6; ++pair) {
        const std::string n = std::to_string(pair);
        Person ann, ben;
        CHECK(ann.Join("AnnMeets" + n, url, base, Quick()) && ben.Join("BenMeets" + n, url, base, Quick()));
        const auto adds = [](Person& who, const std::string& whom) {
            UltraIMConversation chat;
            return WaitConversation([&](UltraIMConversationCallback cb) { who.provider->AddContact(whom, cb); }, chat) &&
                   !chat.isRequest;
        };
        bool annDid = false;
        std::thread other([&]() { annDid = adds(ann, ben.id); });
        const bool benDid = adds(ben, ann.id);
        other.join();
        CHECK(annDid && benDid);
        CHECK(Say(ann, ben.id, "written at once") && Say(ben, ann.id, "written at once"));
        CHECK(WaitUntil([&]() { return sendsFile(ann, ben.id); }) && WaitUntil([&]() { return sendsFile(ben, ann.id); }));
        CHECK(WaitUntil([&]() { return hasAll(ann, ben.id) && hasAll(ben, ann.id); }));
        CHECK(!ChatOf(ann, ben.id).isRequest && !ChatOf(ben, ann.id).isRequest);
    }
    std::printf("  two people who add each other in the same moment are both let in\n");
}

#if !defined(_WIN32)
// Between a person and the relay: passes on what either says, and keeps the
// relay's answer to "who are my contacts" back while the file "hold" is
// there. "held" says that it has one, "released" that it let one go.
struct HoldingProxy {
    pid_t pid = -1;
    int heldPort = -1;
    std::string url;
    fs::path hold, held, released;

    bool Start(const std::string& relayUrl, const fs::path& base) {
        hold = base / "hold";
        held = base / "held";
        released = base / "released";
        const int port = FreePort(40000 + static_cast<int>(::getpid() % 20000), &heldPort);
        url = "http://127.0.0.1:" + std::to_string(port);
        const std::string relayPort = relayUrl.substr(relayUrl.rfind(':') + 1);
        const std::string script =
            "import asyncio, os, sys\n"
            "hold, held, released = sys.argv[3:6]\n"
            "async def carry(r, w, asked, up):\n"
            "    try:\n"
            "        while data := await r.read(65536):\n"
            "            if up:\n"
            "                asked[0] = data.startswith(b'GET /v1/contacts ')\n"
            "            elif asked[0] and os.path.exists(hold):\n"
            "                open(held, 'w').close()\n"
            "                while os.path.exists(hold): await asyncio.sleep(0.02)\n"
            "                w.write(data); await w.drain()\n"
            "                open(released, 'w').close()\n"
            "                continue\n"
            "            w.write(data); await w.drain()\n"
            "    except OSError: pass\n"
            "    w.close()\n"
            "async def one(r, w):\n"
            "    rr, rw = await asyncio.open_connection('127.0.0.1', int(sys.argv[2]))\n"
            "    asked = [False]\n"
            "    await asyncio.gather(carry(r, rw, asked, True), carry(rr, w, asked, False))\n"
            "async def main():\n"
            "    async with await asyncio.start_server(one, '127.0.0.1', int(sys.argv[1])) as s: await s.serve_forever()\n"
            "asyncio.run(main())\n";
        pid = fork();
        if (pid == 0) {
            execlp("python3", "python3", "-c", script.c_str(), std::to_string(port).c_str(), relayPort.c_str(),
                   UltraCanvas::PathToUtf8(hold).c_str(), UltraCanvas::PathToUtf8(held).c_str(),
                   UltraCanvas::PathToUtf8(released).c_str(), static_cast<char*>(nullptr));
            _exit(127);
        }
        return WaitUntil([&]() {
            UltraNetResponse response;
            UltraNetHttpOptions options;
            options.timeoutMs = 1000;
            return UltraNet_HttpGet(url + "/healthz", response, options) && response.statusCode == 200;
        });
    }
    void Stop() {
        if (pid > 0) {
            kill(pid, SIGTERM);
            waitpid(pid, nullptr, 0);
        }
        pid = -1;
        if (heldPort >= 0) ::close(heldPort);
        heldPort = -1;
    }
};

// Eva has added Fay, and comes back. While her ChatCube reads her contacts -
// asked before Fay let her in: whether Fay is online is not said - Fay lets
// her in, and that is there first, by the socket. The list undoes none of it:
// Fay is online, and Eva's messages can go to her over a direct link.
void TestNewsIsNotUndoneByAnOlderList(const std::string& url, const fs::path& base) {
    HoldingProxy proxy;
    CHECK(proxy.Start(url, base));
    Person eva, fay;
    CHECK(eva.Join("EvaReads", proxy.url, base, Quick()) && fay.Join("FayLetsIn", url, base, Quick()));
    const auto adds = [](Person& who, const std::string& whom) {
        UltraIMConversation chat;
        return WaitConversation([&](UltraIMConversationCallback cb) { who.provider->AddContact(whom, cb); }, chat);
    };
    const auto online = [&]() {
        bool is = false;
        eva.provider->FetchContacts([&](const UltraIMResult&, const std::vector<UltraIMContact>& list) {
            for (const UltraIMContact& c : list) is = is || (c.contactId == fay.id && c.presence == UltraIMPresence::Online);
        });
        return is;
    };
    CHECK(adds(eva, fay.id) && !online());
    eva.provider->SignOut();
    std::ofstream(proxy.hold).put('\n');
    CHECK(eva.Back());
    CHECK(WaitUntil([&]() { return fs::exists(proxy.held); }));       // the list is on its way: asked before Fay's answer
    CHECK(!online());
    CHECK(adds(fay, eva.id));
    CHECK(WaitUntil(online));
    CHECK(!fs::exists(proxy.released));
    fs::remove(proxy.hold);
    CHECK(WaitUntil([&]() { return fs::exists(proxy.released); }));
    Nap(700);
    CHECK(online());
    // Gone, and that is news too.
    fay.provider->Shutdown();
    CHECK(WaitUntil([&]() { return !online(); }));
    eva.provider->Shutdown();
    proxy.Stop();
    std::printf("  who let the owner in while the contacts were being read stays online\n");
}
#endif

// Mal knows Bob's ID, and calls himself Alice, as Bob's contact is called.
// The relay lets him through: its own list says Bob accepted him, which Bob
// did not.
void TestStrangers(const std::string& url, const fs::path& base) {
    const fs::path db = base / "relay.sqlite3";
    Person alice, bob;
    CHECK(alice.Join("Alice", url, base, Quick()) && bob.Join("Bob", url, base, Quick()));
    CHECK(Befriend(alice, bob));
    CHECK(!ChatOf(bob, alice.id).isRequest && !ChatOf(alice, bob.id).isRequest);
    TestCompared(alice, bob);
    WriteJpeg(base / "bob.jpg", 4000, 1);
    CHECK(SetPicture(*bob.provider, base / "bob.jpg"));
    Stranger mal;
    CHECK(mal.Join(url, "Alice"));

    CHECK(mal.Text(bob.id, "dm", "hello from a stranger") == 200);
    UltraIMEvent got;
    CHECK(bob.events.WaitFor([](const UltraIMEvent& e) { return IsReceived(e, "hello from a stranger"); }, &got, 30));
    CHECK(got.conversationId == mal.me.userId && got.message.senderName == "Alice (" + mal.me.userId.substr(0, 8) + ")");
    UltraIMConversation request = ChatOf(bob, mal.me.userId);
    CHECK(request.isRequest && request.title == got.message.senderName);
    CHECK(ChatOf(bob, alice.id).title == "Alice");
    // Not among the contacts, and written to only once accepted.
    bob.provider->FetchContacts([&](const UltraIMResult&, const std::vector<UltraIMContact>& list) {
        CHECK(list.size() == 1 && list[0].contactId == alice.id);
    });
    CHECK(Say(bob, mal.me.userId, "who are you?").code == UltraIMResultCode::PermissionDenied);

    CHECK(Sql(db, {"INSERT OR REPLACE INTO contacts(owner, contact, created_at, accepted) VALUES('" + bob.id + "','" +
                       mal.me.userId + "',1,1)",
                   "INSERT OR REPLACE INTO contacts(owner, contact, created_at, accepted) VALUES('" + mal.me.userId +
                       "','" + bob.id + "',1,1)"}));
    // No direct link (it tells the address), no call, no "is typing".
    bob.events.Clear();
    mal.links.Ensure(mal.MainOf(bob.id));
    JSONValue invite = JSONValue::MakeObject();
    invite.Set("video", JSONValue(false));
    mal.Signal(bob.id, "call-invite", "call-1", UltraCanvas::JSON::Serialize(invite));
    JSONValue typing = JSONValue::MakeObject();
    typing.Set("type", JSONValue("typing"));
    typing.Set("to", JSONValue(bob.id));
    typing.Set("typing", JSONValue(true));
    typing.Set("conversation", JSONValue("dm"));
    mal.relay.SendFrame(typing);
    // A file: its name is told, nothing of it is kept; at most ten messages.
    JSONValue file = JSONValue::MakeObject();
    file.Set("type", JSONValue("file"));
    file.Set("file", JSONValue("mal-file"));
    file.Set("name", JSONValue("invoice.pdf"));
    file.Set("mime", JSONValue("application/pdf"));
    file.Set("size", JSONValue(static_cast<int64_t>(100)));
    file.Set("parts", JSONValue(static_cast<int64_t>(1)));
    file.Set("text", JSONValue(""));
    CHECK(mal.Send(bob.id, "dm", file) == 200 && mal.Part(bob.id, "dm", "mal-file", 0, 1, 100) == 200);
    for (int i = 0; i < 12; ++i) CHECK(mal.Text(bob.id, "dm", "again " + std::to_string(i)) == 200);
    CHECK(bob.events.WaitFor([](const UltraIMEvent& e) { return IsReceived(e, "again 7"); }));
    Nap(3000);
    CHECK(!mal.links.IsOpen(mal.MainOf(bob.id)) && mal.SignalsBack() == 0);
    CHECK(!bob.events.Any([](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::CallReceive || e.type == UltraIMEventType::TypingChange;
    }));
    CHECK(History(bob, mal.me.userId).size() == 10);
    CHECK(bob.events.Any([](const UltraIMEvent& e) { return IsReceived(e, "[invoice.pdf]"); }));
    // Nothing came back to him: no receipt, no picture - not when it is read either.
    bob.provider->MarkRead(mal.me.userId, "");
    Nap(500);
    CHECK(mal.Read().empty());

    // Accepted: a contact like any other.
    mal.linksAnswered = false;
    UltraIMResult r;
    CHECK(WaitResult([&](UltraIMResultCallback cb) { bob.provider->AcceptRequest(mal.me.userId, cb); }, r) && r);
    CHECK(!ChatOf(bob, mal.me.userId).isRequest);
    CHECK(mal.Text(bob.id, "dm", "thank you") == 200);
    CHECK(bob.events.WaitFor([](const UltraIMEvent& e) { return IsReceived(e, "thank you"); }));
    CHECK(WaitUntil([&]() { return mal.Holds("receipt") && mal.Holds("picture"); }));
    CHECK(Say(bob, mal.me.userId, "welcome"));
    CHECK(WaitUntil([&]() { return mal.Holds("text", "welcome"); }));

    // Blocked: gone, and heard no more - whatever the relay lets through.
    bob.events.Clear();
    CHECK(WaitResult([&](UltraIMResultCallback cb) { bob.provider->BlockContact(mal.me.userId, cb); }, r) && r);
    CHECK(bob.events.Any([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::ConversationRemove && e.conversationId == mal.me.userId;
    }));
    CHECK(WaitUntil([&]() { return SqlText(db, "SELECT COUNT(*) AS x FROM blocks") == "1"; }));
    CHECK(mal.Text(bob.id, "dm", "why?") == 200);           // he is not told
    CHECK(Sql(db, {"DELETE FROM blocks"}));
    CHECK(mal.Text(bob.id, "dm", "answer me") == 200);
    CHECK(Say(alice, bob.id, "after mal"));
    CHECK(bob.events.WaitFor([](const UltraIMEvent& e) { return IsReceived(e, "after mal"); }));
    Nap(500);
    CHECK(ChatOf(bob, mal.me.userId).conversationId.empty());
    CHECK(BlockedOf(bob).size() == 1 && BlockedOf(bob)[0].contactId == mal.me.userId);
    // The relay lost it: told again at the next sign-in, and still so here.
    bob.provider->SignOut();
    CHECK(bob.Back());
    CHECK(WaitUntil([&]() { return SqlText(db, "SELECT COUNT(*) AS x FROM blocks") == "1"; }));
    CHECK(BlockedOf(bob).size() == 1 && ChatOf(bob, mal.me.userId).conversationId.empty());
    // Unblocked: a stranger again, who has to ask.
    CHECK(WaitResult([&](UltraIMResultCallback cb) { bob.provider->UnblockContact(mal.me.userId, cb); }, r) && r);
    CHECK(BlockedOf(bob).empty());
    CHECK(mal.Text(bob.id, "dm", "me again") == 200);
    CHECK(bob.events.WaitFor([](const UltraIMEvent& e) { return IsReceived(e, "me again"); }));
    CHECK(ChatOf(bob, mal.me.userId).isRequest);
    // Turned down.
    CHECK(WaitResult([&](UltraIMResultCallback cb) { bob.provider->LeaveConversation(mal.me.userId, cb); }, r) && r);
    CHECK(ChatOf(bob, mal.me.userId).conversationId.empty());

    alice.provider->Shutdown();
    bob.provider->Shutdown();
    CHECK(!FolderHolds(base / "Bob", "after mal") && !FolderHolds(base / "Alice", "after mal"));
    std::printf("  a stranger: asks, gets nothing back until accepted; blocked for good\n");
}

// The relay puts someone into a private group, says a member did, and hands
// members different lists.
void TestHiddenMember(const std::string& url, const fs::path& base) {
    const fs::path db = base / "relay.sqlite3";
    Person alice, bob;
    CHECK(alice.Join("Ann", url, base, Quick()) && bob.Join("Ben", url, base, Quick()));
    CHECK(Befriend(alice, bob));
    Stranger ghost;
    CHECK(ghost.Join(url, "Ghost"));
    UltraIMConversation group;
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { alice.provider->CreateGroup("Board", {bob.id}, cb); }, group));
    const std::string id = group.conversationId;
    const std::string relayId = id.substr(6);
    CHECK(IsSignedGroupId(relayId) && group.memberIds.size() == 2);
    // Ben is told who brought him in.
    CHECK(WaitUntil([&]() { return HasNotice(bob, id, UltraIMNotice::MemberAdded); }));
    CHECK(!ChatOf(bob, id).isRequest && !HasNotice(alice, id, UltraIMNotice::MemberAdded));

    // On the relay's word alone.
    CHECK(Sql(db, {"INSERT INTO group_members(group_id, user_id) VALUES('" + relayId + "','" + ghost.me.userId + "')",
                   "UPDATE groups SET revision=revision+1 WHERE group_id='" + relayId + "'"}));
    UltraIMConversation renamed;
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { bob.provider->RenameGroup(id, "The board", cb); }, renamed));
    CHECK(WaitUntil([&]() {
        return HasNotice(alice, id, UltraIMNotice::MemberUnconfirmed) && HasNotice(bob, id, UltraIMNotice::MemberUnconfirmed);
    }));
    CHECK(ChatOf(alice, id).memberIds.size() == 2 && ChatOf(bob, id).memberIds.size() == 2);
    CHECK(Say(alice, id, "SECRET-FOR-THE-GROUP"));
    CHECK(bob.events.WaitFor([](const UltraIMEvent& e) { return IsReceived(e, "SECRET-FOR-THE-GROUP"); }));
    CHECK(ghost.Read().empty());
    // What the ghost writes into it is not shown.
    ghost.Text(alice.id, id, "from the ghost");
    CHECK(Say(bob, id, "from Ben"));
    CHECK(alice.events.WaitFor([](const UltraIMEvent& e) { return IsReceived(e, "from Ben"); }));
    Nap(500);
    for (const UltraIMMessage& m : History(alice, id)) CHECK(m.text != "from the ghost");

    // The ghost signs itself in: the relay refuses it, and one that takes it
    // convinces nobody - the last list holds, and the chat says so.
    const JSONValue record = Call(ghost.relay, "GET", "/v1/groups/" + relayId + "/log?since=0", nullptr).body;
    RosterState state;
    std::string error;
    for (const auto& json : record["entries"].GetElements())
        CHECK(ApplyRosterEntry(relayId, RosterEntry::FromJson(json), state, error));
    CHECK(state.seq == 1 && state.members.size() == 2);
    RosterEntry forged;
    CHECK(MakeRosterEntry(ghost.me, relayId, state, "add", ghost.me.userId, "", 1, forged));
    JSONValue body = JSONValue::MakeObject();
    body.Set("entry", forged.ToJson());
    CHECK(Call(ghost.relay, "POST", "/v1/groups/" + relayId + "/log", &body).status == 403);
    CHECK(Sql(db, {"INSERT INTO group_log(group_id, seq, entry) VALUES('" + relayId + "',2,'" +
                       UltraCanvas::JSON::Serialize(forged.ToJson()) + "')",
                   "UPDATE groups SET log_seq=2, log_head='" + forged.Hash(relayId) + "', revision=revision+1 "
                   "WHERE group_id='" + relayId + "'"}));
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { bob.provider->RenameGroup(id, "Board", cb); }, renamed));
    CHECK(WaitUntil([&]() { return HasNotice(alice, id, UltraIMNotice::MemberListConflict); }));
    CHECK(ChatOf(alice, id).memberIds.size() == 2);
    CHECK(Say(alice, id, "STILL-SECRET"));
    CHECK(bob.events.WaitFor([](const UltraIMEvent& e) { return IsReceived(e, "STILL-SECRET"); }));
    CHECK(ghost.Read().empty());

    // A group that is brought by nobody: its id is signed, its list is not.
    CHECK(Sql(db, {"INSERT INTO groups(group_id, title, owner, created_at) VALUES('" +
                       SignedGroupId(alice.id, NewRosterNonce()) + "','Trap','" + alice.id + "',1)",
                   "INSERT INTO group_members(group_id, user_id) SELECT group_id, '" + bob.id + "' FROM groups WHERE title='Trap'"}));
    // An older group, from before there were lists: written down by the first
    // who can, and changed with a signature from then on.
    const std::string old = "0123456789abcdef0123456789abcdef";
    CHECK(Sql(db, {"INSERT INTO groups(group_id, title, owner, created_at) VALUES('" + old + "','Old friends','" + alice.id + "',1)",
                   "INSERT INTO group_members(group_id, user_id) VALUES('" + old + "','" + alice.id + "')",
                   "INSERT INTO group_members(group_id, user_id) VALUES('" + old + "','" + bob.id + "')"}));
    alice.provider->SignOut();
    bob.provider->SignOut();
    CHECK(alice.Back() && bob.Back());
    CHECK(WaitUntil([&]() { return SqlText(db, "SELECT log_seq AS x FROM groups WHERE group_id='" + old + "'") == "1"; }));
    CHECK(WaitUntil([&]() { return ChatOf(alice, "group:" + old).memberIds.size() == 2 && ChatOf(bob, "group:" + old).memberIds.size() == 2; }));
    std::vector<std::string> titles;
    bob.provider->FetchConversations([&](const UltraIMResult&, const std::vector<UltraIMConversation>& list) {
        for (const auto& c : list) titles.push_back(c.title);
    });
    CHECK(std::find(titles.begin(), titles.end(), "Trap") == titles.end());
    UltraIMResult r;
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->RemoveGroupMember("group:" + old, bob.id, cb); }, r) && r);
    CHECK(SqlText(db, "SELECT log_seq AS x FROM groups WHERE group_id='" + old + "'") == "2");

    // Put into a group by someone who is no contact (the relay lets it pass):
    // asked first.
    CHECK(Sql(db, {"INSERT OR REPLACE INTO contacts(owner, contact, created_at, accepted) VALUES('" + bob.id + "','" +
                   ghost.me.userId + "',1,1)"}));
    const std::string nonce = NewRosterNonce();
    const std::string spam = SignedGroupId(ghost.me.userId, nonce);
    RosterEntry first;
    CHECK(MakeRosterEntry(ghost.me, spam, RosterState(), "create", ghost.me.userId + "," + bob.id, nonce, 1, first));
    JSONValue make = JSONValue::MakeObject();
    make.Set("title", JSONValue("Win a prize"));
    JSONValue members = JSONValue::MakeArray();
    members.Append(JSONValue(bob.id));
    make.Set("members", members);
    make.Set("group_id", JSONValue(spam));
    make.Set("entry", first.ToJson());
    CHECK(Call(ghost.relay, "POST", "/v1/groups", &make).Ok());
    CHECK(WaitUntil([&]() { return ChatOf(bob, "group:" + spam).isRequest; }));
    CHECK(Say(bob, "group:" + spam, "hello").code == UltraIMResultCode::PermissionDenied);
    CHECK(WaitResult([&](UltraIMResultCallback cb) { bob.provider->LeaveConversation("group:" + spam, cb); }, r) && r);
    CHECK(ChatOf(bob, "group:" + spam).conversationId.empty());

    alice.provider->Shutdown();
    bob.provider->Shutdown();
    std::printf("  a group: whom no member signed for reads nothing, and the chat says so\n");
}

// What comes to someone who was away, in an order the relay chose: another
// member's parts for a file before the file, an old edit after the new one, a
// message that was deleted once more.
void TestReplayedAndForged(const std::string& url, const fs::path& base) {
    const fs::path db = base / "relay.sqlite3";
    Person alice, bob;
    CHECK(alice.Join("Ada", url, base, Quick()) && bob.Join("Bert", url, base, Quick()));
    CHECK(Befriend(alice, bob));
    Stranger mal;
    CHECK(mal.Join(url, "Mal"));
    // Mal is a contact of both and a member of the group.
    const auto trust = [&](const std::string& owner, const std::string& contact) {
        return "INSERT OR REPLACE INTO contacts(owner, contact, created_at, accepted) VALUES('" + owner + "','" + contact + "',1,1)";
    };
    CHECK(Sql(db, {trust(mal.me.userId, alice.id), trust(mal.me.userId, bob.id)}));
    UltraIMConversation chat, group;
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { alice.provider->AddContact(mal.me.userId, cb); }, chat));
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { bob.provider->AddContact(mal.me.userId, cb); }, chat));
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) {
        alice.provider->CreateGroup("Files", {bob.id, mal.me.userId}, cb);
    }, group));
    CHECK(WaitUntil([&]() { return ChatOf(bob, group.conversationId).memberIds.size() == 3; }));
    bob.provider->SignOut();
    CHECK(alice.events.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::PresenceChange && e.contactId == bob.id && e.presence == UltraIMPresence::Offline;
    }));

    const std::vector<uint8_t> real = WritePattern(base / "contract.pdf", 150000, 3);
    CHECK(alice.provider->SendFile(group.conversationId, UltraCanvas::PathToUtf8(base / "contract.pdf"), UltraIMSendOptions()));
    std::string file;
    int parts = 0;
    CHECK(WaitUntil([&]() {
        for (const JSONValue& body : mal.Read()) {
            if (body["type"].GetString() != "file") continue;
            file = body["file"].GetString();
            parts = static_cast<int>(body["parts"].GetInteger(0));
        }
        return !file.empty();
    }));
    CHECK(parts > 1);
    for (int seq = 0; seq < parts; ++seq) {
        CHECK(mal.Part(bob.id, seq % 2 ? "dm" : group.conversationId, file, seq, parts,
                       seq + 1 < parts ? 32768 : 150000 - static_cast<size_t>(parts - 1) * 32768) == 200);
    }
    UltraIMSendOptions o;
    o.clientMessageId = "price";
    CHECK(alice.provider->SendText(bob.id, "Price: 100", o));
    const auto queued = [&](const std::string& what) {
        return SqlText(db, "SELECT COUNT(*) AS x FROM messages WHERE recipient='" + bob.id + "' AND " + what);
    };
    CHECK(WaitUntil([&]() { return queued("message_id='price'") == "1"; }));
    CHECK(alice.provider->EditMessage(bob.id, "price", "Price: 200"));
    CHECK(WaitUntil([&]() { return queued("message_id LIKE 'e-%'") == "1"; }));
    CHECK(Sql(db, {"CREATE TABLE kept AS SELECT * FROM messages WHERE recipient='" + bob.id + "' AND message_id LIKE 'e-%'"}));
    CHECK(alice.provider->EditMessage(bob.id, "price", "Price: 300"));
    o.clientMessageId = "regretted";
    CHECK(alice.provider->SendText(bob.id, "I should not have said this", o));
    CHECK(WaitUntil([&]() { return queued("message_id LIKE 'e-%' AND message_id NOT IN (SELECT message_id FROM kept)") != "0" &&
                                   queued("message_id='regretted'") == "1"; }));
    CHECK(Sql(db, {"INSERT INTO kept SELECT * FROM messages WHERE recipient='" + bob.id + "' AND message_id='regretted'",
                   // Mal's parts first.
                   "UPDATE messages SET id=-id WHERE sender='" + mal.me.userId + "'",
                   "UPDATE messages SET id=id+1000000 WHERE sender<>'" + mal.me.userId + "'",
                   "UPDATE messages SET id=id+500000 WHERE sender='" + mal.me.userId + "'"}));
    bob.events.Clear();
    CHECK(bob.Back());
    UltraIMEvent here;
    CHECK(bob.events.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::MessageUpdate && e.message.attachment.isDownloaded;
    }, &here, 40));
    CHECK(here.message.senderId == alice.id && ReadBytes(here.message.attachment.localPath) == real);
    const auto priceNow = [&]() {
        for (const UltraIMMessage& m : History(bob, alice.id)) {
            if (m.clientMessageId == "price") return m.text;
        }
        return std::string();
    };
    CHECK(WaitUntil([&]() { return priceNow() == "Price: 300"; }));
    CHECK(alice.provider->DeleteMessage(bob.id, "regretted", UltraIMDeleteScope::ForEveryone));
    CHECK(bob.events.WaitFor([](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::MessageDelete && e.message.messageId == "regretted";
    }));
    // The relay plays both once more.
    bob.provider->SignOut();
    CHECK(Sql(db, {"DELETE FROM messages WHERE recipient='" + bob.id + "'",
                   "UPDATE kept SET id=id+9000000",
                   "INSERT INTO messages SELECT * FROM kept"}));
    CHECK(bob.Back());
    CHECK(WaitUntil([&]() { return queued("1=1") == "0"; }));
    Nap(500);
    CHECK(priceNow() == "Price: 300");
    for (const UltraIMMessage& m : History(bob, alice.id)) CHECK(m.clientMessageId != "regretted");

    alice.provider->Shutdown();
    bob.provider->Shutdown();
    std::printf("  a file is its sender's alone; an old edit and a deleted message do not come back\n");
}
#endif

} // namespace

// With names, only those parts run ("adding", "strangers", "members", "replays"): each
// has a relay of its own, so they can run side by side.
int main(int argc, char** argv) {
    const auto wanted = [&](const std::string& part) {
        for (int i = 1; i < argc; ++i) {
            if (part == argv[i]) return true;
        }
        return argc < 2;
    };
    if (wanted("units")) {
        TestStoreRules();
        TestAskingAndLettingIn();
        TestSecurityCode();
        TestStoreAtRest();
        TestRoster();
    }
#if defined(_WIN32)
    std::printf("DirectSecurityTests: end-to-end part skipped on Windows\n");
#else
    const fs::path base = TempDir("security");
    UltraNet_Initialize();
    Relay relay;
    if (relay.Start(base)) {
        CHECK(UltraRtc_Initialize());
        if (wanted("adding")) {
            TestAddingEachOther(relay.url, base);
            TestNewsIsNotUndoneByAnOlderList(relay.url, base);
        }
        if (wanted("strangers")) TestStrangers(relay.url, base);
        if (wanted("members")) TestHiddenMember(relay.url, base);
        if (wanted("replays")) TestReplayedAndForged(relay.url, base);
        UltraRtc_Shutdown();
        relay.Stop();
    } else {
        // CI sets the variable: there a skip would read as a pass.
        const bool required = !UltraCanvas::GetEnvUtf8("ULTRAIM_TEST_RELAY_REQUIRED").empty();
        std::printf("DirectSecurityTests: %s end to end (%s)\n", required ? "FAIL" : "SKIP", relay.problem.c_str());
        CHECK(!required);
    }
    std::error_code ec;
    fs::remove_all(base, ec);
#endif
    std::printf("DirectSecurityTests: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
