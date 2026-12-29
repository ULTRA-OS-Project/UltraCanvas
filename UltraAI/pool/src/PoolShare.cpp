// UltraAI/pool/src/PoolShare.cpp
// The worker of a donor's computer (UltraAIPool.h): it asks the pool for a
// question, answers it with ITextLLM::ChatStream and sends the words back
// as they come, one question at a time.
//
// Three threads at most: the worker's own, which talks to the pool; one that
// watches whether the owner of the computer uses AI and then breaks off at
// once what the worker does; and one per question, which starts the model -
// loading one takes longer than the pool waits for a sign of life, so the
// worker keeps giving signs meanwhile. That last one is not waited for when
// the worker stops: everything it touches it holds itself (Answer).
//
// All of it runs inside an OwnUse::LentScope: what the worker asks its
// models is the pool's use, not the owner's.
// Version: 0.2.0 - the owner's own use of AI comes first
// Version: 0.1.0
// Last Modified: 2026-12-26
// Author: UltraAI Module

#include "PoolInternal.h"

#include "UltraAIOwnUse.h"
#include "UltraCanvasPathUtf8.h"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <set>
#include <system_error>
#include <thread>
#include <utility>

namespace UltraAI {

using namespace pool_detail;
using Clock = std::chrono::steady_clock;

namespace {

// What the pool may send: more than this is no question.
constexpr size_t kMostMessages     = 200;
constexpr size_t kMostPromptBytes  = 512 * 1024;
// A question that has not ended after this is given up (the pool gives up
// earlier; this is for a pool that does not).
constexpr double kLongestAnswerSeconds = 1200.0;

int64_t UnixDay() { return static_cast<int64_t>(std::time(nullptr)) / 86400; }

// The bytes of `s` that end with a whole UTF-8 character: a model's token
// may be half of one, and JSON has no place for half a character.
size_t WholeCharacters(const std::string& s) {
    size_t i = s.size();
    for (int back = 1; back <= 4 && i > 0; ++back) {
        const unsigned char c = static_cast<unsigned char>(s[--i]);
        if ((c & 0xC0) == 0x80) continue;               // inside a character
        const size_t need = c < 0x80 ? 1 : (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : (c & 0xF8) == 0xF0 ? 4 : 1;
        return s.size() - i >= need ? s.size() : i;
    }
    return s.size();
}

// One running answer, shared by the worker, the thread that starts the
// model and the model's callback.
struct Answer {
    std::mutex              mutex;
    std::condition_variable changed;
    std::string             text;           // come, not sent yet
    bool                    over = false;
    bool                    cancelled = false;
    FinishReason            finish = FinishReason::Unknown;
    TokenUsage              usage;
    Error                   error;
    StreamHandle            handle;

    void Cancel() {
        StreamHandle running;
        {
            std::lock_guard<std::mutex> lock(mutex);
            cancelled = true;
            running = handle;
        }
        changed.notify_all();
        if (running) running->Cancel();
    }
};

void RunModel(std::shared_ptr<ITextLLM> llm, ChatRequest request, std::shared_ptr<Answer> answer) {
    const OwnUse::LentScope lent;
    auto onEvent = [answer](const StreamEvent& event) {
        {
            std::lock_guard<std::mutex> lock(answer->mutex);
            if (event.usage.inputTokens > 0)  answer->usage.inputTokens  = event.usage.inputTokens;
            if (event.usage.outputTokens > 0) answer->usage.outputTokens = event.usage.outputTokens;
            switch (event.kind) {
                case StreamEventKind::TextDelta: answer->text += event.textDelta; break;
                case StreamEventKind::Done:
                    answer->finish = event.finishReason;
                    answer->over   = true;
                    break;
                case StreamEventKind::Error:
                    answer->error = event.error;
                    if (answer->error.IsOk()) answer->error.code = ErrorCode::ProviderError;
                    answer->over = true;
                    break;
                default: return;
            }
        }
        answer->changed.notify_all();
    };
    StreamHandle handle = llm->ChatStream(request, onEvent);    // loads the model when it is not yet
    bool cancel = false;
    {
        std::lock_guard<std::mutex> lock(answer->mutex);
        answer->handle = handle;
        cancel = answer->cancelled;
        if (!handle && !answer->over) {
            answer->error.code = ErrorCode::ProviderError;
            answer->over = true;
        }
    }
    answer->changed.notify_all();
    if (cancel && handle) handle->Cancel();
    // The model is kept until its last event has come.
    std::unique_lock<std::mutex> lock(answer->mutex);
    answer->changed.wait(lock, [&] { return answer->over || answer->cancelled; });
    if (!answer->over) answer->changed.wait_for(lock, std::chrono::seconds(30), [&] { return answer->over; });
    answer->handle.reset();
}

} // namespace

struct PoolShare::Impl {
    explicit Impl(PoolShareOptions o) : options(std::move(o)), address(PoolAddress(options.address)) {
        if (!options.transport) options.transport = DefaultTransport();
        if (!options.makeLLM) {
            options.makeLLM = [](const ProviderConfig& config, Error* error) { return CreateTextLLM(config, error); };
        }
        LoadUsage();
        const std::string ollama = OllamaWatch::Address();
        for (const PoolOffer& o : options.offers) {
            if (OnThisPort(o.provider.baseUrl, ollama)) ollamaOffers.insert(o.id);
        }
    }

