// Tests/UltraIM/DirectTestSupport.h
// What the tests of ChatCube Direct share: counted checks, the events of a
// provider to wait for, a relay of their own on this computer
// (Server/ChatCubeRelay, started with the python3 it finds), people signed in
// at it. One test program includes it once.
// Version: 0.2.6 - FreePort can hold the port against the other test programs: two that ran at once started their
//                  relays on one port, and the second took the first one's relay for its own (Relay::Start)
// Version: 0.2.5 - the test relay texts four recovery links a day (DirectProviderTests asks for a third)
// Version: 0.2.4 - the test relay asks a puzzle for every new ID (UltraShield), so the tests' IDs solve one
// Version: 0.2.3 - PlanPortal, PlanPassFor: the test relay takes the passes of Server/ChatCubeRelay/tests/plan_passes.py
// Version: 0.2.2 - a relay that lets nobody chat before their e-mail address is confirmed (requireEmail)
// Version: 0.2.1 - OutboxLink, MailsTo: a line the relay is still writing is no mail yet; OutboxLinkTo: a mail's
//                  link by what it leads to
// Version: 0.2.4 - WaitUntil, Nap: on Windows too (DirectLinkTests.cpp)
// Version: 0.2.3 - MailsTo: how many e-mails the relay has sent to an address
// Version: 0.2.2 - the test relay lets one client begin more pairings than the 30 an hour of a real one
// Version: 0.2.1 - OutboxLink, OpenLink, SendLinkForm: the links the relay e-mails, from DirectProviderTests.cpp
// Version: 0.2.0 - Sql, SqlText, Say, Befriend, ChatOf, History, Quick: from DirectSecurityTests.cpp
// Version: 0.1.0 - from DirectProviderTests.cpp, for DirectSecurityTests.cpp too
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework
#pragma once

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
#include <fcntl.h>
#include <netinet/in.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

using namespace UltraIMDirect;

inline int g_failures = 0;
inline int g_checks = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        ++g_checks;                                                              \
        if (!(cond)) {                                                           \
            ++g_failures;                                                        \
            std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        }                                                                        \
    } while (0)

namespace fs = std::filesystem;

inline int ProcessId() {
#if defined(_WIN32)
    return _getpid();
#else
    return ::getpid();
#endif
}

inline fs::path TempDir(const std::string& name) {
    fs::path dir = fs::temp_directory_path() / ("ultraim-direct-" + name + "-" + std::to_string(ProcessId()));
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    return dir;
}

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

