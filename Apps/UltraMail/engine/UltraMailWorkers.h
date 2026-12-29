// Apps/UltraMail/engine/UltraMailWorkers.h
// The threads UltraMail starts for what must not hold the window: mail checks,
// downloads, sending, sign-ins. They run on their own and use the stores, the
// plug-ins and the settings, which go when the program ends - so they are
// counted, and main() waits for them before it lets those go.
// Version: 0.1.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <chrono>
#include <thread>
#include <utility>

namespace UltraMail {

// Counts as a running worker while it lives.
class WorkerMark {
public:
    WorkerMark();
    ~WorkerMark();
    WorkerMark(WorkerMark&& other) noexcept : counted_(std::exchange(other.counted_, false)) {}
    WorkerMark(const WorkerMark&) = delete;
    WorkerMark& operator=(const WorkerMark&) = delete;
    WorkerMark& operator=(WorkerMark&&) = delete;

private:
    bool counted_ = true;
};

// Runs `work` on a thread of its own, counted until it has returned and what it
// captured is released.
template <class Work>
void StartWorker(Work work) {
    std::thread([mark = WorkerMark(), work = std::move(work)]() mutable { work(); }).detach();
}

int WorkersRunning();

// Waits until no worker is running, at most `longest`; false when one still is.
bool WaitForWorkers(std::chrono::milliseconds longest);

} // namespace UltraMail