    // Whether two addresses name the same server of this computer.
    static bool OnThisPort(const std::string& url, const std::string& loopback) {
        const std::string port = loopback.substr(loopback.rfind(':'));
        for (const char* host : {"127.0.0.1", "localhost", "[::1]"}) {
            const size_t at = url.find(host + port);
            if (at == std::string::npos) continue;
            const size_t end = at + std::string(host + port).size();
            if (end == url.size() || url[end] == '/') return true;
        }
        return false;
    }

    PoolShareOptions options;
    std::string      address;

    mutable std::mutex      mutex;          // everything up to `usage`
    std::condition_variable wake;
    bool                    stopping = false;
    bool                    ownUse = false; // the owner uses AI
    bool                    leaveWatch = false;     // the worker has ended by itself
    CancelFn                cancelWait;     // breaks off the request for a question
    std::shared_ptr<Answer> answering;
    bool                    ollamaBusy = false;     // `answering` is with an Ollama of this computer
    Clock::time_point       ollamaLast{};           // when that began or ended last
    PoolShareStatus         status;
    std::map<std::string, int64_t> usage;   // tokens today, by offer
    int64_t                 usageDay = 0;

    std::mutex  startStop;
    std::thread thread;

    // The worker thread's own.
    std::string           session;
    std::set<std::string> connected;        // the offers the session was opened with
    std::set<std::string> ollamaOffers;     // those that ask an Ollama of this computer
    double                pollSeconds = 25.0;
    double                heartbeatSeconds = 10.0;
    std::map<std::string, std::shared_ptr<ITextLLM>> models;

    // ----- Status and waiting -----

    template <typename Change>
    void Tell(Change change) {
        PoolShareStatus now;
        {
            std::lock_guard<std::mutex> lock(mutex);
            change(status);
            now = status;
        }
        if (options.onStatus) options.onStatus(now);
    }
    void Tell(PoolShareStatus::State state, std::string detail = {}, bool final = false) {
        Tell([&](PoolShareStatus& s) {
            s.state  = state;
            s.detail = std::move(detail);
            s.final  = final;
            s.ownUse = false;
            s.limitReached = false;
            s.model.clear();
        });
    }
    bool Stopping() const {
        std::lock_guard<std::mutex> lock(mutex);
        return stopping;
    }
    // Leave the pool now: the worker is to stop, or the owner uses AI.
    bool Leaving() const {
        std::lock_guard<std::mutex> lock(mutex);
        return stopping || ownUse;
    }
    std::chrono::milliseconds Scaled(double seconds) const {
        return std::chrono::milliseconds(static_cast<int64_t>(seconds * 1000.0 * options.secondsScale));
    }
    // False when the worker is to stop.
    bool Sleep(double seconds) {
        std::unique_lock<std::mutex> lock(mutex);
        return !wake.wait_for(lock, Scaled(seconds), [this] { return stopping; });
    }

    // ----- The owner's own use of AI -----

