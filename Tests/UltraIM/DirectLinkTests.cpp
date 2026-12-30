// Tests/UltraIM/DirectLinkTests.cpp
// A direct link between two devices (DirectLinks.h) comes about when both are
// there - also when the first offer reached nobody, when both offer at once,
// and when one device offers while it is taking the other's offer. And when
// everything is closed, nothing of it is still going on.
//
// Two ends in this program with a wire in between that hands signalling over
// in the order it was sent, as the relay does, and loses what a test tells it
// to. The connections are real ones, over this machine's own addresses.
// Parts, by name on the command line: lost, both, building, replaced, closed.
// Version: 0.1.1 - all links closed while a message is being handled
// Version: 0.1.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework

#include "DirectTestSupport.h"

#include "DirectLinks.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <deque>
#include <thread>

namespace {

// Who keeps their offer when both offered: the smaller address.
const char* const kSmall = "aaaa/1111";
const char* const kLarge = "bbbb/2222";

// An attempt has this long. None of these waits for that to be over: what
// opens has to open at the first try.
constexpr int kSoon = 5;

int64_t NowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::system_clock::now().time_since_epoch()).count();
}

struct Signal {
    std::string from, to, kind, session, data;
};

// One device's end.
struct End {
    std::string address;
    LinkManager links;
    std::atomic<int> opened{0}, closed{0};
    std::mutex mutex;
    std::vector<std::string> heard;
    std::function<void(const std::string& text)> handles;   // each message, before it counts as heard; set before there is a link

    bool Heard(const std::string& text) {
        std::lock_guard<std::mutex> lock(mutex);
        return std::find(heard.begin(), heard.end(), text) != heard.end();
    }
};

// What carries the signalling: each end hears it in a thread of its own, as a
// ChatCube does from its relay, one message after the other.
class Wire {
public:
    // Whether a signal is lost on its way.
    std::function<bool(const Signal&)> loses;

    Wire() {
        Attach(lower, kSmall);
        Attach(higher, kLarge);
        threads_.emplace_back([this]() { Deliver(lower, toSmall_); });
        threads_.emplace_back([this]() { Deliver(higher, toLarge_); });
    }
    ~Wire() {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            over_ = true;
            cv_.notify_all();
        }
        for (std::thread& t : threads_) t.join();
        lower.links.CloseAll();     // (and with that nothing of the engine's is in there any more)
        higher.links.CloseAll();
    }

    void Hold(bool held) {
        std::lock_guard<std::mutex> lock(mutex_);
        held_ = held;
        cv_.notify_all();
    }
    // How many signals of a kind have been sent to an end, lost ones too.
    int Sent(const std::string& to, const std::string& kind) {
        std::lock_guard<std::mutex> lock(mutex_);
        int n = 0;
        for (const Signal& s : sent_) n += s.to == to && s.kind == kind;
        return n;
    }

    // How many of a kind an end has taken in and dealt with.
    int Handled(const std::string& by, const std::string& kind) {
        std::lock_guard<std::mutex> lock(mutex_);
        int n = 0;
        for (const Signal& s : handled_) n += s.to == by && s.kind == kind;
        return n;
    }

    // Both ends have the link, and it is one and the same: each hears the other.
    bool Works(int seconds = kSoon) {
        if (!WaitUntil([this]() { return lower.links.IsOpen(kLarge) && higher.links.IsOpen(kSmall); }, seconds)) return false;
        const std::string word = "word " + std::to_string(++words_);
        return WaitUntil([&]() {
            lower.links.Send(kLarge, word + " from the small one");
            higher.links.Send(kSmall, word + " from the large one");
            return lower.Heard(word + " from the large one") && higher.Heard(word + " from the small one");
        }, seconds);
    }

    End lower, higher;       // by their addresses

private:
    void Attach(End& end, const std::string& address) {
        end.address = address;
        end.links.SetLocalUserId(address);
        end.links.sendSignal = [this, address](const std::string& to, const std::string& kind, const std::string& session,
                                               const std::string& data) {
            const Signal signal{address, to, kind, session, data};
            const bool lost = loses && loses(signal);
            std::lock_guard<std::mutex> lock(mutex_);
            sent_.push_back(signal);
            if (!lost) (to == kSmall ? toSmall_ : toLarge_).push_back(signal);
            cv_.notify_all();
        };
        end.links.onOpen = [&end](const std::string&) { ++end.opened; };
        end.links.onClosed = [&end](const std::string&) { ++end.closed; };
        end.links.onMessage = [&end](const std::string&, const std::string& text) {
            if (end.handles) end.handles(text);
            std::lock_guard<std::mutex> lock(end.mutex);
            end.heard.push_back(text);
        };
    }
    void Deliver(End& end, std::deque<Signal>& queue) {
        std::unique_lock<std::mutex> lock(mutex_);
        while (true) {
            cv_.wait(lock, [&]() { return over_ || (!held_ && !queue.empty()); });
            if (over_) return;
            const Signal signal = queue.front();
            queue.pop_front();
            lock.unlock();
            end.links.HandleSignal(signal.from, signal.kind, signal.session, signal.data);
            lock.lock();
            handled_.push_back(signal);
        }
    }

    std::mutex mutex_;
    std::condition_variable cv_;
    std::deque<Signal> toSmall_, toLarge_;
    std::vector<Signal> sent_, handled_;
    std::vector<std::thread> threads_;
    std::atomic<int> words_{0};
    bool held_ = false, over_ = false;
};

