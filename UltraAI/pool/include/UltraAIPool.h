// UltraAI/pool/include/UltraAIPool.h
// This computer as a donor of an Ultra AI Pool (Server/UltraAIPool): people
// lend their computer's local models, or an AI API they have access to, and
// universities and schools that cannot pay for AI ask the questions.
//
//  - PoolClient: the short calls. What is connected and where (no account
//    needed), joining (with an invitation or for approval), the donor's own
//    entry, leaving.
//  - PoolShare: the worker. It connects outward (no port is opened), waits
//    for questions, answers each with the offer the pool picked and sends
//    the words as they come. One question at a time.
//
// What a donor gives stays in the donor's hands:
//  - the donor's own use of AI comes first, always: while a program on this
//    computer asks a model or an AI service for its owner, and for five
//    minutes after that, nothing here works for the pool. An answer that is
//    being given breaks off at once and the pool asks another computer. There
//    is no switch for this. Noticed is every program that uses UltraAI
//    (UltraAIOwnUse.h) and, by asking it every two seconds, Ollama;
//  - only what is listed in PoolShareOptions::offers is offered, and only
//    while `mayWork` allows it (nobody at the computer, on the mains, ...).
//    A question that has started is finished when only that changes;
//  - an API's key never leaves the computer: the question comes here and
//    this computer asks the API. An API is offered only once its owner has
//    confirmed that its terms allow answering others (termsConfirmed), and
//    gives at most `dailyTokens` a day;
//  - a question is text for a model and nothing else: no tools, no files,
//    no command reaches this computer. Who asked is not told;
//  - when a model fails here the pool hears that it failed, not the message
//    (a path in it may carry the owner's name); PoolShare::GetStatus has it.
//
// The address is https; http only for this computer itself, for a trial.
//
//   UltraAI::PoolShareOptions options;
//   options.address = "https://pool.example.org";
//   options.token   = token;                       // from PoolClient::Join
//   options.offers  = { offer };
//   options.mayWork = [](const UltraAI::PoolOffer&) { return std::string(); };
//   UltraAI::PoolShare share(options);
//   share.Start();
//
// Version: 0.2.0 - gives way to the owner's own use of AI (PoolShareStatus::ownUse), onRest
// Version: 0.1.0
// Last Modified: 2026-12-26
// Author: UltraAI Module
#pragma once

#include "UltraAITextLLM.h"
#include "UltraAITransport.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace UltraAI {

// "pool.example.org/ " -> "https://pool.example.org". Empty with a reason
// when it is no address, or http to another computer.
std::string PoolAddress(const std::string& typed, std::string* why = nullptr);

// ---------------------------------------------------------------------------
// What is offered
// ---------------------------------------------------------------------------

struct PoolOffer {
    enum class Kind {
        Model,          // runs on this computer
        Api             // an AI API this computer may ask
    };
    std::string id;                 // the caller's own, unique among its offers
    Kind        kind = Kind::Model;
    std::string model;              // the name the pool shows ("gemma-4-e4b-q4", "llama-3.3-70b")
    ProviderConfig provider;        // how this computer answers with it; defaultModel is the model asked for
    int32_t     contextWindow = 0;  // tokens the question and its answer may have together; 0 = unknown
    std::string runsOn;             // Kind::Model: "gpu" or "cpu"
    bool        termsConfirmed = false;   // Kind::Api: its owner says the terms allow this
    int64_t     dailyTokens = 0;    // the most it gives a day, question and answer together; 0 = no limit
};

// What this computer has, shown on the pool's page in sum.
struct PoolHardware {
    std::string platform;           // "win-x64", "linux-x64", "macos-arm64"
    uint64_t    memoryBytes = 0;
    std::string gpu;                // "" when no model runs on one
    uint64_t    gpuMemoryBytes = 0;
    std::string npu;
};

// ---------------------------------------------------------------------------
// The short calls. Blocking: not on the UI thread.
// ---------------------------------------------------------------------------

struct PoolDonor {
    std::string id;
    std::string name;               // seen by the pool's administrator only
    std::string contact;            // so is this
    std::string country;
    std::string place;
    bool        hasPosition = false;
    double      latitude = 0.0;     // the pool keeps it to a degree, about 100 km
    double      longitude = 0.0;
    bool        onMap = true;

    // From the pool.
    std::string status;             // "pending", "approved", "suspended"
    int64_t     answers = 0;
    int64_t     tokens = 0;
    int64_t     answersToday = 0;
    int64_t     tokensToday = 0;
};

struct PoolModelCapacity {
    std::string model;
    int         offers = 0;
    double      tokensPerSecond = 0.0;    // the fastest offer's
};