    // On a thread of its own, for as long as the worker runs.
    void Watch() {
        const OwnUse::LentScope lent;
        OllamaWatch ollama(options.transport, OllamaWatch::Address());
        for (;;) {
            bool used = false;
            if (options.ownUse) {
                used = options.ownUse();
            } else {
                bool ours = false;
                {
                    // What the worker's own answer changes shows up to a look
                    // later, and Ollama is looked at every two seconds.
                    std::lock_guard<std::mutex> lock(mutex);
                    ours = ollamaBusy || (ollamaLast != Clock::time_point{} && Clock::now() - ollamaLast < std::chrono::seconds(5));
                }
                ollama.Look(Clock::now(), ours);
                used = OwnUse::Blocks() || ollama.UsedWithin(Clock::now(), OwnUse::kQuietSeconds);
            }
            std::shared_ptr<Answer> running;
            {
                std::lock_guard<std::mutex> lock(mutex);
                const bool begins = used && !ownUse;
                ownUse = used;
                if (begins) running = answering;
                if (stopping) return;
            }
            if (used) BreakOffWait();
            if (running) running->Cancel();
            // Quick while there is something to break off; otherwise a laptop
            // that shares all day is not woken five times a second.
            std::unique_lock<std::mutex> lock(mutex);
            const bool quick = answering != nullptr;
            wake.wait_for(lock, std::chrono::milliseconds(quick ? 200 : 1000),
                          [&] { return stopping || leaveWatch || (!quick && answering); });
            if (stopping || leaveWatch) return;
        }
    }

    // ----- What each offer has given today -----

    void LoadUsage() {
        usageDay = UnixDay();
        if (options.usageFile.empty()) return;
        std::ifstream in(UltraCanvas::PathFromUtf8(options.usageFile), std::ios::binary);
        if (!in) return;
        const json j = json::parse(in, nullptr, false);
        if (Whole<int64_t>(j, "day") != usageDay) return;
        const json& given = Part(j, "tokens");
        if (!given.is_object()) return;
        for (const auto& [id, tokens] : given.items()) {
            if (tokens.is_number_integer() && tokens.get<int64_t>() > 0) usage[id] = tokens.get<int64_t>();
        }
    }
    int64_t Given(const std::string& offerId) {
        std::lock_guard<std::mutex> lock(mutex);
        return GivenLocked(offerId);
    }
    int64_t GivenLocked(const std::string& offerId) {
        if (usageDay != UnixDay()) {
            usageDay = UnixDay();
            usage.clear();
        }
        const auto it = usage.find(offerId);
        return it != usage.end() ? it->second : 0;
    }
    void AddGiven(const std::string& offerId, int64_t tokens) {
        json j;
        {
            std::lock_guard<std::mutex> lock(mutex);
            GivenLocked(offerId);
            usage[offerId] += tokens;
            j = {{"day", usageDay}, {"tokens", usage}};
        }
        if (options.usageFile.empty()) return;
        // Written beside and moved over, so that a crash leaves the old one.
        const std::filesystem::path file = UltraCanvas::PathFromUtf8(options.usageFile);
        std::filesystem::path fresh = file;
        fresh += ".new";
        {
            std::ofstream out(fresh, std::ios::binary | std::ios::trunc);
            out << j.dump();
            if (!out) return;
        }
        std::error_code ec;
        std::filesystem::rename(fresh, file, ec);
        if (ec) std::filesystem::remove(fresh, ec);
    }

    // ----- Which offers may work now -----

    std::string MayWork(const PoolOffer& offer) const {
        return options.mayWork ? options.mayWork(offer) : std::string();
    }
    std::vector<const PoolOffer*> Available(std::string& why, bool& limitReached) {
        std::vector<const PoolOffer*> out;
        limitReached = false;
        for (const PoolOffer& offer : options.offers) {
            if (offer.kind == PoolOffer::Kind::Api && !offer.termsConfirmed) continue;
            if (offer.dailyTokens > 0 && Given(offer.id) >= offer.dailyTokens) {
                limitReached = true;
                continue;
            }
            const std::string reason = MayWork(offer);
            if (reason.empty()) out.push_back(&offer);
            else if (why.empty()) why = reason;
        }
        limitReached = limitReached && out.empty() && why.empty();
        return out;
    }

    // ----- Talking to the pool -----

    Error Call(const std::string& path, const json& body, json& out, int& httpStatus, int timeoutMs = 20000) {
        return Exchange(*options.transport, MakeRequest("POST", address + path, options.token, &body, timeoutMs), out,
                        &httpStatus);
    }