// ============================================================================
// LOST
// ============================================================================

// A device that connects a moment after it was offered a link: the offer is
// gone. It offers one itself a moment later, having something to send.
void TestAnOfferThatReachedNobody() {
    std::printf("  an offer that reached nobody, and the other device's own a moment later\n");
    for (const bool smallFirst : {true, false}) {
        std::atomic<bool> there{false};
        Wire wire;
        End& first = smallFirst ? wire.lower : wire.higher;
        End& second = smallFirst ? wire.higher : wire.lower;
        wire.loses = [&](const Signal& s) { return s.to == second.address && !there; };
        first.links.Ensure(second.address);
        CHECK(WaitUntil([&]() { return wire.Sent(second.address, "offer") == 1 && wire.Sent(second.address, "ice") > 0; }));
        Nap(200);
        there = true;
        CHECK(!second.links.Has(first.address));
        second.links.Ensure(first.address);
        CHECK(wire.Works());
        CHECK(first.closed == 0 && second.closed == 0);     // nobody takes it for a failure, and leaves it be
        CHECK(first.opened == 1 && second.opened == 1);
    }
}

// Nobody there at all: it is over when its time is, and said to have failed.
void TestADeviceThatIsNotThere() {
    std::printf("  a device that is not there\n");
    Wire wire;
    wire.loses = [](const Signal& s) { return s.to == kLarge; };
    wire.lower.links.Ensure(kLarge);
    CHECK(WaitUntil([&]() { return wire.Sent(kLarge, "offer") == 1; }));
    Nap(300);
    wire.lower.links.ExpireStale(NowMs(), 60000);
    CHECK(wire.lower.links.Has(kLarge) && wire.lower.closed == 0);
    wire.lower.links.ExpireStale(NowMs(), 100);
    CHECK(!wire.lower.links.Has(kLarge) && wire.lower.closed == 1);
    CHECK(wire.Sent(kLarge, "offer") == 1);
}

// ============================================================================
// BOTH
// ============================================================================

// Both offers on their way at once, and neither lost: one link comes of it.
void TestBothOfferAtOnce() {
    std::printf("  both offer at once\n");
    for (int round = 0; round < 5; ++round) {
        Wire wire;
        wire.Hold(true);
        wire.lower.links.Ensure(kLarge);
        wire.higher.links.Ensure(kSmall);
        CHECK(WaitUntil([&]() { return wire.Sent(kLarge, "offer") == 1 && wire.Sent(kSmall, "offer") == 1; }));
        wire.Hold(false);
        CHECK(wire.Works());
        CHECK(wire.lower.opened == 1 && wire.higher.opened == 1 && wire.lower.closed == 0 && wire.higher.closed == 0);
        // It settles: nobody goes on offering.
        const int offers = wire.Sent(kLarge, "offer") + wire.Sent(kSmall, "offer");
        CHECK(offers <= 3);
        Nap(200);
        CHECK(wire.Sent(kLarge, "offer") + wire.Sent(kSmall, "offer") == offers);
    }
}

// The larger address offered, was answered, and lost all of it - it was
// started again. Its new offer counts: the smaller one has none of its own.
void TestTheOtherOneOffersAgain() {
    std::printf("  the other device offers again while the first is still being built\n");
    std::atomic<bool> answered{false};
    Wire wire;
    wire.loses = [&](const Signal& s) { return s.to == kLarge && !answered; };
    wire.higher.links.Ensure(kSmall);
    CHECK(WaitUntil([&]() { return wire.Sent(kLarge, "answer") == 1; }));
    wire.higher.links.CloseAll();
    answered = true;
    wire.higher.links.Ensure(kSmall);
    CHECK(wire.Works() && wire.Sent(kSmall, "offer") == 2);
}

// ============================================================================
// BUILDING
// ============================================================================