inline bool WaitResult(const std::function<void(UltraIMResultCallback)>& start, UltraIMResult& out, int seconds = 30) {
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

inline bool WaitConversation(const std::function<void(UltraIMConversationCallback)>& start, UltraIMConversation& out,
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

inline bool IsDelivered(const UltraIMEvent& e, const std::string& clientId, UltraIMDeliveryStatus status) {
    return e.type == UltraIMEventType::MessageDelivered && e.message.clientMessageId == clientId &&
           e.deliveryStatus == status;
}

// A file of `size` bytes that is not all the same, under `path`.
inline std::vector<uint8_t> WritePattern(const fs::path& path, size_t size, uint8_t seed) {
    std::vector<uint8_t> bytes(size);
    for (size_t i = 0; i < size; ++i) bytes[i] = static_cast<uint8_t>((i * 31 + seed) ^ (i >> 3));
    std::FILE* f = UltraCanvas::OpenFileUtf8(UltraCanvas::PathToUtf8(path), "wb");
    if (f) {
        std::fwrite(bytes.data(), 1, bytes.size(), f);
        std::fclose(f);
    }
    return bytes;
}

inline std::vector<uint8_t> ReadBytes(const std::string& path) {
    std::vector<uint8_t> out;
    std::FILE* f = UltraCanvas::OpenFileUtf8(path, "rb");
    if (!f) return out;
    uint8_t buffer[4096];
    size_t n = 0;
    while ((n = std::fread(buffer, 1, sizeof(buffer), f)) > 0) out.insert(out.end(), buffer, buffer + n);
    std::fclose(f);
    return out;
}

inline bool WaitAttachment(const std::function<void(UltraIMAttachmentCallback)>& start, UltraIMAttachment& out,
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

inline bool IsReceived(const UltraIMEvent& e, const std::string& text) {
    return e.type == UltraIMEventType::MessageReceive && e.message.text == text;
}

// Statements on a database file, one connection for all of them.
inline bool Sql(const fs::path& database, const std::vector<std::string>& statements) {
    UltraDbConnectionConfig config;
    config.name = "security-raw";
    config.driver = "sqlite";
    config.database = UltraCanvas::PathToUtf8(database);
    bool ok = static_cast<bool>(UltraDb_RegisterConnection(config));
    for (const std::string& statement : statements) {
        const UltraDbResult r = UltraDb_Exec("security-raw", statement);
        if (!r) std::fprintf(stderr, "  sql: %s\n    %s\n", r.message.c_str(), statement.substr(0, 200).c_str());
        ok = ok && r;
    }
    UltraDb_CloseConnection("security-raw");
    return ok;
}

inline std::string SqlText(const fs::path& database, const std::string& query) {
    UltraDbConnectionConfig config;
    config.name = "security-raw";
    config.driver = "sqlite";
    config.database = UltraCanvas::PathToUtf8(database);
    UltraDb_RegisterConnection(config);
    UltraDbResultSet rows;
    std::string out;
    if (UltraDb_Query("security-raw", query, rows)) {
        for (const auto& r : rows) out = r["x"].AsString();
    }
    UltraDb_CloseConnection("security-raw");
    return out;
}

inline bool WaitUntil(const std::function<bool()>& condition, int seconds = 20) {
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(seconds);
    while (std::chrono::steady_clock::now() < end) {
        if (condition()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    return condition();
}

inline void Nap(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

#if !defined(_WIN32)
// A loopback port nobody listens on, from the one given upwards. The pid
// alone chose the port before, and a build's test rows run several suites
// at once: another process held the port now and then, the relay's bind
// failed, and the end-to-end part failed with it.
// `held` keeps it from the other test programs until it is closed: a server
// started on the port takes a while to bind it, and a second program that
// finds it free in between starts its own there. A UDP socket on the same
// number says so - the server itself needs the TCP port alone.
inline int FreePort(int from, int* held = nullptr) {
    for (int port = from; port < from + 100; ++port) {
        const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
        if (fd < 0) return port;
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        addr.sin_port = htons(static_cast<uint16_t>(port));
        const bool isFree = ::bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof addr) == 0;
        ::close(fd);
        if (!isFree) continue;
        if (!held) return port;
        const int hold = ::socket(AF_INET, SOCK_DGRAM, 0);
        if (hold < 0) return port;
        if (::bind(hold, reinterpret_cast<sockaddr*>(&addr), sizeof addr) == 0) {
            ::fcntl(hold, F_SETFD, FD_CLOEXEC);     // this program's, not its server's
            *held = hold;
            return port;
        }
        ::close(hold);
    }
    return from;
}

// Why the relay's WebSocket cannot be used, or empty when it can. One raw
// upgrade of /v1/ws without a token: a relay that speaks WebSocket refuses
// it (403), while a uvicorn without a WebSocket library answers 404 (it says
// so once in its log, and every relayed check would fail after it: no
// presence, no push, no calls).
inline std::string WebSocketProblem(int port) {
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

// What the store's portal is to the test relay (relay 1.19: a phone number is
// confirmed only for an ID with a paid plan, which a pass of the portal says):
// Server/ChatCubeRelay/tests/plan_passes.py, with a key of its own kept in the
// relay's data folder. `what` is "keys" (the key is made; its JWKS document)
// or "pass" (a pass for the ChatCube ID `userId`). "" when it did not work.
inline std::string PlanPortal(const fs::path& relayData, const std::string& what, const std::string& userId = "") {
    const std::string command = std::string("cd '") + ULTRAIM_RELAY_DIR + "' && python3 tests/plan_passes.py " + what +
                                " '" + UltraCanvas::PathToUtf8(relayData / "plan_key.pem") + "' " + userId +
                                " 2>/dev/null";
    std::string out;
    if (FILE* pipe = popen(command.c_str(), "r")) {
        char buffer[4096];
        while (size_t n = std::fread(buffer, 1, sizeof(buffer), pipe)) out.append(buffer, n);
        pclose(pipe);
    }
    while (!out.empty() && (out.back() == '\n' || out.back() == '\r')) out.pop_back();
    return out;
}

// A pass saying that the owner of the ChatCube ID `userId` pays for a plan.
inline std::string PlanPassFor(const fs::path& relayData, const std::string& userId) {
    return PlanPortal(relayData, "pass", userId);
}

struct Relay {
    pid_t pid = -1;
    int heldPort = -1;     // FreePort: no other test program starts its relay on this one's port
    std::string url;
    std::string problem;   // why Start failed, for the one line that reports it
    // An ID chats once its e-mail address is confirmed. Off for the suites
    // that are about something else: their people give no address.
    bool requireEmail = false;

    bool Start(const fs::path& dataDir) {
        if (std::system("python3 -c 'import fastapi, uvicorn, cryptography' >/dev/null 2>&1") != 0) {
            problem = "no python3 with fastapi, uvicorn, cryptography";
            return false;
        }
        std::error_code made;
        fs::create_directories(dataDir, made);
        const std::string planKeys = PlanPortal(dataDir, "keys");
        if (planKeys.empty()) {
            problem = "the test portal's key could not be made (Server/ChatCubeRelay/tests/plan_passes.py)";
            return false;
        }
        // Three tries: the port is probed free, but another process can
        // still take it between the probe and the relay's bind. (Another
        // test program cannot: its relay would answer in this one's place.)
        for (int attempt = 0; attempt < 3; ++attempt) {
            const int port = FreePort(20000 + static_cast<int>(::getpid() % 20000) + attempt * 101, &heldPort);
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
                // What an SMS costs: whose plans count (PlanPortal), and an
                // ID recovered by its phone number handed over after four
                // seconds, not a day.
                setenv("CHATCUBE_RELAY_PLAN_ISSUER", "https://account.example.org", 1);
                setenv("CHATCUBE_RELAY_PLAN_KEYS", planKeys.c_str(), 1);
                setenv("CHATCUBE_RELAY_PHONE_RECOVERY_WAIT", "4", 1);
                // (The tests text one number three times in a run.)
                setenv("CHATCUBE_RELAY_RECOVERY_TEXTS_PER_DAY", "4", 1);
                // UltraShield: every ID these tests make costs a puzzle, a
                // small one (4096 tries) - and a run makes more of them from
                // this one address than a network may in an hour.
                setenv("CHATCUBE_RELAY_REGISTER_PUZZLE", "always", 1);
                setenv("CHATCUBE_RELAY_PUZZLE_BITS", "12", 1);
                setenv("CHATCUBE_RELAY_PUZZLE_MAX_BITS", "12", 1);
                setenv("CHATCUBE_RELAY_REGISTER_MOST_PER_HOUR", "100000", 1);
                // Every test's devices pair from this one address: more in a
                // run than one client may begin in an hour (30).
                setenv("CHATCUBE_RELAY_LINK_STARTS_PER_CLIENT", "1000", 1);
                setenv("CHATCUBE_RELAY_REQUIRE_EMAIL", requireEmail ? "1" : "0", 1);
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
        if (heldPort >= 0) ::close(heldPort);
        heldPort = -1;
    }
};

// The last link the relay e-mailed to `to` (the outbox's JSON line, its
// text), at most `seconds` waiting for the `count`th message.
inline std::string OutboxLink(const fs::path& outbox, const std::string& to, int count, int seconds = 10) {
    for (int waited = 0; waited < seconds * 10; ++waited) {
        std::ifstream in(outbox);
        std::string line, last;
        int found = 0;
        while (std::getline(in, line)) {
            // (A line the relay is still writing is no mail yet: its link would be cut short.)
            if (in.eof()) break;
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

// How many e-mails the relay has sent to `to` so far.
// The link of the first mail to `to`, after its first `after` mails, that
// leads to `page` ("/logout-device"): found by what it is, not by where it
// stands - a mail asked for the moment it is sent may not be the next one
// read. "" when none came in time.
inline std::string OutboxLinkTo(const fs::path& outbox, const std::string& to, const std::string& page, int after,
                                int seconds = 15) {
    for (int waited = 0; waited < seconds * 10; ++waited) {
        std::ifstream in(outbox);
        std::string line;
        int found = 0;
        while (std::getline(in, line)) {
            if (in.eof()) break;        // (a line still being written)
            if (line.find("\"channel\": \"email\"") == std::string::npos) continue;
            if (line.find("\"to\": \"" + to + "\"") == std::string::npos) continue;
            if (++found <= after) continue;
            const size_t at = line.find(page + "?token=");
            const size_t start = at == std::string::npos ? at : line.rfind("http", at);
            if (start == std::string::npos) continue;
            size_t end = at;
            while (end < line.size() && line[end] != '\\' && line[end] != '"' && line[end] != ' ') ++end;
            return line.substr(start, end - start);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    return std::string();
}

inline int MailsTo(const fs::path& outbox, const std::string& to) {
    std::ifstream in(outbox);
    std::string line;
    int found = 0;
    while (std::getline(in, line)) {
        if (in.eof()) break;        // (a line still being written)
        if (line.find("\"channel\": \"email\"") != std::string::npos &&
            line.find("\"to\": \"" + to + "\"") != std::string::npos)
            ++found;
    }
    return found;
}

// A link opened in a browser: its page (GET), and the page's form sent (POST).
inline int OpenLink(const std::string& link, std::string* page = nullptr) {
    UltraNetResponse response;
    UltraNetHttpOptions options;
    options.timeoutMs = 5000;
    UltraNet_HttpGet(link, response, options);          // a 410 is an answer too
    if (page) *page = response.GetBodyAsString();
    return response.statusCode;
}

// The button of such a page pressed: the link's token sent to `action` as the
// page's form does.
inline int SendLinkForm(const std::string& action, const std::string& link) {
    const size_t at = link.find("token=");
    if (at == std::string::npos) return 0;
    const std::string form = link.substr(at);        // token_urlsafe: nothing to escape
    UltraNetResponse response;
    UltraNetHttpOptions options;
    options.timeoutMs = 5000;
    UltraNet_HttpPost(action, std::vector<uint8_t>(form.begin(), form.end()), response, options);
    return response.statusCode;
}

inline UltraIMAccountProfile FetchProfile(DirectProvider& provider) {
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

// The key of a provider's database, from its vault.
inline StoreKey KeyOfStore(const fs::path& dir, const std::string& providerId) {
    UltraVault::DeviceKeyVault vault(UltraCanvas::PathToUtf8(dir),
                                     {"direct.vault", "com.cloverleaf.chatcube." + providerId + "."});
    std::string text;
    vault.Use([&](UltraVault::DeviceKeyVault& v) { v.Retrieve("store-key", text); });
    const std::vector<uint8_t> bytes = FromBase64(text);
    return bytes.empty() ? nullptr : std::make_shared<const UltraCryptSecureBuffer>(bytes.data(), bytes.size());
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
inline std::vector<uint8_t> WriteJpeg(const fs::path& path, size_t size, uint8_t seed) {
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

inline bool SetPicture(DirectProvider& who, const fs::path& file) {
    UltraIMAccountProfile profile = FetchProfile(who);
    profile.pictureChanged = true;
    profile.picturePath = UltraCanvas::PathToUtf8(file);
    UltraIMResult r;
    return WaitResult([&](UltraIMResultCallback cb) { who.UpdateAccountProfile(profile, cb); }, r) && r;
}

inline UltraIMResult Say(Person& from, const std::string& conversation, const std::string& text) {
    UltraIMSendOptions o;
    o.clientMessageId = UltraIM_NewClientMessageId();
    return from.provider->SendText(conversation, text, o);
}

inline bool Befriend(Person& a, Person& b) {
    UltraIMConversation chat;
    return WaitConversation([&](UltraIMConversationCallback cb) { a.provider->AddContact(b.id, cb); }, chat) &&
           WaitConversation([&](UltraIMConversationCallback cb) { b.provider->AddContact(a.id, cb); }, chat);
}

inline UltraIMConversation ChatOf(Person& p, const std::string& id) {
    UltraIMConversation out;
    p.provider->FetchConversations([&](const UltraIMResult&, const std::vector<UltraIMConversation>& list) {
        for (const auto& c : list) {
            if (c.conversationId == id) out = c;
        }
    });
    return out;
}

inline std::vector<UltraIMMessage> History(Person& p, const std::string& id) {
    std::vector<UltraIMMessage> out;
    p.provider->FetchMessages(id, "", 100, [&](const UltraIMResult&, const std::vector<UltraIMMessage>& m) { out = m; });
    return out;
}

inline ProviderTimings Quick() {
    ProviderTimings t;
    t.relayFallbackMs = 1000;
    t.linkTimeoutMs = 4000;
    t.lanDiscoveryMs = 0;
    return t;
}
#endif
