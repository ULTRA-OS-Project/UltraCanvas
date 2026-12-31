// Tests/UltraMail/test_workers.cpp
// The counted threads: the program's end waits for them, but not for ever.
// Version: 0.1.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework / ULTRA OS
#include "test_framework.h"

#include "UltraMailWorkers.h"

#include <atomic>
#include <chrono>
#include <memory>

using namespace UltraMail;
using namespace std::chrono_literals;

TEST(the_end_waits_for_the_workers_but_not_for_ever) {
    REQUIRE(WaitForWorkers(5s));   // what an earlier test started
    auto go = std::make_shared<std::atomic<bool>>(false);
    auto held = std::make_shared<int>(1);   // what a worker captured
    std::atomic<int> done{0};
    for (int i = 0; i < 3; ++i)
        StartWorker([go, held, &done]() {
            while (!go->load()) std::this_thread::sleep_for(1ms);
            ++done;
        });
    REQUIRE_EQ(WorkersRunning(), 3);
    // One that is stuck in the network does not hold the end up.
    REQUIRE(!WaitForWorkers(20ms));
    go->store(true);
    REQUIRE(WaitForWorkers(5s));
    REQUIRE_EQ(done.load(), 3);
    REQUIRE_EQ(WorkersRunning(), 0);
    // Counted until what it held is released: a store or a plug-in in it too.
    REQUIRE_EQ(held.use_count(), 1L);
}
