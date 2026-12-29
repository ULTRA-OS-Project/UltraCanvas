// UltraAI/tests/pool_share.cpp
// A donor of an Ultra AI Pool on the command line: joins (or takes a token)
// and shares one model until its time is up or standard input ends. For a
// trial against a real server - Server/UltraAIPool/tests/test_share.py runs
// it - and for a computer without a screen.
//
//   ultraai_pool_share --address http://127.0.0.1:8795 --name Lab --invite UAP-INVITE-...
//                      --provider local --model gemma-4-e4b-q4 [--context 8192] [--api] [--seconds 60]
//   ultraai_pool_share ... --token uapd_...
//
// The provider "sums" is a stand-in that adds two numbers and otherwise says
// a fixed sentence: a trial with no model.

#include "UltraAI.h"
#include "UltraAIPool.h"
#include "UltraAIStreamHandleBase.h"

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <map>
#include <string>
#include <thread>

using namespace UltraAI;

namespace {

class Sums : public ITextLLM {
public:
    ProviderCapabilities GetCapabilities() const override { return {}; }
    ChatResponse Chat(const ChatRequest&) override { return {}; }
    std::future<ChatResponse> ChatAsync(const ChatRequest&) override { return {}; }
    int32_t CountTokens(const std::string&, const std::vector<Message>&) override { return 0; }
    StreamHandle ChatStream(const ChatRequest& request, StreamCallback onEvent) override {
        long sum = 0;
        int numbers = 0;
        const std::string& q = request.messages.back().text;
        for (size_t i = 0; i < q.size();) {
            if (q[i] < '0' || q[i] > '9') { ++i; continue; }
            size_t end = i;
            while (end < q.size() && q[end] >= '0' && q[end] <= '9') ++end;
            sum += std::strtol(q.substr(i, end - i).c_str(), nullptr, 10);
            ++numbers;
            i = end;
        }
        auto handle = std::make_shared<StreamHandleBase>();
        std::thread([handle, onEvent, answer = numbers == 2 ? std::to_string(sum) : std::string("Light is scattered by the air.")] {
            StreamEvent e;
            for (size_t i = 0; i < answer.size() && !handle->IsCancelled(); i += 4) {
                std::this_thread::sleep_for(std::chrono::milliseconds(60));
                e.textDelta = answer.substr(i, 4);
                onEvent(e);
            }
            e = {};
            e.kind = StreamEventKind::Done;
            e.finishReason = FinishReason::Stop;
            e.usage.inputTokens  = 8;
            e.usage.outputTokens = static_cast<int32_t>(answer.size() / 4 + 1);
            onEvent(e);
        }).detach();
        return handle;
    }
};

const char* Word(PoolShareStatus::State state) {
    switch (state) {
        case PoolShareStatus::State::Stopped:    return "stopped";
        case PoolShareStatus::State::Resting:    return "resting";
        case PoolShareStatus::State::Connecting: return "connecting";
        case PoolShareStatus::State::Waiting:    return "waiting";
        case PoolShareStatus::State::Answering:  return "answering";
        case PoolShareStatus::State::Trouble:    return "trouble";
    }
    return "";
}

} // namespace

int main(int argc, char** argv) {
    std::map<std::string, std::string> args;
    for (int i = 1; i < argc; ++i) {
        const std::string name = argv[i];
        const bool value = i + 1 < argc && std::string(argv[i + 1]).rfind("--", 0) != 0;
        args[name] = value ? argv[++i] : "";
    }
    if (!args.count("--address") || !args.count("--provider") || (!args.count("--token") && !args.count("--name"))) {
        std::cerr << "ultraai_pool_share --address <pool> --provider <id> --model <model> (--token <token> | --name <name> [--invite <code>])\n"
                     "                   [--context <tokens>] [--base-url <url>] [--api] [--daily <tokens>] [--seconds <n>]" << std::endl;
        return 2;
    }
    RegisterTextLLMProvider("sums", [](const TextLLMConfig&, Error*) { return std::make_unique<Sums>(); });

    PoolShareOptions options;
    options.address    = args["--address"];
    options.token      = args["--token"];
    options.computerId = args.count("--computer") ? args["--computer"] : "pool-share";
    if (options.token.empty()) {
        PoolDonor donor, made;
        donor.name = args["--name"];
        PoolClient client(options.address);
        const Error error = client.Join(donor, args["--invite"], made, options.token);
        if (!error.IsOk()) {
            std::cerr << "joining: " << error.message << std::endl;
            return 1;
        }
        std::cout << "joined " << made.id << " " << made.status << std::endl;
    }
    PoolOffer offer;
    offer.id                    = "offer";
    offer.kind                  = args.count("--api") ? PoolOffer::Kind::Api : PoolOffer::Kind::Model;
    offer.termsConfirmed        = offer.kind == PoolOffer::Kind::Api;
    offer.model                 = args.count("--as") ? args["--as"] : args["--model"];
    offer.provider.providerId   = args["--provider"];
    offer.provider.defaultModel = args["--model"];
    offer.provider.baseUrl      = args["--base-url"];
    offer.provider.timeoutMs    = 600000;
    offer.contextWindow         = std::atoi(args["--context"].c_str());
    offer.dailyTokens           = std::atoll(args["--daily"].c_str());
    offer.runsOn                = "cpu";
    options.offers   = {offer};
    options.hardware.platform = "test";
    options.onStatus = [](const PoolShareStatus& s) {
        std::cout << Word(s.state) << (s.pending ? " pending" : "") << (s.detail.empty() ? "" : ": " + s.detail)
                  << (s.lastFailure.empty() ? "" : " (last failure: " + s.lastFailure + ")") << std::endl;
    };

    PoolShare share(options);
    share.Start();
    // Until its time is up, its input ends, or the pool will not have it.
    const int seconds = args.count("--seconds") ? std::atoi(args["--seconds"].c_str()) : 0;
    static std::atomic<bool> ended{false};
    if (seconds <= 0) {
        std::thread([] {
            std::string line;
            while (std::getline(std::cin, line)) {}
            ended = true;
        }).detach();
    }
    for (int i = 0; !share.GetStatus().final && !ended && (seconds <= 0 || i < seconds * 10); ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    share.Stop();
    share.Wait();
    std::cout.flush();
    std::_Exit(share.GetStatus().final ? 1 : 0);       // a thread may still read the input
}
