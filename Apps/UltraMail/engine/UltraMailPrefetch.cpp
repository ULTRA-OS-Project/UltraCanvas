// Apps/UltraMail/engine/UltraMailPrefetch.cpp
// Version: 0.1.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraMailPrefetch.h"

#include "UltraMailSecureMime.h"
#include "UltraMailStorage.h"
#include "UltraMailTrace.h"
#include "UltraMailWorkers.h"

#include "HTMLReader/HTMLDocument.h"   // HTML::ExtractPlainText
#include "UltraCanvasPathUtf8.h"

#include <algorithm>
#include <filesystem>
#include <mutex>
#include <optional>

namespace UltraMail {

namespace fs = std::filesystem;
using UltraCanvas::PathFromUtf8;

std::vector<int> PrefetchRows(int selected, int rowCount, const PrefetchWindow& window) {
    std::vector<int> rows;
    if (selected < 0 || selected >= rowCount) return rows;
    for (int step = 1; step <= std::max(window.below, window.above); ++step) {
        if (step <= window.below && selected + step < rowCount) rows.push_back(selected + step);
        if (step <= window.above && selected - step >= 0)       rows.push_back(selected - step);
    }
    return rows;
}

std::string MessageKey(const MessageEnvelope& message) {
    return message.accountId + "\n" + message.folder + "\n" + std::to_string(message.uid);
}

bool StampOf(const std::string& path, BodyStamp& out) {
    std::error_code ec;
    const fs::path file = PathFromUtf8(path);
    const std::uintmax_t size = fs::file_size(file, ec);
    if (ec) return false;
    const auto modified = fs::last_write_time(file, ec);
    if (ec) return false;
    out.size = size;
    out.modified = static_cast<std::int64_t>(modified.time_since_epoch().count());
    return true;
}

std::size_t PreparedMessage::Bytes() const {
    std::size_t bytes = raw.size() + parsed.body.size() + plainText.size();
    for (const Attachment& a : parsed.attachments) bytes += a.data.size();
    for (const auto& [id, data] : images.byContentId) bytes += data.size();
    for (const auto& [location, data] : images.byContentLocation) bytes += data.size();
    return bytes;
}

PreparedMessage PrepareText(std::string raw) {
    PreparedMessage out;
    out.raw = std::move(raw);
    out.parsed = MimeCodec::Parse(out.raw);
    if (out.parsed.bodyIsHtml) {
        out.plainText = UltraCanvas::HTML::ExtractPlainText(
            out.parsed.body, UltraCanvas::HTML::PlainTextLayout::Lines);
        out.images = CollectInlineImages(out.raw);
    } else {
        out.plainText = out.parsed.body;
    }
    return out;
}

PreparedMessagePtr PrepareMessageFile(const std::string& path) {
    BodyStamp stamp;
    if (!StampOf(path, stamp)) return nullptr;
    auto failed = [&stamp](PreparedMessage::Problem problem, std::string error) {
        auto out = std::make_shared<PreparedMessage>();
        out->problem = problem;
        out->error   = std::move(error);
        out->stamp   = stamp;
        return out;
    };
    // Opened with the mailbox's body key: stored mail is sealed at rest. A
    // file that cannot be read says so instead of looking as if it were never
    // downloaded.
    std::string raw, error;
    bool undecryptable = false;
    if (!ReadBodyFile(path, raw, &error, &undecryptable))
        return failed(undecryptable ? PreparedMessage::Problem::Undecryptable
                                    : PreparedMessage::Problem::Unreadable, error);

    auto out = std::make_shared<PreparedMessage>();
    if (SecureFormOf(raw) != SecureMethod::Plain) {
        out->raw = std::move(raw);
        out->secureForm = true;
    } else {
        *out = PrepareText(std::move(raw));
    }
    out->stamp = stamp;
    return out;
}

// ---- PreparedMessages -------------------------------------------------------

void PreparedMessages::Drop(std::list<Entry>::iterator it) {
    bytes_ -= it->bytes;
    index_.erase(it->key);
    entries_.erase(it);
}

void PreparedMessages::Keep(const std::string& key, PreparedMessagePtr message) {
    if (auto old = index_.find(key); old != index_.end()) Drop(old->second);
    // What could not be read is tried again the next time, not remembered.
    if (!message || message->problem != PreparedMessage::Problem::Nothing) return;
    const std::size_t bytes = message->Bytes();
    if (bytes > maxBytes_ / 2) return;
    entries_.push_front({key, std::move(message), bytes});
    index_[key] = entries_.begin();
    bytes_ += bytes;
    while (entries_.size() > maxCount_ || bytes_ > maxBytes_) Drop(std::prev(entries_.end()));
}

PreparedMessagePtr PreparedMessages::Find(const std::string& key, const BodyStamp& now) {
    const auto found = index_.find(key);
    if (found == index_.end()) return nullptr;
    if (!(found->second->message->stamp == now)) {
        Drop(found->second);
        return nullptr;
    }
    entries_.splice(entries_.begin(), entries_, found->second);   // the last used first
    return entries_.front().message;
}

void PreparedMessages::Clear() {
    entries_.clear();
    index_.clear();
    bytes_ = 0;
}

// ---- MessagePreparer --------------------------------------------------------

struct MessagePreparer::State {
    std::mutex      lock;
    std::deque<Job> waiting;
    ReadyFn         ready;
    std::string     current;          // the key being prepared now
    bool            running = false;
    bool            stopped = false;
};

MessagePreparer::MessagePreparer() : state_(std::make_shared<State>()) {}

MessagePreparer::~MessagePreparer() {
    std::lock_guard<std::mutex> hold(state_->lock);
    state_->stopped = true;
    state_->waiting.clear();
}

void MessagePreparer::Want(std::vector<Job> jobs, ReadyFn ready) {
    {
        std::lock_guard<std::mutex> hold(state_->lock);
        state_->waiting.clear();
        for (Job& job : jobs)
            if (job.key != state_->current) state_->waiting.push_back(std::move(job));
        state_->ready = std::move(ready);
        if (state_->waiting.empty() || state_->running) return;
        state_->running = true;
    }
    // Detached, on a state it shares: a slow disk holds neither the window
    // nor the program's end.
    StartWorker([state = state_]() {
        for (;;) {
            Job job;
            ReadyFn ready;
            {
                std::lock_guard<std::mutex> hold(state->lock);
                state->current.clear();
                if (state->stopped || state->waiting.empty()) {
                    state->running = false;
                    return;
                }
                job = std::move(state->waiting.front());
                state->waiting.pop_front();
                state->current = job.key;
                ready = state->ready;
            }
            PreparedMessagePtr message;
            {
                Trace::Stage step("Prepare a message near the one being read", 50);
                message = PrepareMessageFile(job.path);
            }
            if (message && ready) ready(job.key, std::move(message));
        }
    });
}

// ---- PrefetchQueue ----------------------------------------------------------

void PrefetchQueue::Want(std::vector<MessageEnvelope> messages, std::int64_t now) {
    std::erase_if(failed_, [now](const auto& f) { return now - f.second >= kRetrySec; });
    waiting_.clear();
    for (MessageEnvelope& m : messages) {
        const std::string key = MessageKey(m);
        if (key != running_ && !failed_.count(key)) waiting_.push_back(std::move(m));
    }
}

bool PrefetchQueue::Begin(MessageEnvelope& next) {
    if (!running_.empty() || waiting_.empty()) return false;
    next = std::move(waiting_.front());
    waiting_.pop_front();
    running_ = MessageKey(next);
    return true;
}

void PrefetchQueue::End(bool ok, std::int64_t now) {
    if (!ok) {
        failed_[running_] = now;
        waiting_.clear();
    }
    running_.clear();
}

} // namespace UltraMail
