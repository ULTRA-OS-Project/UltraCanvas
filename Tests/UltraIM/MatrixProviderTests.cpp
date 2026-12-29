// Tests/UltraIM/MatrixProviderTests.cpp
// Matrix provider end to end against a real homeserver (Synapse, started by
// matrix_test_server.py): sign-in, a direct chat (invitation, accepting it by
// replying, the echo of our own message, receipts, typing, edit, redaction,
// reply), a picture, a video and a file sent and fetched back byte for byte,
// a group, and a stored session resumed with history paged back -
// all of it end-to-end encrypted when vodozemac is built in. Then the
// encryption itself: only ciphertext on the server, a second device that gets
// the keys from then on and the earlier ones through a key export, signing in
// again on the same device, and matrix-nio (matrix_nio_peer.py) as the other
// side of an encrypted room, key export files going both ways.
// Skips without a python that has matrix-synapse (ULTRAIM_MATRIX_PYTHON, else
// python3), unless ULTRAIM_TEST_MATRIX_REQUIRED is set (CI); the nio part
// skips without matrix-nio[e2e] in that python, unless
// ULTRAIM_TEST_MATRIX_NIO_REQUIRED is set.
// Version: 0.2.9 - a caption changed while the picture goes up, and after it was sent; taken away; read back
// Version: 0.2.8 - when Bob was last online, once the server says he is not (half a minute after his last sync)
// Version: 0.2.7 - reactions: m.reaction counted on the message per key, and taken away by a redaction
// Version: 0.2.6 - Bob's profile picture (avatar_url) as a thumbnail on the chat, the contacts, his messages
// Version: 0.2.5 - the group renamed, Bob kicked, invited back, and leaving it
// Version: 0.2.4 - what can be deleted (one's own, for everyone only)
// Version: 0.2.3 - searching a room (an encrypted one): words and kinds
// Version: 0.2.2 - the same in a room created unencrypted, so both paths run in one build
// Version: 0.2.1 - a picture, a video and a file each way
// Version: 0.2.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework

#include "MatrixHttp.h"
#include "MatrixProvider.h"
#include "FakeProvider.h"

#include "UltraCanvasPathUtf8.h"
#include "UltraIM/UltraIMCore.h"
#include "UltraNet/UltraNetCore.h"

#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#if !defined(_WIN32)
#include <poll.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

using namespace UltraIMMatrix;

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
    // Forgets what arrived so far: the next WaitFor sees only what follows.
    void Clear() {
        std::lock_guard<std::mutex> lock(mutex);
        list.clear();
    }
    bool WaitFor(const std::function<bool(const UltraIMEvent&)>& match, UltraIMEvent* found = nullptr,
                 int seconds = 30) {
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

bool WaitResult(const std::function<void(UltraIMResultCallback)>& start, UltraIMResult& out, int seconds = 60) {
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
        done = true;
        cv.notify_all();
    });
    std::unique_lock<std::mutex> lock(mutex);
    cv.wait_for(lock, std::chrono::seconds(30), [&]() { return done; });
    return ok;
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
                    UltraIMResult* result = nullptr, int seconds = 60) {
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
    cv.wait_for(lock, std::chrono::seconds(seconds), [&]() { return done; });
    return ok;
}

bool IsReceived(const UltraIMEvent& e, const std::string& text) {
    return e.type == UltraIMEventType::MessageReceive && e.message.text == text;
}

#if !defined(_WIN32)
// Synapse through Tests/UltraIM/matrix_test_server.py.
struct Homeserver {
    pid_t pid = -1;
    std::string url;

    bool Start(const fs::path& dir, const std::string& python, const std::string& users) {
        const std::string probe = python + " -c 'import synapse' >/dev/null 2>&1";
        if (std::system(probe.c_str()) != 0) return false;
        const int port = 21000 + static_cast<int>(::getpid() % 10000);
        int out[2];
        if (pipe(out) != 0) return false;
        pid = fork();
        if (pid == 0) {
            dup2(out[1], 1);
            close(out[0]);
            close(out[1]);
            const std::string script = std::string(ULTRAIM_TEST_DIR) + "/matrix_test_server.py";
            const std::string dirArg = UltraCanvas::PathToUtf8(dir);
            const std::string portArg = std::to_string(port);
            execlp(python.c_str(), python.c_str(), script.c_str(), "--dir", dirArg.c_str(), "--port", portArg.c_str(),
                   "--users", users.c_str(), static_cast<char*>(nullptr));
            _exit(127);
        }
        close(out[1]);
        // One line of JSON once it is up (it takes a few seconds).
        std::string line;
        char c = 0;
        while (read(out[0], &c, 1) == 1 && c != '\n') line += c;
        close(out[0]);
        const size_t at = line.find("\"url\": \"");
        if (at == std::string::npos) {
            std::fprintf(stderr, "homeserver did not start: %s\n", line.c_str());
            Stop();
            return false;
        }
        const size_t begin = at + 8;
        url = line.substr(begin, line.find('"', begin) - begin);
        return true;
    }
    void Stop() {
        if (pid > 0) {
            kill(pid, SIGTERM);
            waitpid(pid, nullptr, 0);
            pid = -1;
        }
    }
};

// A python program whose stdout is read a line at a time (matrix_nio_peer.py).
struct Peer {
    pid_t pid = -1;
    int out = -1;
    std::string buffered;

    bool Start(const std::string& python, const std::vector<std::string>& args) {
        int pipeFds[2];
        if (pipe(pipeFds) != 0) return false;
        pid = fork();
        if (pid == 0) {
            dup2(pipeFds[1], 1);
            close(pipeFds[0]);
            close(pipeFds[1]);
            std::vector<char*> argv;
            argv.push_back(const_cast<char*>(python.c_str()));
            for (const auto& a : args) argv.push_back(const_cast<char*>(a.c_str()));
            argv.push_back(nullptr);
            execvp(python.c_str(), argv.data());
            _exit(127);
        }
        close(pipeFds[1]);
        out = pipeFds[0];
        return pid > 0;
    }
    // The next line holding `key`, within `seconds`; "" when none came.
    std::string WaitLine(const std::string& key, int seconds) {
        const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(seconds);
        for (;;) {
            size_t nl;
            while ((nl = buffered.find('\n')) != std::string::npos) {
                const std::string line = buffered.substr(0, nl);
                buffered.erase(0, nl + 1);
                std::printf("    nio: %s\n", line.c_str());
                if (line.find("\"" + key + "\"") != std::string::npos) return line;
                if (line.find("\"error\"") != std::string::npos) return std::string();
            }
            const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(until - std::chrono::steady_clock::now());
            if (left.count() <= 0 || out < 0) return std::string();
            pollfd p{out, POLLIN, 0};
            if (poll(&p, 1, static_cast<int>(left.count())) <= 0) return std::string();
            char chunk[512];
            const ssize_t n = read(out, chunk, sizeof(chunk));
            if (n <= 0) return std::string();
            buffered.append(chunk, static_cast<size_t>(n));
        }
    }
    void Stop() {
        if (out >= 0) close(out);
        out = -1;
        if (pid > 0) {
            kill(pid, SIGTERM);
            waitpid(pid, nullptr, 0);
            pid = -1;
        }
    }
};
#endif

