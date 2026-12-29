// Tests/UltraIM/DirectLargeFileTests.cpp
// Files too large for the relay: how one is sealed on the disk, and its way
// from one ChatCube through a storage into another - with a network that
// breaks, a storage that refuses, a program that ends in between, and what
// everybody else gets to see of it. The storage is a folder here
// (FakeFileStore.h); the real one is in Tests/UltraCloud/test_ultraos.cpp.
// Parts, by name on the command line: units, relay, broken, deleted, group.
// Version: 0.2.1 - its caption changed while it is being stored, and across a restart
// Version: 0.2.0 - the key stays with the message, and goes with it
// Version: 0.1.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework

#include "DirectTestSupport.h"

#include "DirectCloudFiles.h"
#include "DirectFileSeal.h"
#include "DirectShared.h"
#include "FakeFileStore.h"

#include <algorithm>
#include <atomic>
#include <memory>

using UltraCanvas::JSONValue;

namespace {

std::string Utf8(const fs::path& path) { return UltraCanvas::PathToUtf8(path); }

bool WriteAll(const fs::path& path, const std::vector<uint8_t>& bytes) {
    std::FILE* f = UltraCanvas::OpenFileUtf8(Utf8(path), "wb");
    if (!f) return false;
    const bool ok = bytes.empty() || std::fwrite(bytes.data(), 1, bytes.size(), f) == bytes.size();
    return std::fclose(f) == 0 && ok;
}

// ============================================================================
// SEALING
// ============================================================================

void TestAFileIsSealedAndOpened() {
    const fs::path base = TempDir("seal");
    const std::string plain = Utf8(base / "plain"), sealed = Utf8(base / "sealed"), opened = Utf8(base / "opened");
    // None, one, and around the edges of a segment.
    for (const int64_t size : {int64_t{0}, int64_t{1}, kSealSegmentBytes - 1, kSealSegmentBytes, kSealSegmentBytes + 1,
                               3 * kSealSegmentBytes, 3 * kSealSegmentBytes + 77}) {
        const std::vector<uint8_t> bytes = WritePattern(base / "plain", static_cast<size_t>(size), 7);
        UltraCryptSecureBuffer key;
        int64_t read = -1, got = -1, heard = -1;
        CHECK(SealFile(plain, sealed, key, read, [&](int64_t done) { heard = done; return true; }) ==
              FileSealOutcome::Done);
        CHECK(read == size && key.GetSize() == kFileKeyBytes && (size == 0 || heard == size));
        const std::vector<uint8_t> there = ReadBytes(sealed);
        CHECK(static_cast<int64_t>(there.size()) == SealedFileSize(size));
        if (size >= 64)
            CHECK(std::search(there.begin(), there.end(), bytes.begin(), bytes.begin() + 64) == there.end());
        CHECK(OpenSealedFile(sealed, opened, key, got) == FileSealOutcome::Done);
        CHECK(got == size && ReadBytes(opened) == bytes);
    }
    // The same file twice: another key, and nothing of it the same.
    UltraCryptSecureBuffer one, two;
    int64_t read = 0;
    WritePattern(base / "plain", 5000, 7);
    CHECK(SealFile(plain, sealed, one, read) == FileSealOutcome::Done);
    const std::vector<uint8_t> first = ReadBytes(sealed);
    CHECK(SealFile(plain, sealed, two, read) == FileSealOutcome::Done);
    CHECK(first != ReadBytes(sealed));
    std::error_code ec;
    fs::remove_all(base, ec);
}

void TestWhatIsNotTheFileDoesNotOpen() {
    const fs::path base = TempDir("sealbad");
    const std::string plain = Utf8(base / "plain"), sealed = Utf8(base / "sealed"), opened = Utf8(base / "opened");
    constexpr int64_t kSegment = kSealSegmentBytes + 16;
    WritePattern(base / "plain", static_cast<size_t>(4 * kSealSegmentBytes + 500), 3);
    UltraCryptSecureBuffer key;
    int64_t read = 0, got = 0;
    CHECK(SealFile(plain, sealed, key, read) == FileSealOutcome::Done);
    const std::vector<uint8_t> good = ReadBytes(sealed);

    const auto opens = [&](const std::vector<uint8_t>& bytes, const UltraCryptSecureBuffer& with) {
        WriteAll(base / "sealed", bytes);
        const FileSealOutcome outcome = OpenSealedFile(sealed, opened, with, got);
        // Not a byte of what did not open is left to be used.
        if (outcome != FileSealOutcome::Done) CHECK(!fs::exists(base / "opened"));
        return outcome;
    };
    std::vector<uint8_t> bad = good;
    CHECK(opens(good, key) == FileSealOutcome::Done);
    fs::remove(base / "opened");
    // One bit, in the first segment, in the last, and in a tag.
    for (const size_t at : {size_t{100}, good.size() - 20, good.size() - 1, static_cast<size_t>(kSegment) - 1}) {
        bad = good;
        bad[at] ^= 1;
        CHECK(opens(bad, key) == FileSealOutcome::NotIt);
    }
    // Two segments changed over; one twice.
    bad = good;
    std::swap_ranges(bad.begin(), bad.begin() + kSegment, bad.begin() + kSegment);
    CHECK(opens(bad, key) == FileSealOutcome::NotIt);
    bad = good;
    std::copy(good.begin(), good.begin() + kSegment, bad.begin() + kSegment);
    CHECK(opens(bad, key) == FileSealOutcome::NotIt);
    // The end cut off: in a segment, and between two, where every segment
    // that is left is a good one.
    CHECK(opens(std::vector<uint8_t>(good.begin(), good.end() - 1), key) == FileSealOutcome::NotIt);
    CHECK(opens(std::vector<uint8_t>(good.begin(), good.begin() + 4 * kSegment), key) == FileSealOutcome::NotIt);
    CHECK(opens(std::vector<uint8_t>(good.begin(), good.begin() + kSegment), key) == FileSealOutcome::NotIt);
    CHECK(opens({}, key) == FileSealOutcome::NotIt);
    // Something after the end.
    bad = good;
    bad.push_back(0);
    CHECK(opens(bad, key) == FileSealOutcome::NotIt);
    bad = good;
    bad.insert(bad.end(), good.begin(), good.begin() + kSegment);
    CHECK(opens(bad, key) == FileSealOutcome::NotIt);
    // Another key.
    std::vector<uint8_t> other(key.Data(), key.Data() + key.GetSize());
    other[31] ^= 0x80;
    CHECK(opens(good, UltraCryptSecureBuffer(other.data(), other.size())) == FileSealOutcome::NotIt);
    CHECK(opens(good, UltraCryptSecureBuffer()) == FileSealOutcome::NotIt);

    // Stopped, and what cannot be read or written: no half of anything is left.
    WriteAll(base / "sealed", good);
    CHECK(OpenSealedFile(sealed, opened, key, got, [](int64_t) { return false; }) == FileSealOutcome::Stopped);
    CHECK(!fs::exists(base / "opened"));
    UltraCryptSecureBuffer another;
    CHECK(SealFile(plain, Utf8(base / "stopped"), another, read, [](int64_t) { return false; }) ==
          FileSealOutcome::Stopped);
    CHECK(!fs::exists(base / "stopped"));
    CHECK(SealFile(Utf8(base / "none"), Utf8(base / "x"), another, read) == FileSealOutcome::CannotRead);
    CHECK(SealFile(plain, Utf8(base / "no" / "folder"), another, read) == FileSealOutcome::CannotWrite);
    CHECK(OpenSealedFile(Utf8(base / "none"), opened, key, got) == FileSealOutcome::CannotRead);
    // Only what was put there by the tests: nothing half done beside it.
    size_t files = 0;
    for (const auto& entry : fs::directory_iterator(base)) files += entry.is_regular_file() ? 1 : 0;
    CHECK(files == 2);
    std::error_code ec;
    fs::remove_all(base, ec);
}

void TestWhatAMessageSaysOfAFile() {
    StoredCloudFile file;
    file.store = "ultraos";
    file.share = "word";
    file.key = Base64(std::vector<uint8_t>(kFileKeyBytes, 5));
    file.sealedBytes = SealedFileSize(100 * kMiB);
    StoredCloudFile back;
    CHECK(CloudFromJson(CloudToJson(file), 100 * kMiB, back));
    CHECK(back.store == file.store && back.share == file.share && back.key == file.key &&
          back.sealedBytes == file.sealedBytes);
    // Sizes that do not belong together, and what is not whole or not known.
    CHECK(!CloudFromJson(CloudToJson(file), 100 * kMiB - 1, back));
    CHECK(!CloudFromJson(CloudToJson(file), -1, back));
    const auto refused = [&](const char* name, const JSONValue& value) {
        JSONValue json = CloudToJson(file);
        json.Set(name, value);
        return !CloudFromJson(json, 100 * kMiB, back);
    };
    CHECK(refused("alg", JSONValue("something-newer")) && refused("key", JSONValue("AAAA")) &&
          refused("key", JSONValue("")) && refused("share", JSONValue("")) && refused("store", JSONValue("")) &&
          refused("share", JSONValue(std::string(513, 'x'))) && refused("size", JSONValue(int64_t{5})) &&
          refused("size", JSONValue("5")));
    CHECK(!CloudFromJson(JSONValue(), 100 * kMiB, back) && !CloudFromJson(JSONValue("x"), 100 * kMiB, back));
    // More than a storage holds in one file.
    file.sealedBytes = SealedFileSize(kMaxCloudFileBytes + 1);
    CHECK(!CloudFromJson(CloudToJson(file), kMaxCloudFileBytes + 1, back));
}

#if !defined(_WIN32)

// The key to a file stays with its message, for another of the owner's
// devices - and goes with it.
void TestTheKeyStaysWithTheMessage() {
    const fs::path base = TempDir("large-key");
    const auto storage = std::make_shared<FakeStorage>(base / "storage");
    UltraIM_SetFileStore(storage);
    Store store;
    std::string error;
    CHECK(store.Open(":memory:", "direct", error));
    const std::vector<uint8_t> film = WritePattern(base / "film.bin", static_cast<size_t>(22 * kMiB), 8);
    CloudFiles files(store);
    std::atomic<int> fetched{0}, left{0};
    CloudFiles::Hooks hooks;
    hooks.onStored = [&](const StoredCloudFile&) { ++left; return UltraIMResult::Ok(); };
    hooks.placeFor = [&](const StoredCloudFile& file) { return Utf8(base / ("got-" + file.fileId)); };
    hooks.onFetched = [&](const StoredCloudFile&, const std::string&) { ++fetched; };
    files.Start(Utf8(base / "cloud"), std::move(hooks), 20);
    const auto add = [&](const char* id, bool own, const StoredCloudFile& from, CloudFileState state,
                         const char* chat = "chat") {
        UltraIMMessage m;
        m.conversationId = chat;
        m.clientMessageId = id;
        m.senderId = own ? "me" : "bob";
        m.isOwn = own;
        m.type = UltraIMMessageType::File;
        m.attachment.remoteUrl = std::string("file-") + id;
        m.attachment.fileSizeBytes = static_cast<int64_t>(film.size());
        m.attachment.localPath = own ? Utf8(base / "film.bin") : std::string();
        CHECK(store.AddMessage(m));
        StoredCloudFile file = from;
        file.sender = m.senderId;
        file.fileId = m.attachment.remoteUrl;
        file.conversationId = m.conversationId;
        file.clientId = m.clientMessageId;
        file.state = state;
        CHECK(files.Add(file));
    };
    // Sent: where it is, is known once its message left, and not before.
    StoredCloudFile where, now;
    storage->hold = true;
    add("1", true, StoredCloudFile(), CloudFileState::ToStore);
    CHECK(WaitUntil([&]() { return storage->held.load(); }));
    CHECK(!files.WhereIs("me", "file-1", where));
    storage->hold = false;
    CHECK(WaitUntil([&]() { return files.WhereIs("me", "file-1", where); }) && left == 1);
    CHECK(where.state == CloudFileState::Sent && where.draft.empty() &&
          FromBase64(where.key).size() == kFileKeyBytes && where.share == "word-for-file-1");
    // Another device's row of it: known before it is fetched, and after.
    add("2", false, where, CloudFileState::ThereForUs);
    CHECK(files.WhereIs("bob", "file-2", now) && now.key == where.key && now.share == where.share);
    CHECK(files.Fetch("bob", "file-2") && WaitUntil([&]() { return fetched == 1; }));
    CHECK(ReadBytes(Utf8(base / "got-file-2")) == film);
    CHECK(files.WhereIs("bob", "file-2", now) && now.state == CloudFileState::Sent && now.key == where.key);
    // Asked for again - it was here, and its message never heard of it.
    CHECK(files.Fetch("bob", "file-2") && WaitUntil([&]() { return fetched == 2; }));
    // A record from before the key was kept: not known how to open it, and nobody waits for it.
    StoredCloudFile old = where;
    old.key.clear();
    add("3", false, old, CloudFileState::Sent);
    CHECK(!files.WhereIs("bob", "file-3", now) && !files.Fetch("bob", "file-3"));
    // The whole chat deleted while its file is being fetched: neither the key stays nor the file - whether what
    // comes in the end is the file, or is not.
    for (const bool comes : {true, false}) {
        const std::string id = comes ? "4" : "5";
        StoredCloudFile file = where;
        if (!comes) file.key = Base64(std::vector<uint8_t>(kFileKeyBytes, 1));
        add(id.c_str(), false, file, CloudFileState::ThereForUs, "other chat");
        storage->hold = true;
        CHECK(files.Fetch("bob", "file-" + id) && WaitUntil([&]() { return storage->held.load(); }));
        store.RemoveConversation("other chat");
        storage->hold = false;
        CHECK(WaitUntil([&]() { return !store.GetCloudFile("bob", "file-" + id, now); }, 5));
        Nap(100);
        CHECK(!fs::exists(base / ("got-file-" + id)) && fetched == 2);
    }
    CHECK(files.WhereIs("bob", "file-2", now));     // (another chat's stay)
    // Its message deleted here: nothing of it stays. For everyone: the key goes at once, the rest with the file.
    files.MessageGone("bob", "file-2", false);
    CHECK(!store.GetCloudFile("bob", "file-2", now));
    storage->signedIn = false;
    files.MessageGone("me", "file-1", true);
    CHECK(!files.WhereIs("me", "file-1", now));
    CHECK(store.GetCloudFile("me", "file-1", now) && now.state == CloudFileState::ToRemove && now.key.empty());
    storage->signedIn = true;
    CHECK(WaitUntil([&]() { return !store.GetCloudFile("me", "file-1", now) && storage->Files().empty(); }));
    files.Stop();
    UltraIM_SetFileStore(nullptr);
    std::error_code ec;
    fs::remove_all(base, ec);
}

ProviderTimings Fast() {
    ProviderTimings t = Quick();
    t.storageRetryMs = 50;
    return t;
}

// (As a video: a file that is only a file goes without a caption.)
UltraIMResult SendFile(Person& from, const std::string& to, const fs::path& path, const std::string& caption,
                       std::string* id = nullptr, bool asPicture = false) {
    UltraIMSendOptions o;
    o.clientMessageId = UltraIM_NewClientMessageId();
    if (id) *id = o.clientMessageId;
    return asPicture ? from.provider->SendImage(to, Utf8(path), caption, o)
                     : from.provider->SendVideo(to, Utf8(path), caption, o);
}

bool Message(Person& p, const std::string& chat, const std::string& id, UltraIMMessage& out) {
    for (const UltraIMMessage& m : History(p, chat)) {
        if (m.clientMessageId == id) {
            out = m;
            return true;
        }
    }
    return false;
}

bool Arrives(Person& p, const std::string& chat, const std::string& id, UltraIMMessage& out, int seconds = 20) {
    return WaitUntil([&]() { return Message(p, chat, id, out); }, seconds);
}

bool Holds(const std::vector<uint8_t>& bytes, const std::string& what) {
    return std::search(bytes.begin(), bytes.end(), what.begin(), what.end()) != bytes.end();
}

bool SealedLeft(const fs::path& base, const std::string& name) {
    const fs::path folder = base / name / name / "cloud";
    std::error_code ec;
    return fs::exists(folder, ec) && !fs::is_empty(folder, ec);
}

// Again signed in, in a new process as far as the provider can tell.
bool Restart(Person& p, const std::string& name, const fs::path& base) {
    p.provider->Shutdown();
    p.provider = std::make_unique<DirectProvider>(name);
    p.provider->SetTimings(Fast());
    UltraIMConfig config;
    config.dataDirectory = Utf8(base / name);
    return p.provider->Initialize(config, p.events.Sink()) && p.Back();
}

// ============================================================================
// FROM ONE TO THE OTHER
// ============================================================================

void TestALargeFileGoesThroughTheStorage(const std::string& url, const fs::path& base,
                                         const std::shared_ptr<FakeStorage>& storage) {
    std::printf("  a file too large for the relay goes through the storage\n");
    Person alice, bob;
    CHECK(alice.Join("BigAlice", url, base, Fast()) && bob.Join("BigBob", url, base, Fast()) && Befriend(alice, bob));
    const std::vector<uint8_t> film = WritePattern(base / "Urlaub größer.mp4", 65 * kMiB + 4711, 9);

    std::string id;
    const int64_t before = NowMs();
    CHECK(SendFile(alice, bob.id, base / "Urlaub größer.mp4", "the sea", &id));
    CHECK(NowMs() - before < 1500);         // the window does not wait for it
    UltraIMMessage hers, his;
    CHECK(Message(alice, bob.id, id, hers) && hers.attachment.isDownloaded && hers.isOwn &&
          hers.attachment.fileSizeBytes == static_cast<int64_t>(film.size()));
    CHECK(Arrives(bob, alice.id, id, his));
    CHECK(his.type == UltraIMMessageType::File || his.type == UltraIMMessageType::Video);
    CHECK(his.text == "the sea" && his.attachment.fileName == "Urlaub größer.mp4" &&
          his.attachment.fileSizeBytes == static_cast<int64_t>(film.size()) && !his.attachment.isDownloaded);
    CHECK(alice.events.WaitFor([&](const UltraIMEvent& e) { return IsDelivered(e, id, UltraIMDeliveryStatus::Delivered); }));
    CHECK(alice.events.Any([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::TransferProgress && e.isUpload && e.message.clientMessageId == id &&
               e.transferredBytes > 0 && e.transferredBytes < e.totalBytes;
    }));
    CHECK(alice.events.Any([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::TransferProgress && e.isUpload && e.transferredBytes == e.totalBytes;
    }));
    // Nobody fetches it before he wants it.
    Nap(300);
    CHECK(storage->fetches == 0);

    // What the storage has says nothing: not the name, not the size, no byte.
    const std::vector<fs::path> there = storage->Files();
    CHECK(there.size() == 1);
    const std::vector<uint8_t> stored = there.empty() ? std::vector<uint8_t>() : ReadBytes(Utf8(there.front()));
    CHECK(static_cast<int64_t>(stored.size()) == SealedFileSize(static_cast<int64_t>(film.size())));
    CHECK(!Holds(stored, "Urlaub") && !Holds(stored, std::string(film.begin() + 1000, film.begin() + 1040)));
    CHECK(there.empty() || Utf8(there.front().filename()).find("Urlaub") == std::string::npos);
    CHECK(!SealedLeft(base, "BigAlice"));   // nor is it on her disk twice

    UltraIMAttachment got;
    CHECK(Open(bob, alice.id, id, got));
    CHECK(got.isDownloaded && ReadBytes(got.localPath) == film);
    CHECK(got.localPath.size() > 4 && got.localPath.substr(got.localPath.size() - 4) == ".mp4");
    CHECK(!SealedLeft(base, "BigBob"));
    CHECK(bob.events.Any([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::TransferProgress && !e.isUpload && e.message.clientMessageId == id;
    }));
    // Once more: it is here.
    CHECK(Open(bob, alice.id, id, got) && storage->fetches == 1);

    // A picture of that size is a file like any other.
    CHECK(SendFile(bob, alice.id, base / "Urlaub größer.mp4", "", &id, true));
    CHECK(Arrives(alice, bob.id, id, hers) && hers.type != UltraIMMessageType::Image);

    // A small one goes as it always did.
    const int puts = storage->puts;
    const std::vector<uint8_t> note = WritePattern(base / "note.txt", 100000, 2);
    CHECK(SendFile(alice, bob.id, base / "note.txt", "small", &id));
    CHECK(Arrives(bob, alice.id, id, his) && Open(bob, alice.id, id, got) && ReadBytes(got.localPath) == note);
    CHECK(storage->puts == puts);
    alice.provider->Shutdown();
    bob.provider->Shutdown();
}

void TestWithoutTheStorage(const std::string& url, const fs::path& base, const std::shared_ptr<FakeStorage>& storage) {
    std::printf("  without the storage, and past what it takes\n");
    Person alice, bob;
    CHECK(alice.Join("NoAlice", url, base, Fast()) && bob.Join("NoBob", url, base, Fast()) && Befriend(alice, bob));
    WritePattern(base / "large.bin", 64 * kMiB + 1, 1);
    const size_t had = History(alice, bob.id).size();
    const auto says = [&](const std::string& words) {
        const UltraIMResult r = SendFile(alice, bob.id, base / "large.bin", "");
        return !r && r.code == UltraIMResultCode::InvalidArgument && r.message.find(words) != std::string::npos;
    };
    UltraIM_SetFileStore(nullptr);
    CHECK(says("64 MB"));
    UltraIM_SetFileStore(storage);
    storage->ready = false;
    CHECK(says("64 MB"));
    storage->ready = true;
    storage->largest = 0;
    CHECK(says("64 MB"));
    storage->largest = 64 * kMiB;
    CHECK(says("online storage"));
    storage->largest = 200 * kMiB;
    CHECK(History(alice, bob.id).size() == had);        // nothing of it is in the chat

    // The storage says no while it is on its way: the message says so.
    const int puts = storage->puts;
    storage->Refuse(UltraIMResult::Error(UltraIMResultCode::PermissionDenied, "The storage is full"));
    std::string id;
    CHECK(SendFile(alice, bob.id, base / "large.bin", "", &id));
    CHECK(alice.events.WaitFor([&](const UltraIMEvent& e) {
        return IsDelivered(e, id, UltraIMDeliveryStatus::Failed) && e.errorText == "The storage is full";
    }));
    CHECK(storage->puts == puts + 1);                   // a no is not asked again
    storage->Refuse(UltraIMResult::Ok());
    UltraIMMessage m;
    CHECK(Message(alice, bob.id, id, m) && m.deliveryStatus == UltraIMDeliveryStatus::Failed);
    CHECK(!SealedLeft(base, "NoAlice"));

    // Somebody whose ChatCube has no storage at all can still not be left
    // waiting: they are told.
    CHECK(SendFile(alice, bob.id, base / "large.bin", "", &id) && Arrives(bob, alice.id, id, m));
    UltraIM_SetFileStore(nullptr);
    UltraIMAttachment got;
    CHECK(Open(bob, alice.id, id, got).code == UltraIMResultCode::Unsupported);
    UltraIM_SetFileStore(storage);
    CHECK(Open(bob, alice.id, id, got));
    alice.provider->Shutdown();
    bob.provider->Shutdown();
}

// What a ChatCube from before 0.9.0 is sent: a text, with the file in it as
// something it does not read.
void TestAnOlderChatCubeIsToldInWords(const std::string& url, const fs::path& base) {
    std::printf("  an older ChatCube is told in words\n");
    Person alice, bob;
    CHECK(alice.Join("OldAlice", url, base, Fast()) && bob.Join("OldBob", url, base, Fast()) && Befriend(alice, bob));
    const std::string his = DeviceAddress(bob.id, bob.provider->GetDeviceId());
    bob.provider->Shutdown();       // what she sends him is kept until he has it
    WritePattern(base / "old.mp4", 65 * kMiB, 1);
    std::string id;
    CHECK(SendFile(alice, bob.id, base / "old.mp4", "look", &id));
    CHECK(alice.events.WaitFor([&](const UltraIMEvent& e) { return IsDelivered(e, id, UltraIMDeliveryStatus::Sent); }));
    alice.provider->Shutdown();
    Store store;
    std::string error;
    const fs::path home = base / "OldAlice" / "OldAlice";
    CHECK(store.Open(Utf8(home / "direct.sqlite3"), "OldAlice", error, KeyOfStore(home, "OldAlice")));
    CHECK(store.SendAgain(id, his));        // the relay has it: once more among what is to go
    int found = 0;
    for (const OutboxEntry& e : store.Outbox()) {
        if (e.clientId != id) continue;
        ++found;
        UltraCanvas::JSONParseResult parsed;
        const JSONValue body = UltraCanvas::JSON::Parse(e.body, &parsed);
        const std::string text = body["text"].GetString();
        CHECK(body["type"].GetString() == "text" && text.rfind("look\n\nold.mp4 (65 MB)", 0) == 0 &&
              text.find("update ChatCube") != std::string::npos);
        CHECK(body["cloud_file"]["cloud"]["alg"].GetString() == kFileSealName);
        CHECK(!body["cloud_file"].Contains("sha256") && !body["cloud_file"].Contains("parts"));
    }
    CHECK(found == 1);
    store.Close();
}

// ============================================================================
// WHAT GOES WRONG
// ============================================================================

void TestALineThatBreaks(const std::string& url, const fs::path& base, const std::shared_ptr<FakeStorage>& storage) {
    std::printf("  a line that breaks, a storage that has something else\n");
    Person alice, bob;
    CHECK(alice.Join("BreakAlice", url, base, Fast()) && bob.Join("BreakBob", url, base, Fast()) && Befriend(alice, bob));
    const std::vector<uint8_t> file = WritePattern(base / "break.bin", 66 * kMiB, 4);
    std::string id;
    UltraIMMessage m;
    UltraIMAttachment got;

    storage->putFailures = 3;
    int puts = storage->puts;
    CHECK(SendFile(alice, bob.id, base / "break.bin", "", &id) && Arrives(bob, alice.id, id, m));
    CHECK(storage->puts == puts + 4);

    // Broken off five times, each time a little further: all of it comes once.
    storage->fetchFailures = 5;
    storage->bytesOut = 0;
    int fetches = storage->fetches;
    CHECK(Open(bob, alice.id, id, got) && ReadBytes(got.localPath) == file);
    CHECK(storage->fetches == fetches + 6 && storage->bytesOut == SealedFileSize(static_cast<int64_t>(file.size())));

    // One that never gets anywhere is given up, and can be asked for again.
    CHECK(SendFile(alice, bob.id, base / "break.bin", "", &id) && Arrives(bob, alice.id, id, m));
    storage->Refuse(UltraIMResult::Error(UltraIMResultCode::NetworkError, "no network"));
    const UltraIMResult none = Open(bob, alice.id, id, got);
    CHECK(none.code == UltraIMResultCode::NetworkError && none.message == "no network");
    storage->Refuse(UltraIMResult::Error(UltraIMResultCode::NotFound, "it is gone"));
    fetches = storage->fetches;
    CHECK(Open(bob, alice.id, id, got).message == "it is gone" && storage->fetches == fetches + 1);
    storage->Refuse(UltraIMResult::Ok());

    // A storage that changed a byte: he is told, and has no file.
    const auto files = storage->Files();
    const auto newest = std::max_element(files.begin(), files.end(), [](const fs::path& a, const fs::path& b) {
        return fs::last_write_time(a) < fs::last_write_time(b);
    });
    CHECK(newest != files.end());
    std::fstream there(*newest, std::ios::binary | std::ios::in | std::ios::out);
    there.seekg(40 * kMiB);
    const char was = static_cast<char>(there.get());
    there.seekp(40 * kMiB);
    there.put(static_cast<char>(was ^ 1));
    there.flush();
    const UltraIMResult changed = Open(bob, alice.id, id, got);
    CHECK(changed.code == UltraIMResultCode::PluginError);
    CHECK(Message(bob, alice.id, id, m) && !m.attachment.isDownloaded && m.attachment.localPath.empty());
    CHECK(!SealedLeft(base, "BreakBob"));
    there.seekp(40 * kMiB);
    there.put(was);
    there.close();
    CHECK(Open(bob, alice.id, id, got) && ReadBytes(got.localPath) == file);
    alice.provider->Shutdown();
    bob.provider->Shutdown();
}

void TestAProgramThatEnds(const std::string& url, const fs::path& base, const std::shared_ptr<FakeStorage>& storage) {
    std::printf("  a program that ends on the way goes on when it is started again\n");
    Person alice, bob;
    CHECK(alice.Join("EndAlice", url, base, Fast()) && bob.Join("EndBob", url, base, Fast()) && Befriend(alice, bob));
    const std::vector<uint8_t> file = WritePattern(base / "end.bin", 66 * kMiB, 5);
    std::string id;
    UltraIMMessage m;

    storage->hold = true;
    CHECK(SendFile(alice, bob.id, base / "end.bin", "the ned", &id));
    CHECK(WaitUntil([&]() { return storage->held.load(); }));
    // Its words are changed while it is being stored: they go with it, also after this end.
    CHECK(alice.provider->EditMessage(bob.id, id, "the end"));
    CHECK(Message(alice, bob.id, id, m) && m.text == "the end");
    int64_t before = NowMs();
    alice.provider->Shutdown();
    CHECK(NowMs() - before < 5000);     // it does not wait for the transfer
    storage->hold = false;
    CHECK(!Message(bob, alice.id, id, m));
    CHECK(Restart(alice, "EndAlice", base));
    CHECK(Arrives(bob, alice.id, id, m));
    CHECK(m.text == "the end" && !m.isEdited);          // he never saw other words
    CHECK(!bob.events.Any([](const UltraIMEvent& e) { return e.message.text == "the ned"; }));
    CHECK(alice.provider->EditMessage(bob.id, id, "The End"));
    CHECK(WaitUntil([&]() { return Message(bob, alice.id, id, m) && m.text == "The End" && m.isEdited; }));

    // And while it comes in: what was here is not fetched twice.
    storage->hold = true;
    storage->bytesOut = 0;
    bob.provider->DownloadAttachment(alice.id, id, nullptr);
    CHECK(WaitUntil([&]() { return storage->held.load(); }));
    bob.provider->Shutdown();
    CHECK(SealedLeft(base, "EndBob"));
    storage->hold = false;
    CHECK(Restart(bob, "EndBob", base));
    CHECK(WaitUntil([&]() { return Message(bob, alice.id, id, m) && m.attachment.isDownloaded; }));
    CHECK(ReadBytes(m.attachment.localPath) == file);
    CHECK(storage->bytesOut == SealedFileSize(static_cast<int64_t>(file.size())));
    alice.provider->Shutdown();
    bob.provider->Shutdown();
}

// ============================================================================
// DELETED
// ============================================================================

UltraIMResult Delete(Person& p, const std::string& chat, const std::string& id, UltraIMDeleteScope scope) {
    return p.provider->DeleteMessage(chat, id, scope);
}

void TestDeleted(const std::string& url, const fs::path& base, const std::shared_ptr<FakeStorage>& storage) {
    std::printf("  deleted: before it left, for everyone, and by the one who has it\n");
    Person alice, bob;
    CHECK(alice.Join("DelAlice", url, base, Fast()) && bob.Join("DelBob", url, base, Fast()) && Befriend(alice, bob));
    WritePattern(base / "del.bin", 66 * kMiB, 6);
    const size_t had = storage->Files().size();
    std::string first, second, third;
    UltraIMMessage m;

    // On its way up.
    storage->hold = true;
    CHECK(SendFile(alice, bob.id, base / "del.bin", "", &first));
    CHECK(WaitUntil([&]() { return storage->held.load(); }));
    CHECK(Delete(alice, bob.id, first, UltraIMDeleteScope::ForMe));
    CHECK(WaitUntil([&]() { return !storage->held.load(); }));     // called off, not waited for
    storage->hold = false;
    CHECK(WaitUntil([&]() { return !SealedLeft(base, "DelAlice"); }));
    Nap(500);
    CHECK(storage->Files().size() == had && !Message(bob, alice.id, first, m));

    // For everyone: the storage has it no more, whoever still wants it.
    CHECK(SendFile(alice, bob.id, base / "del.bin", "", &second) && Arrives(bob, alice.id, second, m));
    CHECK(storage->Files().size() == had + 1);
    CHECK(Delete(alice, bob.id, second, UltraIMDeleteScope::ForEveryone));
    CHECK(WaitUntil([&]() { return storage->Files().size() == had && !Message(bob, alice.id, second, m); }));

    // Bob deletes his: it stays there, it is not his to take away. Nor is it
    // when he is in the middle of fetching it.
    CHECK(SendFile(alice, bob.id, base / "del.bin", "", &third) && Arrives(bob, alice.id, third, m));
    storage->hold = true;
    bob.provider->DownloadAttachment(alice.id, third, nullptr);
    CHECK(WaitUntil([&]() { return storage->held.load(); }));
    const int removes = storage->removes;
    CHECK(Delete(bob, alice.id, third, UltraIMDeleteScope::ForMe));
    CHECK(WaitUntil([&]() { return !storage->held.load(); }));
    storage->hold = false;
    CHECK(WaitUntil([&]() { return !SealedLeft(base, "DelBob"); }));
    Nap(500);
    CHECK(storage->Files().size() == had + 1 && storage->removes == removes);
    CHECK(!Message(bob, alice.id, third, m) && Message(alice, bob.id, third, m));

    // Alice deletes hers for herself: Bob may want it another day.
    CHECK(Delete(alice, bob.id, third, UltraIMDeleteScope::ForMe));
    Nap(500);
    CHECK(storage->Files().size() == had + 1 && storage->removes == removes);

    // Signed out of the storage meanwhile: it goes as soon as she is back.
    CHECK(SendFile(alice, bob.id, base / "del.bin", "", &first) && Arrives(bob, alice.id, first, m));
    storage->signedIn = false;
    CHECK(Delete(alice, bob.id, first, UltraIMDeleteScope::ForEveryone));
    Nap(300);
    CHECK(storage->Files().size() == had + 2);
    storage->signedIn = true;
    CHECK(WaitUntil([&]() { return storage->Files().size() == had + 1; }));
    // Switched off for new files: what is there goes all the same.
    CHECK(SendFile(alice, bob.id, base / "del.bin", "", &first) && Arrives(bob, alice.id, first, m));
    storage->ready = false;
    CHECK(Delete(alice, bob.id, first, UltraIMDeleteScope::ForEveryone));
    CHECK(WaitUntil([&]() { return storage->Files().size() == had + 1; }));
    storage->ready = true;
    // Bob blocked, and the chat with him gone, while one goes up: nobody hears of it, and
    // nothing of it is left - not in the storage, not on her disk.
    storage->hold = true;
    CHECK(SendFile(alice, bob.id, base / "del.bin", "", &second));
    CHECK(WaitUntil([&]() { return storage->held.load(); }));
    UltraIMResult r;
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice.provider->BlockContact(bob.id, cb); }, r) && r);
    storage->hold = false;
    CHECK(WaitUntil([&]() { return storage->Files().size() == had + 1 && !SealedLeft(base, "DelAlice"); }));
    CHECK(!Message(bob, alice.id, second, m));
    alice.provider->Shutdown();
    bob.provider->Shutdown();
}