    Error Connect(const std::vector<const PoolOffer*>& offers, int& httpStatus) {
        json listed = json::array();
        connected.clear();
        for (const PoolOffer* o : offers) {
            json entry = {{"id", o->id}, {"model", o->model}, {"context", std::max(0, o->contextWindow)}};
            if (o->kind == PoolOffer::Kind::Api) {
                entry["kind"] = "api";
                entry["terms_confirmed"] = true;
            } else {
                entry["kind"] = "model";
                entry["runs_on"] = o->runsOn;
            }
            listed.push_back(std::move(entry));
            connected.insert(o->id);
        }
        const PoolHardware& h = options.hardware;
        const json body = {{"computer", options.computerId}, {"offers", std::move(listed)}, {"slots", 1},
                           {"hardware", {{"platform", h.platform}, {"memory_bytes", h.memoryBytes}, {"gpu", h.gpu},
                                         {"gpu_memory_bytes", h.gpuMemoryBytes}, {"npu", h.npu}}}};
        json j;
        Error error = Call("/v1/worker/connect", body, j, httpStatus);
        if (!error.IsOk()) return error;
        session = Str(j, "session");
        if (session.empty()) {
            error.code    = ErrorCode::ProviderError;
            error.message = "this is not an Ultra AI Pool";
            return error;
        }
        pollSeconds      = std::clamp(Num(j, "poll_seconds", 25.0), 0.1, 120.0);
        heartbeatSeconds = std::clamp(Num(j, "heartbeat_seconds", 10.0), 0.05, 60.0);
        const bool pending = Str(j, "status") == "pending";
        Tell([&](PoolShareStatus& s) { s.pending = pending; });
        return error;
    }

    void Disconnect() {
        if (session.empty()) return;
        json j;
        int httpStatus = 0;
        Call("/v1/worker/disconnect", {{"session", session}}, j, httpStatus, 3000);
        session.clear();
    }

    // The next question. `job` stays null when there was none. The request
    // is held by the pool, so it is one that Stop() can break off.
    Error Poll(json& job, int& httpStatus) {
        struct Reply {
            std::mutex mutex;
            std::condition_variable came;
            bool done = false;
            std::string body;
            Error error;
            int httpStatus = 0;
        };
        auto reply = std::make_shared<Reply>();
        const json body = {{"session", session}};
        const TransportRequest request =
            MakeRequest("POST", address + "/v1/worker/poll", options.token, &body,
                        static_cast<int>(pollSeconds * 1000.0) + 20000);
        CancelFn cancel = options.transport->ByteStream(
            request,
            [reply](const std::string& chunk) {
                std::lock_guard<std::mutex> lock(reply->mutex);
                if (reply->body.size() < 4 * kMostPromptBytes) reply->body += chunk;
            },
            [reply](const Error& error, int status) {
                {
                    std::lock_guard<std::mutex> lock(reply->mutex);
                    reply->error      = error;
                    reply->httpStatus = status;
                    reply->done       = true;
                }
                reply->came.notify_all();
            });
        // Stop() sets the flag first and then calls this; one of the two
        // sees the other.
        {
            std::lock_guard<std::mutex> lock(mutex);
            cancelWait = [reply, cancel] {
                if (cancel) cancel();
                {
                    std::lock_guard<std::mutex> inner(reply->mutex);
                    if (!reply->done) reply->error.code = ErrorCode::Cancelled;
                    reply->done = true;
                }
                reply->came.notify_all();
            };
        }
        if (Leaving()) BreakOffWait();
        Error error;
        std::string said;
        {
            std::unique_lock<std::mutex> lock(reply->mutex);
            reply->came.wait(lock, [&] { return reply->done; });
            error      = reply->error;
            httpStatus = reply->httpStatus;
            said       = reply->body;
        }
        {
            std::lock_guard<std::mutex> lock(mutex);
            cancelWait = nullptr;
        }
        if (httpStatus >= 400) return RefusalOf(httpStatus, said);
        if (!error.IsOk() || httpStatus == 204) return error;
        const json j = json::parse(said, nullptr, false);
        if (Part(j, "job").is_object()) job = Part(j, "job");
        return error;
    }
    void BreakOffWait() {
        CancelFn cancel;
        {
            std::lock_guard<std::mutex> lock(mutex);
            cancel = cancelWait;
        }
        if (cancel) cancel();
    }

