// UltraAI/tests/test_pool.cpp
// The Ultra AI Pool's client and worker (UltraAIPool.h) against a pool
// played in this process: addresses, reading the pool's page, joining, what
// a computer tells about itself, answering a question in parts, a question
// the pool withdraws, a model that fails (its message stays here), an API's
// daily limit kept over a restart, resting while somebody uses the
// computer, giving way at once to the owner's own use of AI - here, in
// another program that uses UltraAI and in Ollama -, a pool that has started again, a token that is not known, and
// stopping at any moment.
// The same worker against the real server: Server/UltraAIPool/tests/test_share.py.

#include "../pool/src/PoolInternal.h"
#include "UltraAIOwnUse.h"
#include "UltraAIPool.h"
#include "UltraAIStreamHandleBase.h"
#include "UltraCanvasPathUtf8.h"

#include <nlohmann/json.hpp>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <filesystem>
#include <iostream>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

using namespace UltraAI;
using nlohmann::json;
using State = PoolShareStatus::State;

namespace {

#define EXPECT_TRUE(cond) do { \
    if (!(cond)) { std::cerr << "FAIL: " #cond " at " << __FILE__ << ":" \
                  << __LINE__ << std::endl; std::abort(); } \
} while (0)

#define EXPECT_EQ(a, b) do { \
    if (!((a) == (b))) { std::cerr << "FAIL: " #a " == " #b " at " \
                  << __FILE__ << ":" << __LINE__ << " (got \"" << (a) \
                  << "\")" << std::endl; std::abort(); } \
} while (0)