void TestInAGroup(const std::string& url, const fs::path& base, const std::shared_ptr<FakeStorage>& storage) {
    std::printf("  in a group it is stored once\n");
    Person alice, bob, carol;
    CHECK(alice.Join("GrpAlice", url, base, Fast()) && bob.Join("GrpBob", url, base, Fast()) &&
          carol.Join("GrpCarol", url, base, Fast()));
    CHECK(Befriend(alice, bob) && Befriend(alice, carol) && Befriend(bob, carol));
    UltraIMConversation group;
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) {
        alice.provider->CreateGroup("Trip", {bob.id, carol.id}, cb);
    }, group));
    const std::vector<uint8_t> file = WritePattern(base / "group.bin", 66 * kMiB, 8);
    const int puts = storage->puts;
    std::string id;
    UltraIMMessage m;
    UltraIMAttachment got;
    CHECK(SendFile(alice, group.conversationId, base / "group.bin", "all of it", &id));
    for (Person* who : {&bob, &carol}) {
        CHECK(Arrives(*who, group.conversationId, id, m) && m.text == "all of it" && m.senderId == alice.id);
        CHECK(Open(*who, group.conversationId, id, got) && ReadBytes(got.localPath) == file);
    }
    CHECK(storage->puts == puts + 1);
    alice.provider->Shutdown();
    bob.provider->Shutdown();
    carol.provider->Shutdown();
}

