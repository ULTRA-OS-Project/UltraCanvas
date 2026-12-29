// UltraAI/tests/test_pool_background.cpp
// The program without a window that shares this computer while UltraAI is
// closed (Apps/UltraAIApp/UltraAIPoolBackground.h), as a process of its own:
// this test again, with --pool-background. Beside it a pool and an AI
// service played on loopback ports, and settings folders of the test's.
//
// It answers with the key from the credential store, follows what UltraAI
// changes in its files, gives way to the owner's own AI in another program,
// gives way to a newer copy of itself, and ends when it is told to, when
// sharing or the startup entry is off, when its program was removed, and
// when it has nothing to do.
//
// Linux only: elsewhere the startup list is the account's own.
// Version: 0.1.0
// Last Modified: 2026-12-26
// Author: UltraAI Module

#include "UltraAIOwnUse.h"
#include "UltraAIPoolBackground.h"
#include "UltraAIPoolWorker.h"

#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasUtils.h"

#include <UltraVault/UltraVault.h>

#include <nlohmann/json.hpp>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <signal.h>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

using namespace UltraAIApp;
using nlohmann::json;
using State = UltraAI::PoolShareStatus::State;
namespace fs = std::filesystem;

namespace {

#define EXPECT_TRUE(cond) do { \
    if (!(cond)) { std::cerr << "FAIL: " #cond " at " << __FILE__ << ":" \
                  << __LINE__ << std::endl; Fail(); } \
} while (0)

std::vector<pid_t> started;
fs::path folder;

[[noreturn]] void Fail() {
    PoolBackgroundStatus says;
    if (ReadPoolBackgroundStatus(says)) std::cerr << "its status: " << says.status.detail << " / " << says.status.lastFailure << "\n";
    for (const pid_t pid : started) kill(pid, SIGKILL);
    std::_Exit(1);
}