// The other device's offer comes in while this one is about to make its own.
// The larger address takes it: the attempt that is over ends itself, and not
// the link that took its place. The smaller one goes on with its own, which
// goes out once - the other device is there to hear it.
void TestAnOfferWhileOneIsBeingMade() {
    std::printf("  the other device's offer while one is being made here\n");
    for (const bool larger : {true, false}) {
        std::atomic<int> times{0};
        Wire wire;
        End& building = larger ? wire.higher : wire.lower;
        End& other = larger ? wire.lower : wire.higher;
        wire.Hold(true);
        other.links.Ensure(building.address);
        CHECK(WaitUntil([&]() { return wire.Sent(building.address, "offer") == 1; }));
        building.links.beforeChannel = [&](const std::string&) {
            if (++times > 1) return;
            wire.Hold(false);
            CHECK(WaitUntil([&]() { return wire.Handled(building.address, "offer") == 1; }));
        };
        building.links.Ensure(other.address);
        CHECK(times == 1 && wire.Works());
        CHECK(building.closed == 0 && other.closed == 0 && building.opened == 1);
        CHECK(wire.Sent(other.address, "offer") == (larger ? 0 : 1));
    }
}

// ============================================================================
// REPLACED
// ============================================================================

// The other device's offer takes the place of this one's while something here
// keeps asking for a link: the offer is not given to a link begun in between.
void TestAskedForWhileOneIsReplaced() {
    std::printf("  a link asked for all the while one is replaced\n");
    for (int round = 0; round < 8; ++round) {
        Wire wire;
        wire.Hold(true);
        wire.lower.links.Ensure(kLarge);
        wire.higher.links.Ensure(kSmall);
        CHECK(WaitUntil([&]() { return wire.Sent(kLarge, "offer") == 1 && wire.Sent(kSmall, "offer") == 1; }));
        std::atomic<bool> enough{false};
        std::thread asking([&]() { while (!enough) wire.higher.links.Ensure(kSmall); });
        wire.Hold(false);
        const bool works = wire.Works();
        enough = true;
        asking.join();
        CHECK(works && wire.Sent(kSmall, "offer") == 1);
        CHECK(wire.lower.closed == 0 && wire.higher.closed == 0);
    }
}

// ============================================================================
// CLOSED
// ============================================================================

// Everything is closed while a message is being handled, and more of them are
// on their way: CloseAll is back when that one is done, and none comes after.
// Whoever handles them - ChatCube, when it is closed - may be gone then.
void TestClosedWhileAMessageIsHandled() {
    std::printf("  all links closed while a message is being handled\n");
    for (int round = 0; round < 5; ++round) {
        std::atomic<bool> begun{false}, done{false};
        std::atomic<int> handled{0};
        Wire wire;
        wire.higher.handles = [&](const std::string& text) {
            ++handled;
            if (text != "slow") return;
            begun = true;
            Nap(150);
            done = true;
        };
        wire.lower.links.Ensure(kLarge);
        CHECK(wire.Works());
        wire.lower.links.Send(kLarge, "slow");
        for (int i = 0; i < 50; ++i) wire.lower.links.Send(kLarge, "more");
        CHECK(WaitUntil([&]() { return begun.load(); }, kSoon));
        wire.higher.links.CloseAll();
        CHECK(done);
        const int then = handled;
        Nap(50);
        CHECK(handled == then && !wire.higher.links.Has(kSmall));
    }
}

// A message says that all is over: closed from where it is handled, which does not wait for itself.
void TestClosedByAMessage() {
    std::printf("  all links closed by a message\n");
    std::atomic<bool> closed{false};
    Wire wire;
    wire.higher.handles = [&](const std::string& text) {
        if (text != "over") return;
        wire.higher.links.CloseAll();
        closed = true;
    };
    wire.lower.links.Ensure(kLarge);
    CHECK(wire.Works());
    wire.lower.links.Send(kLarge, "over");
    CHECK(WaitUntil([&]() { return closed.load(); }, kSoon));
}

} // namespace

int main(int argc, char** argv) {
    const std::vector<std::string> parts = {"lost", "both", "building", "replaced", "closed"};
    const auto wanted = [&](const std::string& part) {
        for (int i = 1; i < argc; ++i) {
            if (part == argv[i]) return true;
        }
        return argc < 2;
    };
    for (int i = 1; i < argc; ++i) {
        if (std::find(parts.begin(), parts.end(), argv[i]) == parts.end()) {
            std::printf("DirectLinkTests: no part \"%s\"\n", argv[i]);
            return 2;
        }
    }
    const UltraRtcResult engine = UltraRtc_Initialize();
    if (!engine) {
        // Built without a WebRTC engine: there are no direct links then.
        std::printf("DirectLinkTests: SKIP (%s)\n", engine.message.c_str());
        return 0;
    }
    if (wanted("lost")) {
        TestAnOfferThatReachedNobody();
        TestADeviceThatIsNotThere();
    }
    if (wanted("both")) {
        TestBothOfferAtOnce();
        TestTheOtherOneOffersAgain();
    }
    if (wanted("building")) TestAnOfferWhileOneIsBeingMade();
    if (wanted("replaced")) TestAskedForWhileOneIsReplaced();
    if (wanted("closed")) {
        TestClosedWhileAMessageIsHandled();
        TestClosedByAMessage();
    }
    UltraRtc_Shutdown();
    std::printf("DirectLinkTests: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
