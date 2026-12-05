// Apps/FontFinder/ui/FontJobs.h
// A few worker threads taking jobs in the order they were posted:
// FontFinder's downloads, installs and catalogue refreshes. A job never
// touches the window; it hands its result to the UI thread. Destroying the
// queue drops the jobs not started and waits for the running ones.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

namespace FontFinder {

class JobQueue {
public:
    explicit JobQueue(int threads) {
        for (int i = 0; i < threads; ++i) workers_.emplace_back([this] { Run(); });
    }
    ~JobQueue() {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            stop_ = true;
            jobs_.clear();
        }
        wake_.notify_all();
        for (std::thread& worker : workers_) worker.join();
    }
    JobQueue(const JobQueue&) = delete;
    JobQueue& operator=(const JobQueue&) = delete;

    void Post(std::function<void()> job) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            jobs_.push_back(std::move(job));
        }
        wake_.notify_one();
    }
    // The jobs not started yet are dropped (a new page of previews wants
    // its own first).
    void DropPending() {
        std::lock_guard<std::mutex> lock(mutex_);
        jobs_.clear();
    }

private:
    void Run() {
        for (;;) {
            std::function<void()> job;
            {
                std::unique_lock<std::mutex> lock(mutex_);
                wake_.wait(lock, [this] { return stop_ || !jobs_.empty(); });
                if (stop_) return;
                job = std::move(jobs_.front());
                jobs_.pop_front();
            }
            job();
        }
    }

    std::mutex mutex_;
    std::condition_variable wake_;
    std::deque<std::function<void()>> jobs_;
    bool stop_ = false;
    std::vector<std::thread> workers_;
};

} // namespace FontFinder