struct PoolPlace {
    bool        offer = false;      // an offer; else a university or school that asks
    double      latitude = 0.0;
    double      longitude = 0.0;
    std::string country;
    int         computers = 0;      // an offer's
    int         apis = 0;
    double      tokensPerSecond = 0.0;
    std::string name;               // a user's
    std::string kind;               // "university" or "school"
    bool        activeToday = false;
};

struct PoolCapacitySample {
    int64_t unixTime = 0;
    int     computers = 0;
    int     apis = 0;
    double  tokensPerSecond = 0.0;
};

// What everybody may see of a pool.
struct PoolCapacity {
    int      computers = 0;
    int      apis = 0;
    int      busy = 0;
    int      waiting = 0;
    double   tokensPerSecond = 0.0;
    uint64_t memoryBytes = 0;
    int      gpus = 0;
    int      npus = 0;
    int      institutions = 0;
    int64_t  answersToday = 0;
    int64_t  answersEver = 0;
    std::vector<PoolModelCapacity>  models;
    std::vector<PoolPlace>          places;
    std::vector<PoolCapacitySample> lastDay;    // a point a quarter of an hour, oldest first
};

class PoolClient {
public:
    // `transport` empty: UltraNet's, where the build has it.
    explicit PoolClient(std::string address, std::string token = {},
                        std::shared_ptr<ITransport> transport = {});

    Error GetCapacity(PoolCapacity& out);
    // `invite` may be empty: the donor then waits for the administrator.
    // `outToken` is the donor's secret; it is told once.
    Error Join(const PoolDonor& donor, const std::string& invite, PoolDonor& out, std::string& outToken);
    Error GetDonor(PoolDonor& out);
    Error ChangeDonor(const PoolDonor& donor, PoolDonor& out);
    // The pool forgets the donor; the token stops working.
    Error Leave();

private:
    std::string address_;
    std::string token_;
    std::shared_ptr<ITransport> transport_;
};

// ---------------------------------------------------------------------------
// The worker
// ---------------------------------------------------------------------------

struct PoolShareStatus {
    enum class State {
        Stopped,
        Resting,        // nothing may work right now: `ownUse`, `limitReached`, or `detail` is mayWork's reason
        Connecting,
        Waiting,        // connected, no question
        Answering,
        Trouble         // `detail` says what; tried again unless `final`
    };
    State       state = State::Stopped;
    std::string detail;
    bool        ownUse = false;         // the owner of this computer uses AI, or did minutes ago
    bool        limitReached = false;   // every offer has given its dailyTokens
    bool        final = false;      // the worker has given up (the token is not known, no address)
    bool        pending = false;    // connected, and the administrator has not approved the donor yet
    std::string model;              // the one that answers now
    int64_t     answers = 0;        // since Start, the pool's own test questions included
    int64_t     tokens = 0;
    std::string lastFailure;        // why a model here could not answer last time
};

struct PoolShareOptions {
    std::string  address;
    std::string  token;
    std::string  computerId;        // the same on every start, so the pool knows this computer again
    std::vector<PoolOffer> offers;
    PoolHardware hardware;

    // Whether an offer may work now: "" when it may, else why not, in words
    // for the user. Asked every few seconds and before each question, on the
    // worker's thread. Absent: always.
    std::function<std::string(const PoolOffer&)> mayWork;

    // Every few seconds while nothing may work, and when the worker ends, on
    // its thread: free what the offers hold (LocalRuntime::StopLent). The
    // worker has let go of its models by then.
    std::function<void()> onRest;

    // The tokens each offer has given today are kept in this file (UTF-8
    // path), so that a restart does not start the day again. "": in memory.
    std::string  usageFile;

    // The longest answer this computer gives, whatever the pool allows.
    int32_t      maxOutputTokens = 2048;

    // On the worker's thread, whenever the status changes.
    std::function<void(const PoolShareStatus&)> onStatus;

    // For tests; empty: UltraNet's transport and CreateTextLLM.
    std::shared_ptr<ITransport> transport;
    std::function<std::unique_ptr<ITextLLM>(const ProviderConfig&, Error*)> makeLLM;
    double       secondsScale = 1.0;    // every wait of the worker, multiplied by this
    std::function<bool()> ownUse;       // whether the owner's AI comes first now; empty: as said above
};

class PoolShare {
public:
    explicit PoolShare(PoolShareOptions options);
    // Stops and waits for the worker.
    ~PoolShare();
    PoolShare(const PoolShare&) = delete;
    PoolShare& operator=(const PoolShare&) = delete;

    void Start();
    // Returns at once: the worker leaves the pool and a running answer
    // breaks off. Wait() until it has (a second or two at most).
    void Stop();
    void Wait();

    PoolShareStatus GetStatus() const;
    // What an offer has given today, question and answer together.
    int64_t TokensToday(const std::string& offerId) const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace UltraAI
