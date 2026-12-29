// Apps/UltraMail/engine/UltraMailWorkers.cpp
// Version: 0.1.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraMailWorkers.h"

#include <condition_variable>
#include <mutex>

namespace UltraMail {

namespace {

struct Running {
    std::mutex              lock;
    std::condition_variable ended;
    int                     count = 0;
};

// Never destroyed: a worker may end while the program's statics are going.
Running& State() {
    static Running* state = new Running;
    return *state;
}

} // namespace

WorkerMark::WorkerMark() {
    Running& s = State();
    std::lock_guard<std::mutex> hold(s.lock);
    ++s.count;
}

WorkerMark::~WorkerMark() {
    if (!counted_) return;
    Running& s = State();
    std::lock_guard<std::mutex> hold(s.lock);
    --s.count;
    s.ended.notify_all();
}

int WorkersRunning() {
    Running& s = State();
    std::lock_guard<std::mutex> hold(s.lock);
    return s.count;
}

bool WaitForWorkers(std::chrono::milliseconds longest) {
    Running& s = State();
    std::unique_lock<std::mutex> hold(s.lock);
    return s.ended.wait_for(hold, longest, [&s] { return s.count == 0; });
}

} // namespace UltraMail