UltraIMCredentials Login(const std::string& url, const std::string& user) {
    UltraIMCredentials c;
    c.loginType = UltraIMLoginType::UsernamePassword;
    c.server = url;
    c.username = user;
    c.password = user + "-pass";
    return c;
}

#if !defined(_WIN32)
std::vector<UltraIMMessage> Fetch(MatrixProvider& p, const std::string& conversationId, int limit) {
    std::vector<UltraIMMessage> out;
    std::mutex mutex;
    std::condition_variable cv;
    bool done = false;
    p.FetchMessages(conversationId, "", limit, [&](const UltraIMResult&, const std::vector<UltraIMMessage>& m) {
        std::lock_guard<std::mutex> lock(mutex);
        out = m;
        done = true;
        cv.notify_all();
    });
    std::unique_lock<std::mutex> lock(mutex);
    cv.wait_for(lock, std::chrono::seconds(30), [&]() { return done; });
    return out;
}

UltraIMSearchPage Search(MatrixProvider& p, const std::string& conversationId, const std::string& text,
                         UltraIMSearchKind kind = UltraIMSearchKind::AnyKind, UltraIMResult* result = nullptr) {
    UltraIMMessageSearch search;
    search.conversationId = conversationId;
    search.text = text;
    search.kind = kind;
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
    cv.wait_for(lock, std::chrono::seconds(30), [&]() { return done; });
    return out;
}

bool Export(MatrixProvider& p, const std::string& passphrase, std::string& out) {
    std::mutex mutex;
    std::condition_variable cv;
    bool done = false, ok = false;
    p.ExportEncryptionKeys(passphrase, [&](const UltraIMResult& r, const std::string& data) {
        std::lock_guard<std::mutex> lock(mutex);
        ok = r.success;
        out = data;
        done = true;
        cv.notify_all();
    });
    std::unique_lock<std::mutex> lock(mutex);
    cv.wait_for(lock, std::chrono::seconds(60), [&]() { return done; });
    return ok;
}

bool Import(MatrixProvider& p, const std::string& data, const std::string& passphrase, int& imported) {
    std::mutex mutex;
    std::condition_variable cv;
    bool done = false, ok = false;
    p.ImportEncryptionKeys(data, passphrase, [&](const UltraIMResult& r, int n) {
        std::lock_guard<std::mutex> lock(mutex);
        ok = r.success;
        imported = n;
        done = true;
        cv.notify_all();
    });
    std::unique_lock<std::mutex> lock(mutex);
    cv.wait_for(lock, std::chrono::seconds(60), [&]() { return done; });
    return ok;
}

std::unique_ptr<MatrixProvider> Device(const fs::path& dir, Events& events) {
    auto p = std::make_unique<MatrixProvider>("matrix");
    MatrixTimings fast;
    fast.syncTimeoutMs = 2000;
    p->SetTimings(fast);
    p->SetKeyExportRounds(1000);
    UltraIMConfig config;
    config.dataDirectory = UltraCanvas::PathToUtf8(dir);
    p->Initialize(config, events.Sink());
    return p;
}