    // Tell the pool about a question. False: stop, nobody waits for it (or
    // the pool cannot be reached any more).
    bool Report(const std::string& jobId, json body) {
        body["session"] = session;
        const std::string path = "/v1/worker/jobs/" + jobId;
        for (int attempt = 0;; ++attempt) {
            json j;
            int httpStatus = 0;
            const Error error = Call(path, body, j, httpStatus);
            if (error.IsOk()) return Flag(j, "go_on");
            if (httpStatus == 409 || httpStatus == 401 || httpStatus == 403) session.clear();
            // Sent again after a connection that broke: the part's number
            // tells the pool what it has already.
            if (httpStatus != 0 || attempt == 3 || !Sleep(0.5 * (1 << attempt))) return false;
        }
    }

    // ----- Answering -----

    static bool RequestOf(const json& job, const PoolOffer& offer, int32_t most, ChatRequest& out) {
        const json& messages = List(job, "messages");
        if (messages.empty() || messages.size() > kMostMessages) return false;
        size_t bytes = 0;
        for (const json& m : messages) {
            Message message;
            const std::string role = Str(m, "role");
            if (role == "system") message.role = Role::System;
            else if (role == "assistant") message.role = Role::Assistant;
            else if (role != "user") return false;
            message.text = Str(m, "content");
            bytes += message.text.size();
            out.messages.push_back(std::move(message));
        }
        if (bytes > kMostPromptBytes) return false;
        out.model = offer.provider.defaultModel;
        const int asked = Whole(job, "max_tokens");
        out.sampling.maxOutputTokens = asked > 0 ? std::min(asked, most) : most;
        if (Part(job, "temperature").is_number()) out.sampling.temperature = std::clamp(Num(job, "temperature"), 0.0, 2.0);
        return true;
    }

    std::shared_ptr<ITextLLM> ModelFor(const PoolOffer& offer, Error& error) {
        std::shared_ptr<ITextLLM>& model = models[offer.id];
        if (!model) model = options.makeLLM(offer.provider, &error);
        if (!model && error.IsOk()) error.code = ErrorCode::ProviderError;
        return model;
    }

    // What the pool, and the student, hears of a failure: its kind. The
    // message may name a folder, and with it a person.
    static json Failure(const Error& error) {
        switch (error.code) {
            case ErrorCode::RateLimited:
            case ErrorCode::QuotaExceeded:
                return {{"code", "rate_limited"}, {"message", "the AI service has given all it gives for now"}};
            case ErrorCode::ContextLengthExceeded:
                return {{"code", "too_long"}, {"message", "the conversation is too long for this model"}};
            case ErrorCode::ContentFiltered:
                return {{"code", "refused"}, {"message", "the AI service did not take the question"}};
            default:
                return {{"code", "engine"}, {"message", "the model could not run"}};
        }
    }

    void RunJob(const json& job, const PoolOffer& offer) {
        const std::string id = Str(job, "id");
        Tell([&](PoolShareStatus& s) {
            s.state = PoolShareStatus::State::Answering;
            s.pending = false;              // a donor who is not approved gets no question
            s.detail.clear();
            s.model = offer.model;
        });
        ChatRequest request;
        Error error;
        std::shared_ptr<ITextLLM> llm;
        if (!RequestOf(job, offer, std::max(1, options.maxOutputTokens), request)) {
            error.code    = ErrorCode::InvalidRequest;
            error.message = "the pool sent something that is no question";
        } else {
            llm = ModelFor(offer, error);
        }
        if (!llm) {
            Tell([&](PoolShareStatus& s) { s.lastFailure = error.message; });
            Report(id, {{"error", Failure(error)}});
            return;
        }

        auto answer = std::make_shared<Answer>();
        const bool ollama = ollamaOffers.count(offer.id) > 0;
        {
            std::lock_guard<std::mutex> lock(mutex);
            answering = answer;             // Watch() breaks it off from here on
            wake.notify_all();
            if (ollama) ollamaBusy = true;
        }
        AnswerJob(id, offer, llm, std::move(request), answer);
        std::lock_guard<std::mutex> lock(mutex);
        answering.reset();
        if (ollama) {
            ollamaBusy = false;
            ollamaLast = Clock::now();
        }
    }