template <typename Check>
bool Within(double seconds, Check check) {
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(static_cast<int>(seconds * 1000));
    while (std::chrono::steady_clock::now() < end) {
        if (check()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    return check();
}

struct Request {
    std::string path, authorization;
    json body;
};
struct Reply {
    int status = 200;
    std::string body, type = "application/json";
};

// One request a connection, each on a thread of its own.
class Server {
public:
    explicit Server(std::function<Reply(const Request&)> answer) : answer_(std::move(answer)) {
        listen_ = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
        sockaddr_in at{};
        at.sin_family = AF_INET;
        at.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        socklen_t size = sizeof(at);
        EXPECT_TRUE(bind(listen_, reinterpret_cast<sockaddr*>(&at), sizeof(at)) == 0 && listen(listen_, 16) == 0);
        EXPECT_TRUE(getsockname(listen_, reinterpret_cast<sockaddr*>(&at), &size) == 0);
        address = "http://127.0.0.1:" + std::to_string(ntohs(at.sin_port));
        std::thread([this] {
            for (;;) {
                const int s = accept4(listen_, nullptr, nullptr, SOCK_CLOEXEC);
                if (s >= 0) std::thread([this, s] { Serve(s); }).detach();
            }
        }).detach();                    // to the end of the test
    }
    std::string address;

private:
    void Serve(int s) {
        std::string data;
        char buffer[4096];
        size_t head = std::string::npos, length = 0;
        while (head == std::string::npos || data.size() < head + 4 + length) {
            const ssize_t n = recv(s, buffer, sizeof(buffer), 0);
            if (n <= 0) { close(s); return; }
            data.append(buffer, static_cast<size_t>(n));
            if (head != std::string::npos) continue;
            head = data.find("\r\n\r\n");
            if (head != std::string::npos) length = std::strtoul(Header(data.substr(0, head), "content-length").c_str(), nullptr, 10);
        }
        Request request;
        std::istringstream(data.substr(data.find(' ') + 1)) >> request.path;
        request.authorization = Header(data.substr(0, head), "authorization");
        request.body = json::parse(data.substr(head + 4, length), nullptr, false);
        const Reply r = answer_(request);
        const std::string out = "HTTP/1.1 " + std::to_string(r.status) + " Said\r\nContent-Type: " + r.type +
                                "\r\nContent-Length: " + std::to_string(r.body.size()) + "\r\nConnection: close\r\n\r\n" + r.body;
        for (size_t sent = 0; sent < out.size();) {
            const ssize_t n = send(s, out.data() + sent, out.size() - sent, MSG_NOSIGNAL);
            if (n <= 0) break;
            sent += static_cast<size_t>(n);
        }
        close(s);
    }
    static std::string Header(const std::string& head, const std::string& name) {
        std::istringstream lines(head);
        for (std::string line; std::getline(lines, line);) {
            const size_t colon = line.find(':');
            if (colon == std::string::npos) continue;
            std::string key = line.substr(0, colon);
            std::transform(key.begin(), key.end(), key.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            if (key != name) continue;
            std::string value = line.substr(colon + 1);
            value.erase(0, value.find_first_not_of(' '));
            while (!value.empty() && (value.back() == '\r' || value.back() == ' ')) value.pop_back();
            return value;
        }
        return {};
    }
    std::function<Reply(const Request&)> answer_;
    int listen_ = -1;
};

struct Played {
    std::mutex mutex;
    int connects = 0, disconnects = 0;
    std::string session;
    json hello;
    std::deque<json> questions;
    std::vector<json> events;
    std::vector<std::string> keys;      // the AI service was asked with

    Reply Pool(const Request& request) {
        if (request.authorization != "Bearer uapd_secret") return {401, R"({"error":"unauthorized"})"};
        std::unique_lock<std::mutex> lock(mutex);
        if (request.path == "/v1/worker/connect") {
            session = "s" + std::to_string(++connects);
            hello   = request.body;
            return {200, json{{"session", session}, {"status", "approved"}, {"poll_seconds", 1}, {"heartbeat_seconds", 1}}.dump()};
        }
        if (request.path == "/v1/worker/disconnect") {
            ++disconnects;
            session.clear();
            return {200, "{}"};
        }
        if (request.path == "/v1/worker/poll") {
            for (int i = 0; i < 20; ++i) {
                if (request.body["session"] != session) return {409, "{}"};
                if (!questions.empty()) {
                    const json job = questions.front();
                    questions.pop_front();
                    return {200, json{{"job", job}}.dump()};
                }
                lock.unlock();
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                lock.lock();
            }
            return {204, ""};
        }
        if (request.path.rfind("/v1/worker/jobs/", 0) == 0) {
            events.push_back(request.body);
            return {200, R"({"go_on":true})"};
        }
        return {404, "{}"};
    }
    Reply Service(const Request& request) {
        std::lock_guard<std::mutex> lock(mutex);
        keys.push_back(request.authorization);
        return {200,
                "data: {\"choices\":[{\"index\":0,\"delta\":{\"content\":\"Rayleigh scattering.\"},\"finish_reason\":null}]}\n\n"
                "data: {\"choices\":[{\"index\":0,\"delta\":{},\"finish_reason\":\"stop\"}],"
                "\"usage\":{\"prompt_tokens\":9,\"completion_tokens\":4,\"total_tokens\":13}}\n\n"
                "data: [DONE]\n\n", "text/event-stream"};
    }
    bool Connected() {
        std::lock_guard<std::mutex> lock(mutex);
        return !session.empty();
    }
    int Connects() {
        std::lock_guard<std::mutex> lock(mutex);
        return connects;
    }
    void Ask() {
        std::lock_guard<std::mutex> lock(mutex);
        events.clear();
        questions.push_back({{"id", "q"}, {"offer", "endpoint:cloud"}, {"model", "m"}, {"max_tokens", 100}, {"temperature", nullptr},
                             {"messages", {{{"role", "user"}, {"content", "Why is the sky blue?"}}}}});
    }
    std::string Answered() {
        std::lock_guard<std::mutex> lock(mutex);
        std::string words;
        for (const json& e : events) {
            if (e.contains("text")) words += e["text"].get<std::string>();
            if (e.contains("done")) return words;
        }
        return {};
    }
};

// As StartPoolBackground(), but a child whose end can be waited for.
pid_t Start(const std::string& program = "/proc/self/exe") {
    const pid_t pid = fork();
    if (pid == 0) {
        prctl(PR_SET_PDEATHSIG, SIGKILL);
        execl(program.c_str(), "test", kPoolBackgroundOption, static_cast<char*>(nullptr));
        _exit(127);
    }
    started.push_back(pid);
    return pid;
}

// How it ended; -1 while it still runs after `seconds`.
int Ended(pid_t pid, double seconds) {
    int status = 0;
    if (!Within(seconds, [&] { return waitpid(pid, &status, WNOHANG) == pid; })) return -1;
    started.erase(std::find(started.begin(), started.end(), pid));
    return WIFEXITED(status) ? WEXITSTATUS(status) : 1000 + WTERMSIG(status);
}

bool Says(State state) {
    PoolBackgroundStatus says;
    return PoolIsBeingShared() && ReadPoolBackgroundStatus(says) && says.version == ULTRAAI_APP_VERSION && says.status.state == state;
}

void WriteEndpoints(const std::string& address, const std::string& model) {
    std::ofstream(UltraCanvas::PathFromUtf8(PoolFile("endpoints.json"))) << json{{"endpoints", {{
        {"id", "cloud"}, {"name", "Cloud"}, {"provider", "openai"}, {"baseUrl", address + "/v1"}, {"model", model}, {"modes", {"chat"}}}}}}.dump();
}

void Test() {
    Played played;
    Server pool([&](const Request& r) { return played.Pool(r); });
    Server service([&](const Request& r) { return played.Service(r); });

    // Nothing joined: nothing to do, and nothing is made.
    EXPECT_TRUE(PoolBackgroundAvailable());
    EXPECT_TRUE(Ended(Start(), 10) == EXIT_FAILURE);
    EXPECT_TRUE(!fs::exists(UltraCanvas::PathFromUtf8(PoolFile("credentials.vault"))));

    // What UltraAI would have written.
    fs::create_directories(UltraCanvas::PathFromUtf8(PoolFile("x")).parent_path());
    EXPECT_TRUE(OpenCredentials());
    EXPECT_TRUE(SetPoolToken("uapd_secret"));
    EXPECT_TRUE(UltraVault::Put("ai.endpoint.cloud.api_key", UltraVault::SecretValue::FromString("first")).IsOk());
    WriteEndpoints(service.address, "m");
    PoolSettings settings;
    settings.address    = pool.address;
    settings.computerId = "this-one";
    settings.donorName  = "Ada";
    settings.offered    = {"endpoint:cloud"};
    settings.onlyWhenAway = false;
    settings.onlyOnMains  = false;
    settings.sharing    = true;
    EXPECT_TRUE(settings.Save());
    PoolSettings read;
    EXPECT_TRUE(read.Load() && read.address == pool.address && read.offered == settings.offered && read.sharing && !read.onlyOnMains);

    // Not in the startup list: not wanted.
    EXPECT_TRUE(!PoolBackgroundOn());
    EXPECT_TRUE(Ended(Start(), 10) == EXIT_FAILURE);
    std::string error;
    EXPECT_TRUE(SetPoolBackground(true, error) && PoolBackgroundOn());

    // It shares, and says so.
    pid_t pid = Start();
    EXPECT_TRUE(Within(15, [&] { return played.Connected() && Says(State::Waiting); }));
    {
        std::lock_guard<std::mutex> lock(played.mutex);
        EXPECT_TRUE(played.hello["offers"].size() == 1 && played.hello["offers"][0]["model"] == "m");
        EXPECT_TRUE(played.hello["computer"] == "this-one");
    }
    played.Ask();
    EXPECT_TRUE(Within(10, [&] { return played.Answered() == "Rayleigh scattering."; }));
    EXPECT_TRUE(played.keys.back() == "Bearer first");
    EXPECT_TRUE(Within(5, [] {
        PoolBackgroundStatus says;
        return ReadPoolBackgroundStatus(says) && says.status.answers == 1 && says.status.tokens > 0;
    }));

    // Only a limit changed: the same worker goes on.
    settings.onlyOnMains = true;
    settings.Save();
    std::this_thread::sleep_for(std::chrono::seconds(3));
    EXPECT_TRUE(played.Connects() == 1 && played.Connected());
    settings.onlyOnMains = false;
    settings.Save();
    // Another key, then another model: a new worker with them.
    EXPECT_TRUE(UltraVault::Put("ai.endpoint.cloud.api_key", UltraVault::SecretValue::FromString("second")).IsOk());
    EXPECT_TRUE(Within(10, [&] { return played.Connects() == 2 && Says(State::Waiting); }));
    played.Ask();
    EXPECT_TRUE(Within(10, [&] { return !played.Answered().empty(); }));
    EXPECT_TRUE(played.keys.back() == "Bearer second");
    WriteEndpoints(service.address, "another");
    EXPECT_TRUE(Within(10, [&] { return played.Connects() == 3; }));
    EXPECT_TRUE(played.hello["offers"][0]["model"] == "another");

    // A newer copy takes over, and the older one ends by itself.
    const pid_t newer = Start();
    EXPECT_TRUE(Ended(pid, 15) == EXIT_SUCCESS);
    EXPECT_TRUE(Within(15, [&] { return played.Connects() == 4 && Says(State::Waiting); }));

    // Told to end: it leaves the pool, and says nothing any more.
    kill(newer, SIGTERM);
    EXPECT_TRUE(Ended(newer, 15) == EXIT_SUCCESS);
    PoolBackgroundStatus says;
    EXPECT_TRUE(!played.Connected() && !PoolIsBeingShared() && !ReadPoolBackgroundStatus(says));

    // Killed: the lock is free, whatever its status still says.
    pid = Start();
    EXPECT_TRUE(Within(15, [&] { return Says(State::Waiting); }));
    kill(pid, SIGKILL);
    EXPECT_TRUE(Ended(pid, 10) == 1000 + SIGKILL);
    EXPECT_TRUE(!PoolIsBeingShared());

    // Sharing switched off, then the startup entry.
    pid = Start();
    EXPECT_TRUE(Within(15, [&] { return Says(State::Waiting); }));
    settings.sharing = false;
    settings.Save();
    EXPECT_TRUE(Ended(pid, 15) == EXIT_SUCCESS && !played.Connected());
    settings.sharing = true;
    settings.Save();
    pid = Start();
    EXPECT_TRUE(Within(15, [&] { return Says(State::Waiting); }));
    EXPECT_TRUE(SetPoolBackground(false, error) && !PoolBackgroundOn());
    EXPECT_TRUE(Ended(pid, 15) == EXIT_SUCCESS && !played.Connected());

    // UltraAI was removed while it ran.
    EXPECT_TRUE(SetPoolBackground(true, error));
    const fs::path copy = folder / "Program";
    fs::copy_file("/proc/self/exe", copy);
    pid = Start(UltraCanvas::PathToUtf8(copy));
    EXPECT_TRUE(Within(15, [&] { return Says(State::Waiting); }));
    fs::remove(copy);
    EXPECT_TRUE(Ended(pid, 25) == EXIT_SUCCESS && !played.Connected());

    // Started as UltraAI starts it; the owner's own AI in this program - and
    // for five minutes after - is noticed in that one.
    EXPECT_TRUE(SetPoolBackground(true, error) && StartPoolBackground(error));
    EXPECT_TRUE(Within(15, [&] { return played.Connected() && Says(State::Waiting); }));
    { const auto use = UltraAI::OwnUse::Begin(); }
    EXPECT_TRUE(Within(10, [&] { return !played.Connected() && Says(State::Resting); }));
    EXPECT_TRUE(ReadPoolBackgroundStatus(says) && says.status.ownUse);
    settings.sharing = false;
    settings.Save();
    EXPECT_TRUE(Within(15, [] { return !PoolIsBeingShared(); }));
}

} // namespace

int main(int argc, char** argv) {
    if (argc > 1 && std::string(argv[1]) == kPoolBackgroundOption) return RunPoolBackground();
    char name[] = "/tmp/ultraai-pool-background-XXXXXX";
    EXPECT_TRUE(mkdtemp(name) != nullptr);
    folder = UltraCanvas::PathFromUtf8(name);
    // Before anything asks for them; the program without a window inherits them.
    setenv("HOME", name, 1);
    setenv("XDG_CONFIG_HOME", (folder / "config").c_str(), 1);
    setenv("XDG_DATA_HOME", (folder / "data").c_str(), 1);
    setenv("XDG_CONFIG_DIRS", (folder / "none").c_str(), 1);
    setenv("OLLAMA_HOST", "127.0.0.1:1", 1);        // no Ollama of this computer's
    setenv("no_proxy", "127.0.0.1", 1);
    setenv("NO_PROXY", "127.0.0.1", 1);
    for (const char* other : {"ULTRAVAULT_FILE", "ULTRAVAULT_PASSPHRASE", "XDG_SESSION_ID", "SNAP", "FLATPAK_ID", "APPIMAGE"}) unsetenv(other);
    Test();
    std::error_code ec;
    fs::remove_all(folder, ec);
    std::cout << "UltraAI pool background: all tests passed" << std::endl;
    std::_Exit(0);                                  // the servers' threads
}