void TestEncryption(const std::string& url, const fs::path& base, const std::string& python) {
    std::printf("  encryption\n");
    UltraIMResult r;
    Events erinEvents, frankEvents;
    auto erin = Device(base / "erin1", erinEvents);
    auto frank = Device(base / "frank", frankEvents);
    CHECK(WaitResult([&](UltraIMResultCallback cb) { erin->SignIn(Login(url, "erin"), cb); }, r) && r);
    CHECK(WaitResult([&](UltraIMResultCallback cb) { frank->SignIn(Login(url, "frank"), cb); }, r) && r);
    CHECK(erin->IsEncryptionReady() && frank->IsEncryptionReady());
    const std::string erinDevice = erin->GetDeviceId();

    UltraIMConversation dm;
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { frank->AddContact("@erin:localhost", cb); }, dm));
    CHECK(dm.isEncrypted);
    CHECK(erinEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::ConversationUpdate && e.conversationId == dm.conversationId;
    }));
    CHECK(erin->SendText(dm.conversationId, "hi frank", UltraIMSendOptions()));
    CHECK(frankEvents.WaitFor([](const UltraIMEvent& e) { return IsReceived(e, "hi frank"); }));
    CHECK(frank->SendText(dm.conversationId, "secret one", UltraIMSendOptions()));
    UltraIMEvent one;
    CHECK(erinEvents.WaitFor([](const UltraIMEvent& e) { return IsReceived(e, "secret one"); }, &one));
    // Frank knows Erin's device, keys checked.
    const auto devices = frank->GetDevicesOf("@erin:localhost");
    CHECK(devices.size() == 1 && devices[0].deviceId == erinDevice && !devices[0].conflicted);

    // What the server holds is ciphertext.
    {
        MatrixHttp raw;
        raw.SetBaseUrl(url);
        UltraCanvas::JSONValue login = UltraCanvas::JSONValue::MakeObject();
        login.Set("type", UltraCanvas::JSONValue("m.login.password"));
        login.Set("user", UltraCanvas::JSONValue("erin"));
        login.Set("password", UltraCanvas::JSONValue("erin-pass"));
        MatrixResponse in = raw.Await("POST", "/_matrix/client/v3/login", &login, 15000);
        CHECK(in.Ok());
        raw.SetToken(in.body["access_token"].GetString());
        MatrixResponse page = raw.Await("GET", "/_matrix/client/v3/rooms/" + PathSegment(dm.conversationId) +
                                                   "/messages?dir=b&limit=50", nullptr, 15000);
        CHECK(page.Ok());
        int encrypted = 0, clear = 0;
        for (const auto& e : page.body["chunk"].GetElements()) {
            if (e["type"].GetString() == "m.room.encrypted") ++encrypted;
            if (e["type"].GetString() == "m.room.message") ++clear;
        }
        CHECK(encrypted >= 2 && clear == 0);
        CHECK(UltraCanvas::JSON::Serialize(page.body).find("secret one") == std::string::npos);
        raw.Await("POST", "/_matrix/client/v3/logout", nullptr, 15000);
    }

    // A second device of Erin's: what comes after it, it reads; what came
    // before waits for a key, and opens when the keys of the first device
    // are imported.
    Events secondEvents;
    auto second = Device(base / "erin2", secondEvents);
    CHECK(WaitResult([&](UltraIMResultCallback cb) { second->SignIn(Login(url, "erin"), cb); }, r) && r);
    CHECK(second->IsEncryptionReady() && second->GetDeviceId() != erinDevice);
    CHECK(secondEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::ConversationUpdate && e.conversationId == dm.conversationId;
    }));
    bool waiting = false;
    for (const auto& m : Fetch(*second, dm.conversationId, 20)) {
        if (m.messageId == one.message.messageId) waiting = m.text.find("Waiting for the key") == 0;
    }
    CHECK(waiting);
    // Frank's sync tells him of the new device before he writes again.
    std::this_thread::sleep_for(std::chrono::seconds(4));
    CHECK(frank->SendText(dm.conversationId, "secret two", UltraIMSendOptions()));
    CHECK(secondEvents.WaitFor([](const UltraIMEvent& e) { return IsReceived(e, "secret two"); }));
    CHECK(erinEvents.WaitFor([](const UltraIMEvent& e) { return IsReceived(e, "secret two"); }));
    CHECK(frank->GetDevicesOf("@erin:localhost").size() == 2);
    std::string keys;
    CHECK(Export(*erin, "erin's export", keys) && keys.find("BEGIN MEGOLM SESSION DATA") != std::string::npos);
    int imported = 0;
    CHECK(!Import(*second, keys, "not the passphrase", imported));
    CHECK(Import(*second, keys, "erin's export", imported) && imported >= 1);
    CHECK(secondEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::MessageUpdate && e.message.messageId == one.message.messageId &&
               e.message.text == "secret one";
    }));

    // Signing in again with the password: the same device, its keys kept.
    erin->Shutdown();
    Events againEvents;
    auto again = Device(base / "erin1", againEvents);
    CHECK(WaitResult([&](UltraIMResultCallback cb) { again->SignIn(Login(url, "erin"), cb); }, r) && r);
    CHECK(again->GetDeviceId() == erinDevice && again->IsEncryptionReady());
    CHECK(frank->SendText(dm.conversationId, "secret three", UltraIMSendOptions()));
    CHECK(againEvents.WaitFor([](const UltraIMEvent& e) { return IsReceived(e, "secret three"); }));
    bool history = false;
    for (const auto& m : Fetch(*again, dm.conversationId, 20)) history = history || m.text == "secret one";
    CHECK(history);

    // matrix-nio on the other side of an encrypted room.
    const std::string probe = python + " -c 'import nio, nio.crypto' >/dev/null 2>&1";
    if (std::system(probe.c_str()) != 0) {
        const bool required = !UltraCanvas::GetEnvUtf8("ULTRAIM_TEST_MATRIX_NIO_REQUIRED").empty();
        std::printf("  nio interop: %s (no matrix-nio[e2e] in that python)\n", required ? "FAIL" : "SKIP");
        CHECK(!required);
    } else {
        std::string ours;
        CHECK(Export(*frank, "shared pass", ours));
        const fs::path oursFile = base / "frank-keys.txt";
        const fs::path theirsFile = base / "nio-keys.txt";
        {
            std::ofstream f(oursFile, std::ios::binary);
            f << ours;
        }
        fs::create_directories(base / "nio-store");
        Peer nio;
        CHECK(nio.Start(python, {std::string(ULTRAIM_TEST_DIR) + "/matrix_nio_peer.py", "--url", url, "--user",
                                 "carol", "--password", "carol-pass", "--store",
                                 UltraCanvas::PathToUtf8(base / "nio-store"), "--expect", "hello nio", "--reply",
                                 "hello chatcube", "--import-file", UltraCanvas::PathToUtf8(oursFile),
                                 "--export-file", UltraCanvas::PathToUtf8(theirsFile), "--passphrase",
                                 "shared pass"}));
        CHECK(!nio.WaitLine("ready", 60).empty());
        UltraIMConversation mixed;
        CHECK(WaitConversation([&](UltraIMConversationCallback cb) {
            frank->CreateGroup("Mixed", {"@carol:localhost"}, cb);
        }, mixed));
        CHECK(mixed.isEncrypted);
        CHECK(!nio.WaitLine("joined", 60).empty());
        std::this_thread::sleep_for(std::chrono::seconds(3));
        CHECK(frank->SendText(mixed.conversationId, "hello nio", UltraIMSendOptions()));
        CHECK(!nio.WaitLine("received", 90).empty());
        CHECK(frankEvents.WaitFor([&](const UltraIMEvent& e) {
            return IsReceived(e, "hello chatcube") && e.conversationId == mixed.conversationId;
        }, nullptr, 60));
        CHECK(!nio.WaitLine("imported", 60).empty());     // our export, read by nio
        CHECK(!nio.WaitLine("exported", 60).empty());
        std::ifstream f(theirsFile, std::ios::binary);
        const std::string theirs((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        int fromNio = -1;
        CHECK(Import(*frank, theirs, "shared pass", fromNio) && fromNio >= 0);     // nio's, read by us
        std::printf("  nio interop: %d new sessions from nio's export\n", fromNio);
        nio.Stop();
    }

    again->Shutdown();
    second->Shutdown();
    frank->Shutdown();
}
#endif

void TestEndToEnd() {
#if defined(_WIN32)
    std::printf("MatrixProviderTests: skipped on Windows\n");
#else
    const fs::path base = fs::temp_directory_path() / ("ultraim-matrix-" + std::to_string(::getpid()));
    std::error_code ec;
    fs::remove_all(base, ec);
    fs::create_directories(base, ec);
    const std::string python = UltraCanvas::GetEnvUtf8("ULTRAIM_MATRIX_PYTHON").empty()
                                   ? std::string("python3")
                                   : UltraCanvas::GetEnvUtf8("ULTRAIM_MATRIX_PYTHON");
    Homeserver hs;
    if (!hs.Start(base / "synapse", python, "alice,bob,carol,erin,frank")) {
        const bool required = !UltraCanvas::GetEnvUtf8("ULTRAIM_TEST_MATRIX_REQUIRED").empty();
        std::printf("MatrixProviderTests: %s (no python with matrix-synapse: set ULTRAIM_MATRIX_PYTHON)\n",
                    required ? "FAIL" : "SKIP");
        CHECK(!required);
        return;
    }
    std::printf("  homeserver %s\n", hs.url.c_str());

    MatrixTimings fast;
    fast.syncTimeoutMs = 2000;
    Events aliceEvents, bobEvents;
    auto alice = std::make_unique<MatrixProvider>("matrix");
    auto bob = std::make_unique<MatrixProvider>("matrix");
    alice->SetTimings(fast);
    bob->SetTimings(fast);
    UltraIMConfig aliceConfig, bobConfig;
    aliceConfig.dataDirectory = UltraCanvas::PathToUtf8(base / "alice");
    bobConfig.dataDirectory = UltraCanvas::PathToUtf8(base / "bob");
    CHECK(alice->Initialize(aliceConfig, aliceEvents.Sink()));
    CHECK(bob->Initialize(bobConfig, bobEvents.Sink()));
    CHECK(!alice->HasStoredSession());

    // Sign-in: a wrong password is refused; then both are in.
    UltraIMResult r;
    UltraIMCredentials wrong = Login(hs.url, "alice");
    wrong.password = "not-it";
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice->SignIn(wrong, cb); }, r));
    CHECK(!r && r.code == UltraIMResultCode::PermissionDenied);
    CHECK(WaitResult([&](UltraIMResultCallback cb) { alice->SignIn(Login(hs.url, "alice"), cb); }, r) && r);
    CHECK(WaitResult([&](UltraIMResultCallback cb) { bob->SignIn(Login(hs.url, "bob"), cb); }, r) && r);
    CHECK(alice->GetLocalUserId() == "@alice:localhost" && bob->GetLocalUserId() == "@bob:localhost");
    CHECK(alice->HasStoredSession());
    CHECK(alice->GetConnectionState() == UltraIMConnectionState::Connected);
    const bool e2ee = OlmAvailable();
    std::printf("  end-to-end encryption: %s\n", e2ee ? "on" : "not built in");
    if (e2ee) CHECK(alice->IsEncryptionReady() && bob->IsEncryptionReady());

    UltraIMConversation none;
    CHECK(!WaitConversation([&](UltraIMConversationCallback cb) { alice->AddContact("bob", cb); }, none));

    // A direct chat: Bob sees an invitation and accepts it by answering.
    UltraIMConversation dm;
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { alice->AddContact("@bob:localhost", cb); }, dm));
    CHECK(!dm.isGroup && dm.directContactId == "@bob:localhost" && dm.title == "bob");
    CHECK(dm.isEncrypted == e2ee);
    UltraIMEvent invite;
    CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::ConversationUpdate && e.conversationId == dm.conversationId &&
               e.conversation.lastMessageSnippet.find("Invitation") == 0;
    }, &invite));
    CHECK(invite.conversation.directContactId == "@alice:localhost");
    UltraIMConversation same;
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) { alice->AddContact("@bob:localhost", cb); }, same));
    CHECK(same.conversationId == dm.conversationId);        // one direct chat per person

    UltraIMSendOptions accept;
    accept.clientMessageId = "bob-1";
    CHECK(bob->SendText(dm.conversationId, "hi alice", accept));
    UltraIMEvent hi;
    CHECK(aliceEvents.WaitFor([](const UltraIMEvent& e) { return IsReceived(e, "hi alice"); }, &hi));
    CHECK(hi.message.senderId == "@bob:localhost" && hi.message.senderName == "bob" && !hi.message.isOwn);

    // Our own message: sent, then its echo carries the client id.
    UltraIMSendOptions o1;
    o1.clientMessageId = "alice-1";
    CHECK(alice->SendText(dm.conversationId, "hello bob", o1));
    UltraIMEvent sent, echo;
    CHECK(aliceEvents.WaitFor([](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::MessageDelivered && e.message.clientMessageId == "alice-1" &&
               e.deliveryStatus == UltraIMDeliveryStatus::Sent;
    }, &sent));
    CHECK(!sent.message.messageId.empty() && sent.message.messageId[0] == '$');
    CHECK(aliceEvents.WaitFor([](const UltraIMEvent& e) {
        return IsReceived(e, "hello bob") && e.message.clientMessageId == "alice-1";
    }, &echo));
    CHECK(echo.message.isOwn && echo.message.messageId == sent.message.messageId);
    UltraIMEvent got;
    CHECK(bobEvents.WaitFor([](const UltraIMEvent& e) { return IsReceived(e, "hello bob"); }, &got));
    const std::string helloId = got.message.messageId;

    // Bob reads it: Alice's message turns read.
    CHECK(bob->MarkRead(dm.conversationId, ""));
    CHECK(aliceEvents.WaitFor([](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::MessageDelivered && e.message.clientMessageId == "alice-1" &&
               e.deliveryStatus == UltraIMDeliveryStatus::Read;
    }));

    // Typing.
    CHECK(alice->SetTyping(dm.conversationId, true));
    CHECK(bobEvents.WaitFor([](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::TypingChange && e.contactId == "@alice:localhost" && e.isTyping;
    }));
    CHECK(alice->SetTyping(dm.conversationId, false));

    // Bob's profile picture: set on the homeserver (his avatar_url, which it
    // puts on his membership in the room); Alice's side fetches its
    // thumbnail and shows it on their chat, in her contacts and beside his
    // messages.
    {
        static const uint8_t kFace[] = {
    0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x48, 0x44, 0x52,
    0x00, 0x00, 0x00, 0x80, 0x00, 0x00, 0x00, 0x80, 0x08, 0x02, 0x00, 0x00, 0x00, 0x4c, 0x5c, 0xf6,
    0x9c, 0x00, 0x00, 0x00, 0xc8, 0x49, 0x44, 0x41, 0x54, 0x78, 0xda, 0xed, 0xd1, 0x41, 0x0d, 0x00,
    0x00, 0x08, 0xc4, 0xb0, 0x93, 0x83, 0x44, 0x24, 0x22, 0x0b, 0x19, 0xf0, 0x68, 0x32, 0x05, 0x6b,
    0xaa, 0x47, 0x87, 0xc5, 0x02, 0x00, 0x00, 0x04, 0x00, 0x80, 0x00, 0x00, 0x10, 0x00, 0x00, 0x02,
    0x00, 0x40, 0x00, 0x00, 0x08, 0x00, 0x00, 0x01, 0x00, 0x20, 0x00, 0x00, 0x04, 0x00, 0x80, 0x00,
    0x00, 0x10, 0x00, 0x00, 0x02, 0x00, 0x40, 0x00, 0x00, 0x08, 0x00, 0x00, 0x01, 0x00, 0x20, 0x00,
    0x00, 0x04, 0x00, 0x80, 0x00, 0x00, 0x10, 0x00, 0x00, 0x02, 0x00, 0x40, 0x00, 0x00, 0x08, 0x00,
    0x00, 0x01, 0x00, 0x20, 0x00, 0x00, 0x04, 0x00, 0x80, 0x00, 0x00, 0x10, 0x00, 0x00, 0x02, 0x00,
    0x40, 0x00, 0x00, 0x08, 0x00, 0x00, 0x01, 0x00, 0x00, 0xc0, 0x05, 0x00, 0x00, 0x04, 0x00, 0x80,
    0x00, 0x00, 0x10, 0x00, 0x00, 0x02, 0x00, 0x40, 0x00, 0x00, 0x08, 0x00, 0x00, 0x01, 0x00, 0x20,
    0x00, 0x00, 0x04, 0x00, 0x80, 0x00, 0x00, 0x10, 0x00, 0x00, 0x02, 0x00, 0x40, 0x00, 0x00, 0x08,
    0x00, 0x00, 0x01, 0x00, 0x20, 0x00, 0x00, 0x04, 0x00, 0x80, 0x00, 0x00, 0x10, 0x00, 0x00, 0x02,
    0x00, 0x40, 0x00, 0x00, 0x08, 0x00, 0x00, 0x01, 0x00, 0x20, 0x00, 0x00, 0x04, 0x00, 0x80, 0x00,
    0x00, 0x10, 0x00, 0x00, 0x02, 0x00, 0x40, 0x00, 0x00, 0x08, 0xc0, 0x87, 0x16, 0x6d, 0x6c, 0x05,
    0x47, 0x2c, 0x6d, 0xa3, 0xd4, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60,
    0x82,
        };
        MatrixHttp raw;
        raw.SetBaseUrl(hs.url);
        UltraCanvas::JSONValue login = UltraCanvas::JSONValue::MakeObject();
        login.Set("type", UltraCanvas::JSONValue("m.login.password"));
        login.Set("user", UltraCanvas::JSONValue("bob"));
        login.Set("password", UltraCanvas::JSONValue("bob-pass"));
        MatrixResponse in = raw.Await("POST", "/_matrix/client/v3/login", &login, 15000);
        CHECK(in.Ok());
        raw.SetToken(in.body["access_token"].GetString());
        const std::vector<uint8_t> face(kFace, kFace + sizeof(kFace));
        MatrixResponse up = raw.Upload("/_matrix/media/v3/upload?filename=face.png", "image/png", face, 15000);
        const std::string mxc = up.body["content_uri"].GetString();
        CHECK(up.Ok() && mxc.rfind("mxc://", 0) == 0);
        UltraCanvas::JSONValue avatar = UltraCanvas::JSONValue::MakeObject();
        avatar.Set("avatar_url", UltraCanvas::JSONValue(mxc));
        CHECK(raw.Await("PUT", "/_matrix/client/v3/profile/" + PathSegment("@bob:localhost") + "/avatar_url", &avatar,
                        15000).Ok());
        UltraIMEvent pictured;
        CHECK(aliceEvents.WaitFor([&](const UltraIMEvent& e) {
            return e.type == UltraIMEventType::ConversationUpdate && e.conversationId == dm.conversationId &&
                   !e.conversation.avatarPath.empty();
        }, &pictured, 60));
        const std::string bobFace = pictured.conversation.avatarPath;
        const std::vector<uint8_t> thumb = ReadBytes(bobFace);
        const bool png = thumb.size() > 8 && thumb[0] == 0x89 && thumb[1] == 'P';
        const bool jpeg = thumb.size() > 3 && thumb[0] == 0xFF && thumb[1] == 0xD8;
        CHECK(png || jpeg);
        bool listed = false;
        alice->FetchContacts([&](const UltraIMResult&, const std::vector<UltraIMContact>& list) {
            for (const auto& c : list) listed = listed || (c.contactId == "@bob:localhost" && c.avatarPath == bobFace);
        });
        CHECK(listed);
        bool beside = false;
        std::mutex m;
        std::condition_variable cv;
        bool done = false;
        alice->FetchMessages(dm.conversationId, "", 50, [&](const UltraIMResult&, const std::vector<UltraIMMessage>& list) {
            std::lock_guard<std::mutex> lock(m);
            for (const auto& msg : list) beside = beside || (!msg.isOwn && msg.senderAvatarPath == bobFace);
            done = true;
            cv.notify_all();
        });
        std::unique_lock<std::mutex> lock(m);
        cv.wait_for(lock, std::chrono::seconds(20), [&]() { return done; });
        CHECK(beside);
        std::printf("  profile picture: Bob's avatar_url fetched as a thumbnail at Alice's (%zu bytes)\n", thumb.size());
    }

    // A picture, a video and a file: uploaded (as ciphertext in an encrypted
    // room), the echo pointing at the file sent; Bob gets the picture by
    // itself, the video and the file when asked for, byte for byte.
    CHECK(UltraIM_HasCapability(alice->GetCapabilities(), UltraIMCapabilityFlags::ImageMessages));
    const std::vector<uint8_t> pictureBytes = WritePattern(base / "pic.png", 70000, 1);
    const std::vector<uint8_t> clipBytes = WritePattern(base / "clip.mp4", 200000, 2);
    const std::vector<uint8_t> notesBytes = WritePattern(base / "notes.pdf", 5000, 3);
    const std::string picture = UltraCanvas::PathToUtf8(base / "pic.png");
    const std::string clip = UltraCanvas::PathToUtf8(base / "clip.mp4");
    const std::string notes = UltraCanvas::PathToUtf8(base / "notes.pdf");
    UltraIMSendOptions oPic;
    oPic.clientMessageId = "alice-pic";
    CHECK(alice->SendImage(dm.conversationId, UltraCanvas::PathToUtf8(base / "missing.png"), "", oPic).code ==
          UltraIMResultCode::InvalidArgument);
    // (Its caption was corrected while it went up: Bob only ever sees the new one.)
    CHECK(ChangeOnTheWay("matrix", dm.conversationId, "alice-pic", "lokk", "look"));
    CHECK(alice->SendImage(dm.conversationId, picture, "lokk", oPic));
    UltraIMEvent picSent, picEcho, picGot, picHere;
    CHECK(aliceEvents.WaitFor([](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::MessageDelivered && e.message.clientMessageId == "alice-pic" &&
               e.deliveryStatus == UltraIMDeliveryStatus::Sent;
    }, &picSent));
    CHECK(aliceEvents.WaitFor([](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::MessageReceive && e.message.clientMessageId == "alice-pic";
    }, &picEcho));
    CHECK(picEcho.message.type == UltraIMMessageType::Image && picEcho.message.text == "look");
    CHECK(picEcho.message.attachment.fileName == "pic.png" && picEcho.message.attachment.localPath == picture);
    CHECK(picEcho.message.attachment.isDownloaded && picEcho.message.attachment.mimeType == "image/png");
    CHECK(bobEvents.WaitFor([](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::MessageReceive && e.message.type == UltraIMMessageType::Image;
    }, &picGot));
    CHECK(picGot.message.text == "look" && picGot.message.attachment.fileName == "pic.png");
    CHECK(picGot.message.attachment.remoteUrl.rfind("mxc://", 0) == 0);
    CHECK(picGot.message.attachment.fileSizeBytes == static_cast<int64_t>(pictureBytes.size()));
    CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::MessageUpdate && e.message.messageId == picGot.message.messageId &&
               e.message.attachment.isDownloaded;
    }, &picHere));
    CHECK(!picHere.message.attachment.localPath.empty() && ReadBytes(picHere.message.attachment.localPath) == pictureBytes);
    CHECK(picHere.message.attachment.localPath != picture);     // Bob's copy, in his cache
    // The caption changed once it is there, taken away and put back: the picture stays.
    for (const std::string caption : {"look here", "", "look"}) {
        CHECK(alice->EditMessage(dm.conversationId, picSent.message.messageId, caption));
        for (Events* log : {&aliceEvents, &bobEvents}) {
            UltraIMEvent changed;
            CHECK(log->WaitFor([&](const UltraIMEvent& e) {
                return e.type == UltraIMEventType::MessageUpdate && e.message.messageId == picGot.message.messageId &&
                       e.message.isEdited && e.message.text == caption;
            }, &changed));
            CHECK(changed.message.type == UltraIMMessageType::Image && changed.message.attachment.isDownloaded &&
                  changed.message.attachment.fileName == "pic.png");
        }
    }

    CHECK(alice->SendVideo(dm.conversationId, clip, "", UltraIMSendOptions()));
    UltraIMEvent clipGot;
    CHECK(bobEvents.WaitFor([](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::MessageReceive && e.message.type == UltraIMMessageType::Video;
    }, &clipGot));
    CHECK(clipGot.message.attachment.fileName == "clip.mp4" && !clipGot.message.attachment.isDownloaded);
    CHECK(clipGot.message.text.empty() && clipGot.message.attachment.mimeType == "video/mp4");
    UltraIMAttachment fetched;
    UltraIMResult fetchResult;
    CHECK(!WaitAttachment([&](UltraIMAttachmentCallback cb) { bob->DownloadAttachment(dm.conversationId, helloId, cb); },
                          fetched, &fetchResult));
    CHECK(fetchResult.code == UltraIMResultCode::NotFound);     // a text has none
    CHECK(WaitAttachment([&](UltraIMAttachmentCallback cb) {
        bob->DownloadAttachment(dm.conversationId, clipGot.message.messageId, cb);
    }, fetched));
    CHECK(fetched.isDownloaded && ReadBytes(fetched.localPath) == clipBytes && fetched.fileName == "clip.mp4");
    CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::MessageUpdate && e.message.messageId == clipGot.message.messageId &&
               e.message.attachment.isDownloaded;
    }));
    // Asked again: from disk.
    UltraIMAttachment fetchedAgain;
    CHECK(WaitAttachment([&](UltraIMAttachmentCallback cb) {
        bob->DownloadAttachment(dm.conversationId, clipGot.message.messageId, cb);
    }, fetchedAgain) && fetchedAgain.localPath == fetched.localPath);

    // A voice message: m.audio marked as one, with its length.
    {
        CHECK(UltraIM_HasCapability(alice->GetCapabilities(), UltraIMCapabilityFlags::VoiceNotes));
        WritePattern(base / "voice.ogg", 20000, 4);
        UltraIMSendOptions o;
        o.durationSeconds = 2.5;
        CHECK(alice->SendVoiceNote(dm.conversationId, UltraCanvas::PathToUtf8(base / "voice.ogg"), o));
        UltraIMEvent voiceGot;
        CHECK(bobEvents.WaitFor([](const UltraIMEvent& e) {
            return e.type == UltraIMEventType::MessageReceive && e.message.type == UltraIMMessageType::Audio;
        }, &voiceGot));
        CHECK(voiceGot.message.attachment.durationSeconds > 2.4 && voiceGot.message.attachment.durationSeconds < 2.6);
        CHECK(voiceGot.message.attachment.fileName == "voice.ogg");
    }

    CHECK(bob->SendFile(dm.conversationId, notes, UltraIMSendOptions()));
    UltraIMEvent notesGot;
    CHECK(aliceEvents.WaitFor([](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::MessageReceive && e.message.type == UltraIMMessageType::File;
    }, &notesGot));
    CHECK(notesGot.message.attachment.fileName == "notes.pdf" && notesGot.message.attachment.mimeType == "application/pdf");
    CHECK(WaitAttachment([&](UltraIMAttachmentCallback cb) {
        alice->DownloadAttachment(dm.conversationId, notesGot.message.messageId, cb);
    }, fetched));
    CHECK(ReadBytes(fetched.localPath) == notesBytes);
    // History brings the picture back with its file.
    {
        const auto recent = Fetch(*bob, dm.conversationId, 20);
        int pictures = 0;
        for (const auto& m : recent) {
            if (m.type == UltraIMMessageType::Image && m.attachment.isDownloaded) ++pictures;
        }
        CHECK(pictures == 1);
    }

    // Searching the room - an encrypted one, where the homeserver's own
    // search sees nothing: its history read and matched on this device.
    CHECK(UltraIM_HasCapability(bob->GetCapabilities(), UltraIMCapabilityFlags::SearchMessages));
    {
        UltraIMResult result;
        UltraIMSearchPage found = Search(*bob, dm.conversationId, "HELLO", UltraIMSearchKind::AnyKind, &result);
        CHECK(result && found.messages.size() == 1 && found.nextCursor.empty());
        if (!found.messages.empty()) CHECK(found.messages[0].text == "hello bob" && found.messages[0].messageId == helloId);
        found = Search(*bob, dm.conversationId, "", UltraIMSearchKind::Images);
        CHECK(found.messages.size() == 1);
        if (!found.messages.empty()) CHECK(found.messages[0].text == "look" && found.messages[0].attachment.fileName == "pic.png");
        CHECK(Search(*bob, dm.conversationId, "", UltraIMSearchKind::Videos).messages.size() == 1);
        CHECK(Search(*bob, dm.conversationId, "", UltraIMSearchKind::Media).messages.size() == 2);
        CHECK(Search(*alice, dm.conversationId, "notes", UltraIMSearchKind::Files).messages.size() == 1);
        CHECK(Search(*bob, dm.conversationId, "", UltraIMSearchKind::Links).messages.empty());
        CHECK(Search(*bob, dm.conversationId, "nowhere to be found").messages.empty());
        const UltraIMSearchPage all = Search(*bob, dm.conversationId, "");
        bool newestFirst = all.messages.size() >= 5;
        for (size_t i = 1; i < all.messages.size(); ++i)
            newestFirst = newestFirst && all.messages[i - 1].timestampMs >= all.messages[i].timestampMs;
        CHECK(newestFirst);
        Search(*bob, "", "hello", UltraIMSearchKind::AnyKind, &result);
        CHECK(!result && result.code == UltraIMResultCode::CapabilityMissing);     // one room at a time
        Search(*bob, "!nowhere:localhost", "hello", UltraIMSearchKind::AnyKind, &result);
        CHECK(!result && result.code == UltraIMResultCode::NotFound);
    }

    // The same through a room created unencrypted: the file travels in the
    // clear and the preview picture rides as thumbnail_url.
    if (e2ee) {
        alice->SetCreateEncrypted(false);
        UltraIMConversation plain;
        CHECK(WaitConversation([&](UltraIMConversationCallback cb) { alice->CreateGroup("Plain", {"@bob:localhost"}, cb); },
                               plain));
        alice->SetCreateEncrypted(true);
        CHECK(plain.isGroup && !plain.isEncrypted);
        CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) {
            return e.type == UltraIMEventType::ConversationUpdate && e.conversationId == plain.conversationId;
        }));
        // Bob joins by answering into the room; only then does its timeline reach him.
        UltraIMSendOptions oJoin;
        oJoin.clientMessageId = "bob-plain-join";
        CHECK(bob->SendText(plain.conversationId, "here", oJoin));
        CHECK(aliceEvents.WaitFor([&](const UltraIMEvent& e) {
            return IsReceived(e, "here") && e.conversationId == plain.conversationId;
        }));
        UltraIMSendOptions oPlain;
        oPlain.clientMessageId = "alice-plain-pic";
        CHECK(alice->SendImage(plain.conversationId, picture, "in the clear", oPlain));
        UltraIMEvent plainGot, plainHere;
        CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) {
            return e.type == UltraIMEventType::MessageReceive && e.conversationId == plain.conversationId &&
                   e.message.type == UltraIMMessageType::Image;
        }, &plainGot));
        CHECK(plainGot.message.text == "in the clear");
        CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) {
            return e.type == UltraIMEventType::MessageUpdate && e.message.messageId == plainGot.message.messageId &&
                   e.message.attachment.isDownloaded;
        }, &plainHere));
        CHECK(ReadBytes(plainHere.message.attachment.localPath) == pictureBytes);
        CHECK(alice->SendVideo(plain.conversationId, clip, "", UltraIMSendOptions()));
        UltraIMEvent plainClip;
        CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) {
            return e.type == UltraIMEventType::MessageReceive && e.conversationId == plain.conversationId &&
                   e.message.type == UltraIMMessageType::Video;
        }, &plainClip));
        UltraIMAttachment plainFetched;
        CHECK(WaitAttachment([&](UltraIMAttachmentCallback cb) {
            bob->DownloadAttachment(plain.conversationId, plainClip.message.messageId, cb);
        }, plainFetched));
        CHECK(ReadBytes(plainFetched.localPath) == clipBytes);
    }

    // An edit and a redaction reach Bob.
    CHECK(alice->EditMessage(dm.conversationId, helloId, "hello bob!"));
    CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::MessageUpdate && e.message.messageId == helloId &&
               e.message.text == "hello bob!" && e.message.isEdited;
    }));
    // Reactions (m.reaction, sent here as another client of Bob's would):
    // counted on the message per key, and gone again when redacted.
    {
        MatrixHttp raw;
        raw.SetBaseUrl(hs.url);
        UltraCanvas::JSONValue login = UltraCanvas::JSONValue::MakeObject();
        login.Set("type", UltraCanvas::JSONValue("m.login.password"));
        login.Set("user", UltraCanvas::JSONValue("bob"));
        login.Set("password", UltraCanvas::JSONValue("bob-pass"));
        MatrixResponse in = raw.Await("POST", "/_matrix/client/v3/login", &login, 15000);
        CHECK(in.Ok());
        raw.SetToken(in.body["access_token"].GetString());
        const std::string thumbs = "\xF0\x9F\x91\x8D", heart = "\xE2\x9D\xA4\xEF\xB8\x8F";
        auto react = [&](const std::string& key, const std::string& txn) {
            UltraCanvas::JSONValue relates = UltraCanvas::JSONValue::MakeObject();
            relates.Set("rel_type", UltraCanvas::JSONValue("m.annotation"));
            relates.Set("event_id", UltraCanvas::JSONValue(helloId));
            relates.Set("key", UltraCanvas::JSONValue(key));
            UltraCanvas::JSONValue content = UltraCanvas::JSONValue::MakeObject();
            content.Set("m.relates_to", relates);
            MatrixResponse sent = raw.Await("PUT", "/_matrix/client/v3/rooms/" + PathSegment(dm.conversationId) +
                                                       "/send/m.reaction/" + txn, &content, 15000);
            CHECK(sent.Ok());
            return sent.body["event_id"].GetString();
        };
        const std::string thumbsId = react(thumbs, "react-1");
        react(heart, "react-2");
        const std::vector<std::pair<std::string, int>> both = {{thumbs, 1}, {heart, 1}};
        CHECK(aliceEvents.WaitFor([&](const UltraIMEvent& e) {
            return e.type == UltraIMEventType::MessageUpdate && e.message.messageId == helloId &&
                   e.message.reactions == both && e.message.text == "hello bob!";
        }, nullptr, 30));
        UltraCanvas::JSONValue why = UltraCanvas::JSONValue::MakeObject();
        CHECK(raw.Await("PUT", "/_matrix/client/v3/rooms/" + PathSegment(dm.conversationId) + "/redact/" +
                                   PathSegment(thumbsId) + "/react-3", &why, 15000).Ok());
        const std::vector<std::pair<std::string, int>> left = {{heart, 1}};
        CHECK(aliceEvents.WaitFor([&](const UltraIMEvent& e) {
            return e.type == UltraIMEventType::MessageUpdate && e.message.messageId == helloId &&
                   e.message.reactions == left;
        }, nullptr, 30));
        raw.Await("POST", "/_matrix/client/v3/logout", nullptr, 15000);
    }
    UltraIMSendOptions o2;
    o2.clientMessageId = "alice-2";
    CHECK(alice->SendText(dm.conversationId, "oops", o2));
    UltraIMEvent oops;
    CHECK(bobEvents.WaitFor([](const UltraIMEvent& e) { return IsReceived(e, "oops"); }, &oops));
    // Matrix's rules: one's own message, for everyone (a redaction) - there is no "for me".
    CHECK(aliceEvents.WaitFor([](const UltraIMEvent& e) { return IsReceived(e, "oops"); }));
    UltraIMDeleteChoices choices = alice->GetDeleteChoices(dm.conversationId, oops.message.messageId);
    CHECK(choices.forEveryone && !choices.forMe);
    choices = bob->GetDeleteChoices(dm.conversationId, oops.message.messageId);
    CHECK(!choices.forEveryone && !choices.forMe);
    CHECK(alice->DeleteMessage(dm.conversationId, oops.message.messageId, UltraIMDeleteScope::ForMe).code ==
          UltraIMResultCode::CapabilityMissing);
    CHECK(alice->DeleteMessage(dm.conversationId, oops.message.messageId, UltraIMDeleteScope::ForEveryone));
    CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::MessageDelete && e.message.messageId == oops.message.messageId;
    }));

    // A reply knows what it answers.
    UltraIMSendOptions reply;
    reply.clientMessageId = "bob-2";
    reply.replyToMessageId = helloId;
    CHECK(bob->SendText(dm.conversationId, "hello to you", reply));
    UltraIMEvent answered;
    CHECK(aliceEvents.WaitFor([](const UltraIMEvent& e) { return IsReceived(e, "hello to you"); }, &answered));
    CHECK(answered.message.replyTo.messageId == helloId && answered.message.replyTo.senderId == "@alice:localhost");

    // A group: Bob is invited and answers into it.
    UltraIMConversation group;
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) {
        alice->CreateGroup("Team", {"@bob:localhost"}, cb);
    }, group));
    CHECK(group.isGroup && group.title == "Team" && group.isEncrypted == e2ee);
    CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::ConversationUpdate && e.conversationId == group.conversationId &&
               e.conversation.title == "Team" && e.conversation.isGroup;
    }));
    UltraIMSendOptions o3;
    o3.clientMessageId = "bob-3";
    CHECK(bob->SendText(group.conversationId, "hi team", o3));
    CHECK(aliceEvents.WaitFor([&](const UltraIMEvent& e) {
        return IsReceived(e, "hi team") && e.conversationId == group.conversationId;
    }));

    // The group after it is made: renamed, Bob kicked and invited back, and
    // Bob leaving it - each reaching the other side through the sync.
    const auto isGroupEvent = [&](const UltraIMEvent& e, UltraIMEventType type) {
        return e.type == type && e.conversationId == group.conversationId;
    };
    UltraIMConversation renamed;
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) {
        alice->RenameGroup(group.conversationId, "Crew", cb);
    }, renamed));
    CHECK(renamed.title == "Crew");
    CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) {
        return isGroupEvent(e, UltraIMEventType::ConversationUpdate) && e.conversation.title == "Crew";
    }));
    UltraIMResult kicked;
    CHECK(WaitResult([&](UltraIMResultCallback cb) {
        alice->RemoveGroupMember(group.conversationId, "@bob:localhost", cb);
    }, kicked) && kicked.success);
    CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) { return isGroupEvent(e, UltraIMEventType::ConversationRemove); }));
    bobEvents.Clear();
    UltraIMConversation invitedBack;
    CHECK(WaitConversation([&](UltraIMConversationCallback cb) {
        alice->AddGroupMembers(group.conversationId, {"@bob:localhost"}, cb);
    }, invitedBack));
    CHECK(!WaitConversation([&](UltraIMConversationCallback cb) {
        alice->AddGroupMembers(group.conversationId, {"bob"}, cb);
    }, none));
    CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) { return isGroupEvent(e, UltraIMEventType::ConversationUpdate); }));
    bobEvents.Clear();
    UltraIMResult left;
    CHECK(WaitResult([&](UltraIMResultCallback cb) { bob->LeaveConversation(group.conversationId, cb); }, left) &&
          left.success);
    CHECK(bobEvents.WaitFor([&](const UltraIMEvent& e) { return isGroupEvent(e, UltraIMEventType::ConversationRemove); }));

    // Plenty of history, then a fresh start from the stored session with a
    // short first sync: the older messages are paged back on request.
    for (int i = 0; i < 30; ++i) {
        UltraIMSendOptions o;
        o.clientMessageId = "bulk-" + std::to_string(i);
        alice->SendText(dm.conversationId, "message " + std::to_string(i), o);
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
    }
    CHECK(bobEvents.WaitFor([](const UltraIMEvent& e) { return IsReceived(e, "message 29"); }));
    alice->Shutdown();
    Events againEvents;
    auto again = std::make_unique<MatrixProvider>("matrix");
    MatrixTimings shortFirst = fast;
    shortFirst.initialTimelineLimit = 5;
    again->SetTimings(shortFirst);
    CHECK(again->Initialize(aliceConfig, againEvents.Sink()));
    CHECK(again->HasStoredSession());
    UltraIMCredentials resume;
    resume.loginType = UltraIMLoginType::UsernamePassword;
    CHECK(WaitResult([&](UltraIMResultCallback cb) { again->SignIn(resume, cb); }, r) && r);
    CHECK(again->GetLocalUserId() == "@alice:localhost");
    CHECK(againEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::ConversationUpdate && e.conversationId == dm.conversationId;
    }));
    std::vector<UltraIMMessage> page;
    std::mutex pageMutex;
    std::condition_variable pageCv;
    bool pageDone = false;
    again->FetchMessages(dm.conversationId, "", 25, [&](const UltraIMResult&, const std::vector<UltraIMMessage>& m) {
        std::lock_guard<std::mutex> lock(pageMutex);
        page = m;
        pageDone = true;
        pageCv.notify_all();
    });
    {
        std::unique_lock<std::mutex> lock(pageMutex);
        pageCv.wait_for(lock, std::chrono::seconds(30), [&]() { return pageDone; });
    }
    std::printf("  history: %zu messages paged back\n", page.size());
    CHECK(page.size() >= 25);
    if (!page.empty()) CHECK(page.back().text == "message 29");
    bool ordered = true;
    for (size_t i = 1; i < page.size(); ++i) ordered = ordered && page[i - 1].timestampMs <= page[i].timestampMs;
    CHECK(ordered);

    std::vector<UltraIMConversation> list;
    again->FetchConversations([&](const UltraIMResult&, const std::vector<UltraIMConversation>& l) { list = l; });
    CHECK(list.size() == (e2ee ? 3u : 2u));  // the DM, the Team group and, with E2EE built in, the Plain room

    // Bob goes: half a minute after his last sync the server says so, and
    // since when (last_active_ago).
    againEvents.Clear();
    bob->Shutdown();
    UltraIMEvent bobGone;
    CHECK(againEvents.WaitFor([&](const UltraIMEvent& e) {
        return e.type == UltraIMEventType::PresenceChange && e.contactId == "@bob:localhost" &&
               e.presence == UltraIMPresence::Offline;
    }, &bobGone, 90));
    const int64_t nowMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                              std::chrono::system_clock::now().time_since_epoch()).count();
    CHECK(bobGone.lastSeenMs > nowMs - 300000 && bobGone.lastSeenMs <= nowMs);
    again->FetchConversations([&](const UltraIMResult&, const std::vector<UltraIMConversation>& l) { list = l; });
    for (const UltraIMConversation& c : list)
        if (c.conversationId == dm.conversationId) CHECK(c.lastSeenMs == bobGone.lastSeenMs);
    std::printf("  last online: Bob, %lld s ago\n", static_cast<long long>((nowMs - bobGone.lastSeenMs) / 1000));

    again->Shutdown();
    if (e2ee) TestEncryption(hs.url, base, python);
    hs.Stop();
    fs::remove_all(base, ec);
#endif
}

} // namespace

int main() {
    UltraNet_Initialize();
    TestEndToEnd();
    std::printf("MatrixProviderTests: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