template <typename Check>
bool Within(double seconds, Check check) {
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(static_cast<int>(seconds * 1000));
    while (std::chrono::steady_clock::now() < end) {
        if (check()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return check();
}

// A pool with one computer and a queue of questions. A request for a
// question is held for 0.2 s, on a thread of its own as UltraNet's is.
class PlayedPool : public ITransport {
public:
    ~PlayedPool() override { for (auto& t : threads_) t.join(); }

    TransportResponse Request(const TransportRequest& request, Error* outError) override {
        std::lock_guard<std::mutex> lock(mutex);
        TransportResponse r;
        if (Ends(request.url, "/api/ps")) {     // Ollama's, not the pool's
            r.statusCode = ollama.empty() ? 404 : 200;
            r.body = ollama;
            return r;
        }
        requests.push_back(request);
        const json body = json::parse(request.body.empty() ? "{}" : request.body);
        if (offline) {
            outError->code    = ErrorCode::NetworkError;
            outError->message = "no route to the pool";
            return r;
        }
        r.statusCode = 200;
        if (!Allowed(request)) {
            r.statusCode = 401;
            r.body = R"({"error":"unauthorized","error_description":"the token is not a donor's of this pool"})";
        } else if (Ends(request.url, "/v1/worker/connect")) {
            session = "s" + std::to_string(++connects);
            hello   = body;
            r.body  = json{{"session", session}, {"status", status}, {"poll_seconds", 0.2}, {"heartbeat_seconds", 0.1}}.dump();
        } else if (Ends(request.url, "/v1/worker/disconnect")) {
            ++disconnects;
            session.clear();
            r.body = R"({"disconnected":true})";
        } else if (request.url.find("/v1/worker/jobs/") != std::string::npos) {
            if (body["session"] != session) { r.statusCode = 409; return r; }
            if (loseReplies > 0) {              // it arrived, the answer to it did not
                --loseReplies;
                events.push_back(body);
                outError->code = ErrorCode::NetworkError;
                return r;
            }
            events.push_back(body);
            r.body = json{{"go_on", !withdrawn && !body.contains("done") && !body.contains("error")}}.dump();
        } else {
            r.statusCode = 404;
        }
        return r;
    }

    CancelFn ByteStream(const TransportRequest& request, ByteChunkCallback onChunk, SseCompleteCallback onComplete) override {
        auto cancelled = std::make_shared<std::atomic<bool>>(false);
        threads_.emplace_back([this, request, onChunk, onComplete, cancelled] {
            const json body = json::parse(request.body);
            Error error;
            int code = 204;
            for (int i = 0; i < 40 && !cancelled->load(); ++i) {
                {
                    std::lock_guard<std::mutex> lock(mutex);
                    if (offline) { error.code = ErrorCode::NetworkError; code = 0; break; }
                    if (body["session"] != session) { code = 409; break; }
                    if (!questions.empty()) {
                        onChunk(json{{"job", questions.front()}}.dump());
                        questions.pop_front();
                        code = 200;
                        break;
                    }
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
            if (cancelled->load()) { error.code = ErrorCode::Cancelled; code = 0; }
            onComplete(error, code);
        });
        return [cancelled] { cancelled->store(true); };
    }

    CancelFn SseStream(const TransportRequest&, SseEventCallback, SseCompleteCallback) override { return [] {}; }

    void Ask(const std::string& id, const std::string& offer, const std::string& question, int maxTokens = 100) {
        std::lock_guard<std::mutex> lock(mutex);
        questions.push_back({{"id", id}, {"offer", offer}, {"model", "m"}, {"max_tokens", maxTokens}, {"temperature", nullptr},
                             {"messages", {{{"role", "system"}, {"content", "Be kind."}}, {{"role", "user"}, {"content", question}}}}});
    }
    // The words that came, each part counted once, and how it ended.
    std::string Answered(json* end = nullptr) {
        std::lock_guard<std::mutex> lock(mutex);
        std::string words;
        int next = 0;
        for (const json& e : events) {
            if (e.contains("text") && e["part"].get<int>() >= next) {
                next = e["part"].get<int>() + 1;
                words += e["text"].get<std::string>();
            }
            if (end && (e.contains("done") || e.contains("error"))) *end = e;
        }
        return words;
    }
    template <typename T> T Get(T PlayedPool::*member) {
        std::lock_guard<std::mutex> lock(mutex);
        return this->*member;
    }

    std::mutex mutex;
    std::vector<TransportRequest> requests;
    std::deque<json>  questions;
    std::vector<json> events;
    json        hello;
    std::string session, status = "approved", token = "uapd_secret";
    std::string ollama;             // what an Ollama of this computer says; empty: there is none
    int  connects = 0, disconnects = 0, loseReplies = 0;
    bool offline = false, withdrawn = false;

private:
    static bool Ends(const std::string& s, const std::string& end) {
        return s.size() >= end.size() && s.compare(s.size() - end.size(), end.size(), end) == 0;
    }
    bool Allowed(const TransportRequest& request) const {
        for (const auto& [name, value] : request.headers) {
            if (name == "Authorization") return value == "Bearer " + token;
        }
        return false;
    }
    std::vector<std::thread> threads_;
};

// A model that says `words`, one each `pause`, on a thread of its own.
struct Script {
    std::vector<std::string> words{"Rayleigh ", "scattering."};
    int  pauseMs = 1;
    int  loadMs = 0;
    Error error;
    std::atomic<int> cancels{0};
    std::mutex mutex;
    std::vector<ChatRequest> asked;
};

class PlayedModel : public ITextLLM {
public:
    explicit PlayedModel(std::shared_ptr<Script> s) : script_(std::move(s)) {}
    ProviderCapabilities GetCapabilities() const override { return {}; }
    ChatResponse Chat(const ChatRequest&) override { return {}; }
    std::future<ChatResponse> ChatAsync(const ChatRequest&) override { return {}; }
    int32_t CountTokens(const std::string&, const std::vector<Message>&) override { return 0; }
    StreamHandle ChatStream(const ChatRequest& request, StreamCallback onEvent) override {
        auto s = script_;
        std::this_thread::sleep_for(std::chrono::milliseconds(s->loadMs));
        {
            std::lock_guard<std::mutex> lock(s->mutex);
            s->asked.push_back(request);
        }
        auto handle = std::make_shared<StreamHandleBase>();
        std::thread([s, handle, onEvent] {
            StreamEvent e;
            for (const std::string& w : s->words) {
                std::this_thread::sleep_for(std::chrono::milliseconds(s->pauseMs));
                if (handle->IsCancelled()) {
                    ++s->cancels;
                    e.kind = StreamEventKind::Error;
                    e.error.code = ErrorCode::Cancelled;
                    onEvent(e);
                    return;
                }
                e.kind = StreamEventKind::TextDelta;
                e.textDelta = w;
                onEvent(e);
            }
            e = {};
            if (!s->error.IsOk()) {
                e.kind  = StreamEventKind::Error;
                e.error = s->error;
            } else {
                e.kind = StreamEventKind::Done;
                e.finishReason = FinishReason::Stop;
                e.usage.inputTokens  = 10;
                e.usage.outputTokens = 4;
            }
            onEvent(e);
        }).detach();
        return handle;
    }

private:
    std::shared_ptr<Script> script_;
};

struct Bench {
    std::shared_ptr<PlayedPool> pool   = std::make_shared<PlayedPool>();
    std::shared_ptr<Script>     script = std::make_shared<Script>();
    std::shared_ptr<std::atomic<bool>> ownUse = std::make_shared<std::atomic<bool>>(false);
    PoolShareOptions            options;

    Bench() {
        options.address    = "https://pool.example.org/";
        options.token      = "uapd_secret";
        options.computerId = "this-one";
        options.hardware   = {"win-x64", 32ull << 30, "Intel(R) Arc(TM) Graphics", 16ull << 30, "Intel(R) AI Boost"};
        PoolOffer offer;
        offer.id = "local";
        offer.model = "gemma-4-e4b-q4";
        offer.runsOn = "gpu";
        offer.contextWindow = 8192;
        offer.provider.providerId = "local";
        offer.provider.defaultModel = "gemma-4-e4b-q4";
        options.offers = {offer};
        options.transport = pool;
        options.secondsScale = 0.02;
        options.ownUse = [u = ownUse] { return u->load(); };
        options.makeLLM = [s = script](const ProviderConfig&, Error*) { return std::make_unique<PlayedModel>(s); };
    }
};

void TestAddresses() {
    std::string why;
    EXPECT_EQ(PoolAddress(" pool.example.org/ "), "https://pool.example.org");
    EXPECT_EQ(PoolAddress("HTTPS://Pool.Example.org:8443/chat#key=x"), "https://pool.example.org:8443");
    EXPECT_EQ(PoolAddress("http://127.0.0.1:8795"), "http://127.0.0.1:8795");
    EXPECT_EQ(PoolAddress("http://localhost"), "http://localhost");
    EXPECT_EQ(PoolAddress("http://[::1]:8795/"), "http://[::1]:8795");
    EXPECT_EQ(PoolAddress("http://pool.example.org", &why), "");
    EXPECT_EQ(why, "not https");
    EXPECT_EQ(PoolAddress("http://localhost.evil.org"), "");
    EXPECT_EQ(PoolAddress("https://user@pool.example.org"), "");
    EXPECT_EQ(PoolAddress("ftp://pool.example.org"), "");
    EXPECT_EQ(PoolAddress("a pool"), "");
    EXPECT_EQ(PoolAddress("  "), "");
}

void TestClient() {
    auto transport = std::make_shared<ScriptedTransport>();
    auto answer = [&](int status, const json& body) {
        TransportResponse r;
        r.statusCode = status;
        r.body = body.dump();
        transport->ScriptResponse(r);
    };
    PoolClient client("pool.example.org", "", transport);
    answer(200, {{"capacity", {{"computers", 3}, {"apis", 1}, {"tokens_per_second", 41.5}, {"memory_bytes", 34359738368}, {"npus", 2},
                               {"models", {{{"model", "gemma-4-e4b-q4"}, {"offers", 3}, {"tokens_per_second", 20.5}}}}}},
                 {"institutions", 2}, {"given", {{"today", {{"answers", 7}}}, {"ever", {{"answers", 900}}}}},
                 {"offers", {{{"latitude", 53.0}, {"longitude", 13.0}, {"country", "Germany"}, {"computers", 2}, {"apis", 1}, {"tokens_per_second", 30}}}},
                 {"users", {{{"name", "University of Test"}, {"kind", "university"}, {"latitude", 5.7}, {"longitude", 1e9}, {"active_today", true}}}},
                 {"last_day", {{{"at", "2026-12-25T21:45:00Z"}, {"computers", 3}, {"apis", 1}, {"tokens_per_second", 41.5}}}}});
    PoolCapacity c;
    EXPECT_TRUE(client.GetCapacity(c).IsOk());
    EXPECT_EQ(c.computers, 3);
    EXPECT_EQ(c.memoryBytes, 34359738368ull);
    EXPECT_EQ(c.answersToday, 7);
    EXPECT_EQ(c.models.at(0).model, "gemma-4-e4b-q4");
    EXPECT_EQ(c.places.size(), 2u);
    EXPECT_TRUE(c.places[0].offer && c.places[0].computers == 2);
    EXPECT_TRUE(!c.places[1].offer && c.places[1].activeToday);
    EXPECT_EQ(c.places[1].longitude, 180.0);            // held to the world
    EXPECT_EQ(c.lastDay.at(0).unixTime, 1798235100);
    EXPECT_TRUE(transport->Requests()[0].headers.empty());

    // Something else answers there.
    answer(200, {{"hello", "world"}});
    EXPECT_EQ(client.GetCapacity(c).message, "this is not an Ultra AI Pool");
    answer(200, {{"capacity", 7}});
    EXPECT_TRUE(!client.GetCapacity(c).IsOk());
    // Lists of the wrong shape are no reason to fall over.
    answer(200, {{"capacity", {{"computers", "three"}, {"models", 5}}}, {"offers", {1, "x", nullptr}}, {"users", "none"}, {"last_day", {{"at", 3}}}});
    EXPECT_TRUE(client.GetCapacity(c).IsOk());
    EXPECT_EQ(c.computers, 0);

    PoolDonor donor, made;
    donor.name = "Ada";
    donor.hasPosition = true;
    donor.latitude = 52.5;
    donor.longitude = 13.4;
    std::string token;
    answer(403, {{"error", "invalid_invite"}, {"error_description", "the invitation is not valid or was used up"}});
    const Error refused = client.Join(donor, "UAP-INVITE-X", made, token);
    EXPECT_EQ(refused.providerCode, "invalid_invite");
    EXPECT_EQ(refused.message, "the invitation is not valid or was used up");
    answer(201, {{"donor", {{"id", "d1"}, {"name", "Ada"}, {"status", "pending"}, {"latitude", 53.0}, {"longitude", 13.0}, {"on_map", true}}},
                 {"token", "uapd_new"}});
    EXPECT_TRUE(client.Join(donor, "", made, token).IsOk());
    EXPECT_EQ(token, "uapd_new");
    EXPECT_EQ(made.status, "pending");
    EXPECT_TRUE(!json::parse(transport->Requests().back().body).contains("invite"));
    // From here on it is the donor's own token.
    answer(200, {{"id", "d1"}, {"status", "approved"}, {"given", {{"answers", 12}, {"tokens", 3400}}}, {"given_today", {{"answers", 2}, {"tokens", 90}}}});
    EXPECT_TRUE(client.GetDonor(made).IsOk());
    EXPECT_EQ(made.tokens, 3400);
    EXPECT_EQ(made.answersToday, 2);
    EXPECT_EQ(transport->Requests().back().headers.at(0).second, "Bearer uapd_new");

    PoolClient insecure("http://pool.example.org", "x", transport);
    const size_t before = transport->Requests().size();
    EXPECT_TRUE(!insecure.GetCapacity(c).IsOk());
    EXPECT_EQ(transport->Requests().size(), before);    // nothing went out
}

void TestAnswering() {
    Bench b;
    b.script->words = {"Der Himmel ist blau, gr\xC3", "\xBC", "n ist er nie. "};      // half a character at a time
    b.script->loadMs = 250;                             // longer than two signs of life
    PoolShare share(b.options);
    b.pool->Ask("j1", "local", "Why is the sky blue?", 5000);
    share.Start();
    json end;
    EXPECT_TRUE(Within(5, [&] { b.pool->Answered(&end); return end.contains("done"); }));
    EXPECT_EQ(b.pool->Answered(), "Der Himmel ist blau, gr\xC3\xBCn ist er nie. ");
    EXPECT_EQ(end["done"]["output_tokens"].get<int>(), 4);
    EXPECT_EQ(end["done"]["finish_reason"].get<std::string>(), "stop");
    {
        std::lock_guard<std::mutex> lock(b.pool->mutex);
        EXPECT_TRUE(!b.pool->events.front().contains("text"));     // a sign of life while the model loaded
        const json& hello = b.pool->hello;
        EXPECT_EQ(hello["computer"].get<std::string>(), "this-one");
        EXPECT_EQ(hello["hardware"]["npu"].get<std::string>(), "Intel(R) AI Boost");
        EXPECT_EQ(hello["offers"][0]["kind"].get<std::string>(), "model");
        EXPECT_EQ(hello["offers"][0]["context"].get<int>(), 8192);
    }
    {
        std::lock_guard<std::mutex> lock(b.script->mutex);
        const ChatRequest& asked = b.script->asked.at(0);
        EXPECT_EQ(asked.model, "gemma-4-e4b-q4");
        EXPECT_EQ(asked.messages.size(), 2u);
        EXPECT_TRUE(asked.messages[0].role == Role::System && asked.messages[1].role == Role::User);
        EXPECT_EQ(asked.sampling.maxOutputTokens.value(), 2048);     // this computer's own limit
        EXPECT_TRUE(!asked.sampling.temperature.has_value());
        EXPECT_TRUE(asked.tools.empty());
    }
    EXPECT_TRUE(Within(2, [&] { return share.GetStatus().state == State::Waiting; }));
    EXPECT_EQ(share.GetStatus().answers, 1);
    EXPECT_EQ(share.TokensToday("local"), 14);
    // The second question, and a reply lost on the way: the part goes out
    // again under its number.
    b.script->loadMs = 0;
    { std::lock_guard<std::mutex> lock(b.pool->mutex); b.pool->events.clear(); b.pool->loseReplies = 2; }
    b.pool->Ask("j2", "local", "Again");
    end = {};
    EXPECT_TRUE(Within(5, [&] { b.pool->Answered(&end); return end.contains("done") && share.GetStatus().answers == 2; }));
    EXPECT_EQ(b.pool->Answered(), "Der Himmel ist blau, gr\xC3\xBCn ist er nie. ");
    share.Stop();
    share.Wait();
    EXPECT_TRUE(share.GetStatus().state == State::Stopped);
    EXPECT_EQ(b.pool->Get(&PlayedPool::disconnects), 1);
    EXPECT_EQ(b.pool->Get(&PlayedPool::connects), 1);
}

void TestWithdrawnQuestion() {
    Bench b;
    b.script->words.assign(2000, "word ");
    b.script->pauseMs = 2;
    PoolShare share(b.options);
    share.Start();
    b.pool->Ask("j1", "local", "A long one");
    EXPECT_TRUE(Within(5, [&] { return !b.pool->Answered().empty(); }));
    { std::lock_guard<std::mutex> lock(b.pool->mutex); b.pool->withdrawn = true; }
    EXPECT_TRUE(Within(5, [&] { return b.script->cancels.load() == 1; }));
    EXPECT_TRUE(Within(2, [&] { return share.GetStatus().state == State::Waiting; }));
}

void TestFailureKeepsItsWordsHere() {
    Bench b;
    b.script->words.clear();
    b.script->error.code = ErrorCode::ProviderError;
    b.script->error.message = "cannot read C:\\Users\\ada\\models\\gemma.gguf";
    PoolShare share(b.options);
    share.Start();
    b.pool->Ask("j1", "local", "Hello");
    json end;
    EXPECT_TRUE(Within(5, [&] { b.pool->Answered(&end); return end.contains("error"); }));
    EXPECT_EQ(end["error"]["code"].get<std::string>(), "engine");
    EXPECT_TRUE(end.dump().find("ada") == std::string::npos);
    EXPECT_TRUE(Within(2, [&] { return share.GetStatus().lastFailure == b.script->error.message; }));
    // An API that has given enough says so as such.
    { std::lock_guard<std::mutex> lock(b.pool->mutex); b.pool->events.clear(); }
    b.script->error.code = ErrorCode::RateLimited;
    b.pool->Ask("j2", "local", "Hello");
    end = {};
    EXPECT_TRUE(Within(5, [&] { b.pool->Answered(&end); return end.contains("error"); }));
    EXPECT_EQ(end["error"]["code"].get<std::string>(), "rate_limited");
}

void TestApiOffers() {
    namespace fs = std::filesystem;
    const fs::path file = fs::temp_directory_path() / ("ultraai-pool-test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".json");
    Bench b;
    PoolOffer& offer = b.options.offers[0];
    offer.kind = PoolOffer::Kind::Api;
    offer.id = "api";
    offer.dailyTokens = 20;
    b.options.usageFile = UltraCanvas::PathToUtf8(file);
    {
        // Not confirmed: not offered, and the pool is not even called.
        PoolShare share(b.options);
        share.Start();
        EXPECT_TRUE(Within(2, [&] { return share.GetStatus().state == State::Resting; }));
        EXPECT_EQ(b.pool->Get(&PlayedPool::connects), 0);
    }
    offer.termsConfirmed = true;
    {
        PoolShare share(b.options);
        share.Start();
        b.pool->Ask("j1", "api", "One");
        b.pool->Ask("j2", "api", "Two");
        b.pool->Ask("j3", "api", "Three");
        // 14 tokens, 28 tokens: over the 20 it gives a day.
        EXPECT_TRUE(Within(5, [&] { return share.GetStatus().limitReached; }));
        EXPECT_EQ(share.TokensToday("api"), 28);
        EXPECT_EQ(b.pool->questions.size(), 1u);
        EXPECT_EQ(b.pool->hello["offers"][0]["kind"].get<std::string>(), "api");
        EXPECT_TRUE(b.pool->hello["offers"][0]["terms_confirmed"].get<bool>());
    }
    {
        PoolShare again(b.options);                     // a restart does not start the day again
        EXPECT_EQ(again.TokensToday("api"), 28);
    }
    fs::remove(file);
}

void TestRestingWhileInUse() {
    Bench b;
    auto inUse = std::make_shared<std::atomic<bool>>(true);
    b.options.mayWork = [inUse](const PoolOffer&) { return inUse->load() ? std::string("you are using the computer") : std::string(); };
    PoolShare share(b.options);
    share.Start();
    EXPECT_TRUE(Within(2, [&] { return share.GetStatus().state == State::Resting; }));
    EXPECT_EQ(share.GetStatus().detail, "you are using the computer");
    EXPECT_EQ(b.pool->Get(&PlayedPool::connects), 0);
    inUse->store(false);
    EXPECT_TRUE(Within(2, [&] { return share.GetStatus().state == State::Waiting; }));
    // Back at the computer: a question that comes now is given back.
    inUse->store(true);
    b.pool->Ask("j1", "local", "Hello");
    EXPECT_TRUE(Within(3, [&] { return share.GetStatus().state == State::Resting; }));
    EXPECT_EQ(b.pool->Get(&PlayedPool::disconnects), 1);
    std::lock_guard<std::mutex> lock(b.script->mutex);
    EXPECT_TRUE(b.script->asked.empty());
}

// The owner's own AI: nothing is offered while it works, and an answer to
// the pool breaks off for it - in every state the worker can be in.
void TestOwnUseComesFirst() {
    // While it waits for a question: it leaves the pool, and comes back.
    Bench b;
    auto rests = std::make_shared<std::atomic<int>>(0);
    b.options.onRest = [rests] { ++*rests; };
    {
        PoolShare share(b.options);
        share.Start();
        EXPECT_TRUE(Within(2, [&] { return share.GetStatus().state == State::Waiting; }));
        EXPECT_EQ(rests->load(), 0);
        b.ownUse->store(true);
        EXPECT_TRUE(Within(1, [&] { return share.GetStatus().state == State::Resting; }));
        EXPECT_TRUE(share.GetStatus().ownUse && !share.GetStatus().limitReached);
        EXPECT_TRUE(Within(1, [&] { return b.pool->Get(&PlayedPool::disconnects) == 1; }));
        EXPECT_TRUE(Within(1, [&] { return rests->load() > 0; }));          // the memory is free
        b.pool->Ask("early", "local", "Hello");
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        EXPECT_EQ(b.pool->Get(&PlayedPool::connects), 1);
        b.ownUse->store(false);
        EXPECT_TRUE(Within(2, [&] { return share.GetStatus().answers == 1; }));
        EXPECT_TRUE(!share.GetStatus().ownUse);
    }
    // In the middle of an answer: it breaks off, the pool hears that this
    // computer has left (and asks another), and no failure is told.
    Bench speaking;
    speaking.script->words.assign(5000, "word ");
    {
        PoolShare share(speaking.options);
        share.Start();
        speaking.pool->Ask("j1", "local", "Hello");
        EXPECT_TRUE(Within(2, [&] { return !speaking.pool->Answered().empty(); }));
        const auto begun = std::chrono::steady_clock::now();
        speaking.ownUse->store(true);
        EXPECT_TRUE(Within(1, [&] { return speaking.script->cancels.load() == 1; }));
        EXPECT_TRUE(std::chrono::steady_clock::now() - begun < std::chrono::milliseconds(600));
        EXPECT_TRUE(Within(1, [&] { return speaking.pool->Get(&PlayedPool::disconnects) == 1; }));
        json end;
        speaking.pool->Answered(&end);
        EXPECT_TRUE(end.is_null());
        EXPECT_TRUE(Within(1, [&] { return share.GetStatus().ownUse; }));
        EXPECT_TRUE(share.GetStatus().lastFailure.empty());
        EXPECT_EQ(share.GetStatus().answers, 0);
        EXPECT_TRUE(share.TokensToday("local") > 0);        // given all the same
    }
    // While the model is being loaded.
    Bench loading;
    loading.script->loadMs = 700;
    {
        PoolShare share(loading.options);
        share.Start();
        loading.pool->Ask("j1", "local", "Hello");
        EXPECT_TRUE(Within(2, [&] { return share.GetStatus().state == State::Answering; }));
        loading.ownUse->store(true);
        EXPECT_TRUE(Within(0.6, [&] { return share.GetStatus().ownUse; }));
        EXPECT_TRUE(Within(2, [&] { return loading.script->cancels.load() == 1; }));
    }
    // From the first moment on, also for an AI service.
    Bench atOnce;
    atOnce.ownUse->store(true);
    atOnce.options.offers[0].kind = PoolOffer::Kind::Api;
    atOnce.options.offers[0].termsConfirmed = true;
    PoolShare share(atOnce.options);
    share.Start();
    EXPECT_TRUE(Within(1, [&] { return share.GetStatus().ownUse; }));
    EXPECT_EQ(atOnce.pool->Get(&PlayedPool::connects), 0);
}

// The rule as it is without a test's word for it: what UltraAI marks.
void TestOwnUseIsNoticed() {
    Bench b;
    b.options.ownUse = nullptr;
    // What the model is asked for the pool is the pool's: the worker marks
    // nothing, wherever the asking happens.
    auto marked = std::make_shared<std::atomic<bool>>(false);
    b.options.makeLLM = [s = b.script, marked](const ProviderConfig&, Error*) {
        struct Marks : PlayedModel {
            Marks(std::shared_ptr<Script> s, std::shared_ptr<std::atomic<bool>> m) : PlayedModel(std::move(s)), marked(std::move(m)) {}
            StreamHandle ChatStream(const ChatRequest& r, StreamCallback e) override {
                if (OwnUse::Begin()) marked->store(true);
                return PlayedModel::ChatStream(r, std::move(e));
            }
            std::shared_ptr<std::atomic<bool>> marked;
        };
        if (OwnUse::Begin()) marked->store(true);
        return std::make_unique<Marks>(s, marked);
    };
    PoolShare share(b.options);
    share.Start();
    b.pool->Ask("j1", "local", "Hello");
    EXPECT_TRUE(Within(2, [&] { return share.GetStatus().answers == 1; }));
    EXPECT_TRUE(!marked->load());
    EXPECT_TRUE(!OwnUse::Look().now && OwnUse::Look().secondsAgo < 0);
    // The owner asks something; that it has ended already changes nothing.
    { const auto use = OwnUse::Begin(); }
    EXPECT_TRUE(Within(1, [&] { return share.GetStatus().ownUse; }));
}

void TestOllamaOfOthers() {
    using pool_detail::OllamaWatch;
    auto played = std::make_shared<PlayedPool>();
    OllamaWatch watch(played, "http://127.0.0.1:11434");
    auto now = OllamaWatch::Clock::now();
    const auto look = [&](const char* says, bool ours = false) {
        { std::lock_guard<std::mutex> lock(played->mutex); played->ollama = says; }
        now += std::chrono::seconds(20);
        watch.Look(now, ours);
        return watch.UsedWithin(now, 1.0);
    };
    EXPECT_TRUE(!look(""));                                                     // no Ollama
    const char* one = R"({"models":[{"name":"a","expires_at":"2026-12-26T10:05:00Z"}]})";
    EXPECT_TRUE(!look(one));                                                    // loaded before: says nothing
    EXPECT_TRUE(!look(one));
    EXPECT_TRUE(look(R"({"models":[{"name":"a","expires_at":"2026-12-26T10:07:00Z"}]})"));      // an answer ended
    EXPECT_TRUE(watch.UsedWithin(now + std::chrono::seconds(299), 300.0));
    EXPECT_TRUE(!watch.UsedWithin(now + std::chrono::seconds(301), 300.0));
    EXPECT_TRUE(look(R"({"models":[{"name":"a","expires_at":"2026-12-26T10:07:00Z"},{"name":"b","expires_at":"x"}]})"));
    EXPECT_TRUE(!look(R"({"models":[]})"));                                     // unloaded: nobody's use
    EXPECT_TRUE(!look(one, true));                                              // the pool's own question
    EXPECT_TRUE(!look(one));
    EXPECT_TRUE(!look("<html>"));                                               // something else listens there
    EXPECT_TRUE(OllamaWatch::Address().rfind("http://127.0.0.1:", 0) == 0);
}

void TestTrouble() {
    Bench b;
    b.pool->status = "pending";
    {
        PoolShare share(b.options);
        { std::lock_guard<std::mutex> lock(b.pool->mutex); b.pool->offline = true; }
        share.Start();
        EXPECT_TRUE(Within(2, [&] { return share.GetStatus().state == State::Trouble; }));
        EXPECT_EQ(share.GetStatus().detail, "no route to the pool");
        EXPECT_TRUE(!share.GetStatus().final);
        { std::lock_guard<std::mutex> lock(b.pool->mutex); b.pool->offline = false; }
        EXPECT_TRUE(Within(5, [&] { return share.GetStatus().state == State::Waiting; }));
        EXPECT_TRUE(share.GetStatus().pending);
        // The pool starts again and knows no session: connected anew.
        { std::lock_guard<std::mutex> lock(b.pool->mutex); b.pool->session = "another"; }
        EXPECT_TRUE(Within(5, [&] { return b.pool->Get(&PlayedPool::connects) == 2; }));
    }
    {
        b.options.token = "uapd_wrong";
        PoolShare share(b.options);
        share.Start();
        EXPECT_TRUE(Within(2, [&] { return share.GetStatus().final; }));
        EXPECT_EQ(share.GetStatus().detail, "the token is not a donor's of this pool");
        share.Wait();                                   // it has given up
        EXPECT_TRUE(share.GetStatus().state == State::Trouble);
        share.Start();                                  // and may be started again
        EXPECT_TRUE(Within(2, [&] { return share.GetStatus().final; }));
    }
    {
        b.options.address = "http://pool.example.org";
        PoolShare share(b.options);
        share.Start();
        EXPECT_TRUE(Within(2, [&] { return share.GetStatus().final; }));
    }
}

void TestStoppingAtOnce() {
    // While it waits for a question.
    Bench b;
    const auto begun = std::chrono::steady_clock::now();
    {
        PoolShare share(b.options);
        share.Start();
        EXPECT_TRUE(Within(2, [&] { return share.GetStatus().state == State::Waiting; }));
    }
    // While the model loads, and while it speaks: it is not waited for.
    Bench slow;
    slow.script->loadMs = 1500;
    {
        PoolShare share(slow.options);
        share.Start();
        slow.pool->Ask("j1", "local", "Hello");
        EXPECT_TRUE(Within(2, [&] { return share.GetStatus().state == State::Answering; }));
    }
    Bench speaking;
    speaking.script->words.assign(5000, "word ");
    {
        PoolShare share(speaking.options);
        share.Start();
        speaking.pool->Ask("j1", "local", "Hello");
        EXPECT_TRUE(Within(2, [&] { return !speaking.pool->Answered().empty(); }));
    }
    EXPECT_TRUE(std::chrono::steady_clock::now() - begun < std::chrono::milliseconds(1400));
    EXPECT_TRUE(Within(5, [&] { return speaking.script->cancels.load() == 1 && slow.script->cancels.load() == 1; }));
    EXPECT_EQ(slow.pool->Get(&PlayedPool::disconnects), 1);
}

} // namespace

int main() {
    // Not this computer's own mark: a test is nobody's use of AI.
    const std::filesystem::path folder = std::filesystem::temp_directory_path() /
        ("ultraai-test-pool-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    OwnUse::SetFolder(UltraCanvas::PathToUtf8(folder));
    TestAddresses();
    TestClient();
    TestAnswering();
    TestWithdrawnQuestion();
    TestFailureKeepsItsWordsHere();
    TestApiOffers();
    TestRestingWhileInUse();
    TestOwnUseComesFirst();
    TestOllamaOfOthers();
    TestTrouble();
    TestStoppingAtOnce();
    TestOwnUseIsNoticed();          // last: what it marks stays
    std::error_code ec;
    std::filesystem::remove_all(folder, ec);
    std::cout << "pool: all checks passed" << std::endl;
    return 0;
}