    void AnswerJob(const std::string& id, const PoolOffer& offer, const std::shared_ptr<ITextLLM>& llm,
                   ChatRequest request, const std::shared_ptr<Answer>& answer) {
        Error error;
        std::thread(RunModel, llm, std::move(request), answer).detach();

        std::string unsent;
        int part = 0;
        int64_t sentBytes = 0;
        const auto begun = Clock::now();
        auto told = begun;
        for (;;) {
            bool over = false;
            {
                std::unique_lock<std::mutex> lock(answer->mutex);
                answer->changed.wait_for(lock, std::chrono::milliseconds(100),
                                         [&] { return answer->over || !answer->text.empty(); });
                unsent += answer->text;
                answer->text.clear();
                over = answer->over;
            }
            const auto now = Clock::now();
            if (Leaving() || now - begun > Scaled(kLongestAnswerSeconds)) {
                answer->Cancel();
                CountGiven(offer, *answer, sentBytes);
                Disconnect();               // the pool gives the question to another computer
                return;
            }
            // The words go out a few times a second, not one by one, and with
            // every sign of life that is due.
            const size_t whole = over ? unsent.size() : WholeCharacters(unsent);
            const bool due = now - told >= Scaled(heartbeatSeconds);
            json body = json::object();
            if (whole > 0 && (over || due || now - told >= Scaled(0.25))) {
                body["part"] = part++;
                body["text"] = unsent.substr(0, whole);
                sentBytes += static_cast<int64_t>(whole);
                unsent.erase(0, whole);
            }
            if (over) {
                std::lock_guard<std::mutex> lock(answer->mutex);
                if (answer->error.IsOk()) {
                    json done = {{"finish_reason", answer->finish == FinishReason::Length ? "length" : "stop"}};
                    if (answer->usage.inputTokens > 0)  done["input_tokens"]  = answer->usage.inputTokens;
                    if (answer->usage.outputTokens > 0) done["output_tokens"] = answer->usage.outputTokens;
                    body["done"] = std::move(done);
                } else {
                    error = answer->error;
                    body["error"] = Failure(error);
                }
            }
            if (due || !body.empty()) {
                told = now;
                // Broken off for the owner while this was read: said by
                // leaving, above, and not as a failure of the model.
                if (over && !error.IsOk() && Leaving()) {
                    CountGiven(offer, *answer, sentBytes);
                    Disconnect();
                    return;
                }
                if (!Report(id, std::move(body)) && !over) {
                    answer->Cancel();       // nobody waits for it any more
                    over = true;
                }
            }
            if (!over) continue;

            const int64_t tokens = CountGiven(offer, *answer, sentBytes);
            Tell([&](PoolShareStatus& s) {
                if (!error.IsOk()) {
                    s.lastFailure = error.message;
                } else if (sentBytes > 0) {
                    ++s.answers;
                    s.tokens += tokens;
                }
            });
            return;
        }
    }

    // What an answer has cost, whole or broken off. An API that has not said
    // it yet: from the words.
    int64_t CountGiven(const PoolOffer& offer, Answer& answer, int64_t sentBytes) {
        int64_t tokens = 0;
        {
            std::lock_guard<std::mutex> lock(answer.mutex);
            tokens = static_cast<int64_t>(answer.usage.inputTokens) + answer.usage.outputTokens;
        }
        if (tokens <= 0 && sentBytes > 0) tokens = std::max<int64_t>(1, sentBytes / 4);
        if (tokens > 0) AddGiven(offer.id, tokens);
        return tokens;
    }

    // ----- The worker -----

    // After something went wrong: say it and wait. False when the worker
    // is to stop.
    bool Trouble(const Error& error, int httpStatus, int& failures) {
        const std::string words = error.message.empty() ? error.providerCode : error.message;
        if (httpStatus == 401) {
            Tell(PoolShareStatus::State::Trouble, words, true);
            return false;
        }
        Tell(PoolShareStatus::State::Trouble, words);
        ++failures;
        // A pool that says no is asked again rarely, one that cannot be
        // reached after 5, 10, 20, ... seconds and at most five minutes.
        if (httpStatus == 403 || httpStatus == 400) return Sleep(900.0);
        return Sleep(std::min(300.0, 5.0 * (1 << std::min(failures - 1, 6))));
    }

    void Run() {
        const OwnUse::LentScope lent;
        if (address.empty() || !options.transport || options.token.empty()) {
            Tell(PoolShareStatus::State::Trouble,
                 address.empty() ? "the pool's address is not a https address"
                                 : options.token.empty() ? "not joined" : "this build has no network", true);
            return;
        }
        std::thread watch([this] { Watch(); });
        Work();
        {
            std::lock_guard<std::mutex> lock(mutex);
            leaveWatch = true;
        }
        wake.notify_all();
        watch.join();
        Disconnect();
        Free();
        // What it gave up over stays to be read.
        Tell([](PoolShareStatus& s) {
            if (s.final) return;
            s.state = PoolShareStatus::State::Stopped;
            s.detail.clear();
            s.ownUse = false;
            s.limitReached = false;
            s.model.clear();
        });
    }