#endif

} // namespace

int main(int argc, char** argv) {
    const auto wanted = [&](const std::string& part) {
        for (int i = 1; i < argc; ++i) {
            if (part == argv[i]) return true;
        }
        return argc < 2;
    };
    if (wanted("units")) {
        TestAFileIsSealedAndOpened();
        TestWhatIsNotTheFileDoesNotOpen();
        TestWhatAMessageSaysOfAFile();
#if !defined(_WIN32)
        TestTheKeyStaysWithTheMessage();
#endif
    }
#if defined(_WIN32)
    std::printf("DirectLargeFileTests: end-to-end part skipped on Windows\n");
#else
    bool anyWithRelay = false;
    for (const std::string& part : {"relay", "broken", "deleted", "group"}) anyWithRelay = anyWithRelay || wanted(part);
    if (anyWithRelay) {
        const fs::path base = TempDir("large");
        UltraNet_Initialize();
        Relay relay;
        if (relay.Start(base)) {
            CHECK(UltraRtc_Initialize());
            const auto storage = std::make_shared<FakeStorage>(base / "storage");
            UltraIM_SetFileStore(storage);
            if (wanted("relay")) {
                TestALargeFileGoesThroughTheStorage(relay.url, base, storage);
                TestWithoutTheStorage(relay.url, base, storage);
                TestAnOlderChatCubeIsToldInWords(relay.url, base);
            }
            if (wanted("broken")) {
                TestALineThatBreaks(relay.url, base, storage);
                TestAProgramThatEnds(relay.url, base, storage);
            }
            if (wanted("deleted")) TestDeleted(relay.url, base, storage);
            if (wanted("group")) TestInAGroup(relay.url, base, storage);
            UltraIM_SetFileStore(nullptr);
            UltraRtc_Shutdown();
            relay.Stop();
        } else {
            // CI sets the variable: there a skip would read as a pass.
            const bool required = !UltraCanvas::GetEnvUtf8("ULTRAIM_TEST_RELAY_REQUIRED").empty();
            std::printf("DirectLargeFileTests: %s end to end (%s)\n", required ? "FAIL" : "SKIP", relay.problem.c_str());
            CHECK(!required);
        }
        std::error_code ec;
        fs::remove_all(base, ec);
    }
#endif
    std::printf("DirectLargeFileTests: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