    // The memory is somebody else's now.
    void Free() {
        models.clear();
        if (options.onRest) options.onRest();
    }

    void Work() {
        int failures = 0;
        while (!Stopping()) {
            std::string why;
            bool limitReached = false;
            // Asked here too, so that nothing begins before Watch() has looked.
            const bool own = options.ownUse ? options.ownUse() || Leaving() : OwnUse::Blocks() || Leaving();
            std::vector<const PoolOffer*> offers;
            if (!own) offers = Available(why, limitReached);
            std::set<std::string> ids;
            for (const PoolOffer* o : offers) ids.insert(o->id);
            if (!session.empty() && ids != connected) Disconnect();
            if (offers.empty()) {
                Tell([&](PoolShareStatus& s) {
                    s.state  = PoolShareStatus::State::Resting;
                    s.detail = why;
                    s.ownUse = own;
                    s.limitReached = limitReached;
                    s.final  = false;
                    s.model.clear();
                });
                Free();
                if (!Sleep(5.0)) break;
                continue;
            }
            int httpStatus = 0;
            if (session.empty()) {
                if (failures == 0) Tell(PoolShareStatus::State::Connecting);
                const Error error = Connect(offers, httpStatus);
                if (!error.IsOk()) {
                    session.clear();
                    if (!Trouble(error, httpStatus, failures)) break;
                    continue;
                }
            }
            Tell(PoolShareStatus::State::Waiting);
            json job;
            const Error error = Poll(job, httpStatus);
            if (Stopping()) break;
            if (error.code == ErrorCode::Cancelled) {
                Disconnect();                   // a question may have been on its way
                continue;
            }
            if (httpStatus == 409) {            // the pool has started again, or missed us
                session.clear();
                if (++failures > 1 && !Sleep(5.0)) break;
                continue;
            }
            if (!error.IsOk()) {
                // The session lives on for a minute: tried again with it.
                if (httpStatus != 0) session.clear();
                if (!Trouble(error, httpStatus, failures)) break;
                continue;
            }
            failures = 0;
            if (job.is_null()) continue;
            const std::string wanted = Str(job, "offer");
            const auto it = std::find_if(options.offers.begin(), options.offers.end(),
                                         [&](const PoolOffer& o) { return o.id == wanted && connected.count(o.id); });
            if (it == options.offers.end()) {
                Report(Str(job, "id"), {{"error", {{"code", "engine"}, {"message", "not offered here"}}}});
                continue;
            }
            // Somebody came back to the computer while it waited: the pool
            // gives the question to another one.
            if (Leaving() || !MayWork(*it).empty()) {
                Disconnect();
                continue;
            }
            RunJob(job, *it);
        }
    }
};

PoolShare::PoolShare(PoolShareOptions options) : impl_(std::make_unique<Impl>(std::move(options))) {}

PoolShare::~PoolShare() {
    Stop();
    Wait();
}

void PoolShare::Start() {
    std::lock_guard<std::mutex> order(impl_->startStop);
    if (impl_->thread.joinable()) {
        if (!impl_->Stopping() && !GetStatus().final) return;      // it runs
        impl_->thread.join();
    }
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        impl_->stopping   = false;
        impl_->leaveWatch = false;
        impl_->ownUse     = false;
        impl_->status   = PoolShareStatus{};
        impl_->status.state = PoolShareStatus::State::Connecting;
    }
    impl_->thread = std::thread([impl = impl_.get()] { impl->Run(); });
}

void PoolShare::Stop() {
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        impl_->stopping = true;
    }
    impl_->wake.notify_all();
    impl_->BreakOffWait();
}

void PoolShare::Wait() {
    std::lock_guard<std::mutex> order(impl_->startStop);
    if (impl_->thread.joinable()) impl_->thread.join();
}

PoolShareStatus PoolShare::GetStatus() const {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    return impl_->status;
}

int64_t PoolShare::TokensToday(const std::string& offerId) const { return impl_->Given(offerId); }

} // namespace UltraAI
