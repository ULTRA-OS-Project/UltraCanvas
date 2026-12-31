// Apps/ChatCube/ui/ChatCubeTranslation.cpp
// Version: 0.2.0 - Japanese, and Chinese in both its ways of writing
// Version: 0.1.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework / ULTRA OS

#include "ChatCubeTranslation.h"

#include "ChatCubeMarkdown.h"

#include "UltraLocalisation/UltraLocalisation.h"

#ifdef CHATCUBE_HAS_TRANSLATION
#include "UltraAIMarianModels.h"
#include "UltraAIMarianTranslator.h"
#endif

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <map>
#include <mutex>
#include <optional>
#include <thread>
#include <utility>

using namespace UltraCanvas;

namespace ChatCube {

namespace {

// How long the models stay in memory after the last translation.
constexpr std::chrono::minutes kRestAfter(5);
// The Settings page's figures, not more often than an eye follows.
constexpr std::chrono::milliseconds kProgressEvery(250);

// A thread that does one thing after another. What is left when it goes is
// dropped: a translation nobody is there to read.
class Worker {
public:
    // `onIdle` is called once when there was nothing to do for `after`.
    explicit Worker(std::function<void()> onIdle = nullptr, std::chrono::milliseconds after = {})
        : onIdle_(std::move(onIdle)), after_(after), thread_([this]() { Run(); }) {}
    ~Worker() {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            stop_ = true;
        }
        wake_.notify_all();
        thread_.join();
    }
    void Post(std::function<void()> job) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            jobs_.push_back(std::move(job));
        }
        wake_.notify_one();
    }

private:
    void Run() {
        bool rested = true;
        std::unique_lock<std::mutex> lock(mutex_);
        const auto due = [this]() { return stop_ || !jobs_.empty(); };
        for (;;) {
            if (rested || !onIdle_) wake_.wait(lock, due);
            else wake_.wait_for(lock, after_, due);
            if (stop_) return;
            std::function<void()> job;
            if (jobs_.empty()) {
                job = onIdle_;
                rested = true;
            } else {
                job = std::move(jobs_.front());
                jobs_.pop_front();
                rested = false;
            }
            lock.unlock();
            job();
            lock.lock();
        }
    }

    std::function<void()> onIdle_;
    std::chrono::milliseconds after_;
    std::mutex mutex_;
    std::condition_variable wake_;
    std::deque<std::function<void()>> jobs_;
    bool stop_ = false;
    std::thread thread_;            // the last: it runs as soon as it is there
};

} // namespace

#ifdef CHATCUBE_HAS_TRANSLATION

struct Translation::State {
    explicit State(ToUI post) : toUI(std::move(post)), root(UltraAI::MarianModelFolder()) {
        UltraAI::TranslatorConfig config;
        config.providerOptions["modelRoot"] = root;
        makeTranslator = [config]() { return UltraAI::CreateMarianTranslator(config); };
    }

    struct Entry {
        std::string written;            // the message as it was: an edited one is another
        std::string words;              // what of it is translated
        std::string source, target;
        bool waiting = false;           // for a language
        unsigned long run = 0;          // which Translate it is of
        MessageTranslation shown;
    };
    struct Fetching {
        std::shared_ptr<std::atomic<bool>> stop = std::make_shared<std::atomic<bool>>(false);
        bool started = false;
        double done = 0.0;
    };

    ToUI toUI;
    const std::string root;
    std::map<std::string, Entry> entries;               // client id -> what is under it
    std::map<std::string, Fetching> fetching;           // language -> its download, running or waiting
    std::map<std::string, std::string> errors;          // language -> why it is not here
    unsigned long runs = 0;

    // On the translating thread alone.
    std::function<std::unique_ptr<UltraAI::ITranslator>()> makeTranslator;
    std::unique_ptr<UltraAI::ITranslator> translator;

    // The threads are the last to come and the first to go. Neither runs
    // before there is something for it to do.
    std::unique_ptr<Worker> translating;
    std::unique_ptr<Worker> downloading;

    Worker& Translating() {
        if (!translating) translating = std::make_unique<Worker>([this]() { translator.reset(); }, kRestAfter);
        return *translating;
    }
    Worker& Downloading() {
        if (!downloading) downloading = std::make_unique<Worker>();
        return *downloading;
    }
};

bool Translation::IsBuiltIn() { return UltraAI::CanInstallMarianLanguages(); }

Translation::Translation(ToUI toUI) : state_(std::make_unique<State>(std::move(toUI))) {}

Translation::~Translation() {
    for (auto& [language, fetching] : state_->fetching) *fetching.stop = true;
    state_->downloading.reset();
    state_->translating.reset();
}

static std::vector<std::string> Offered() { return UltraAI::MarianLanguages(); }
static std::string Offer(const std::string& tag) { return UltraAI::MarianLanguageOf(tag); }      // "de-AT" is "de"

Translation::LanguageState Translation::StateOf(const std::string& language) const {
    LanguageState state;
    state.bytes = static_cast<int64_t>(UltraAI::MarianLanguageBytes(language));
    const auto fetching = state_->fetching.find(language);
    if (fetching != state_->fetching.end()) {
        state.stage = fetching->second.started ? Stage::Fetching : Stage::Waiting;
        state.done = fetching->second.done;
    } else if (UltraAI::HasMarianLanguage(state_->root, language)) {
        state.stage = Stage::Here;
    } else if (const auto error = state_->errors.find(language); error != state_->errors.end()) {
        state.error = error->second;
    }
    return state;
}

std::string Translation::FetchHost() { return UltraAI::MarianDownloadHost(); }

void Translation::Fetch(const std::string& language) {
    State* d = state_.get();
    if (d->fetching.count(language) || UltraAI::HasMarianLanguage(d->root, language)) return;
    d->errors.erase(language);
    const std::shared_ptr<std::atomic<bool>> stop = d->fetching[language].stop;
    d->Downloading().Post([this, d, language, stop]() {
        if (!*stop) {
            d->toUI([this, d, language, stop]() {
                const auto it = d->fetching.find(language);
                if (it == d->fetching.end() || it->second.stop != stop) return;
                it->second.started = true;
                if (onLanguagesChanged) onLanguagesChanged();
            });
        }
        auto told = std::chrono::steady_clock::now();
        const UltraAI::Error error = *stop ? UltraAI::Error{UltraAI::ErrorCode::Cancelled, "", ""}
                                           : UltraAI::InstallMarianLanguage(d->root, language,
                                                                            [&](uint64_t now, uint64_t total) {
            const auto time = std::chrono::steady_clock::now();
            if (total > 0 && time - told >= kProgressEvery) {
                told = time;
                const double done = static_cast<double>(now) / static_cast<double>(total);
                d->toUI([this, d, language, stop, done]() {
                    const auto it = d->fetching.find(language);
                    if (it == d->fetching.end() || it->second.stop != stop) return;
                    it->second.done = done;
                    ShowProgress();
                });
            }
            return !stop->load();
        });
        d->toUI([this, d, language, stop, error]() {
            const auto it = d->fetching.find(language);
            if (it == d->fetching.end() || it->second.stop != stop) return;
            d->fetching.erase(it);
            if (!error.IsOk() && error.code != UltraAI::ErrorCode::Cancelled) {
                const std::string host = error.providerCode.empty() ? FetchHost() : error.providerCode;
                d->errors[language] = error.code == UltraAI::ErrorCode::NetworkError
                                          ? TrF("{0} could not be reached", host)
                                      : error.code == UltraAI::ErrorCode::RateLimited
                                          ? TrF("{0} asks to wait a few minutes", host)
                                          : error.message;
            }
            Fetched();
        });
    });
    if (onLanguagesChanged) onLanguagesChanged();
}

void Translation::StopFetching(const std::string& language) {
    State* d = state_.get();
    const auto it = d->fetching.find(language);
    if (it == d->fetching.end()) return;
    *it->second.stop = true;
    d->fetching.erase(it);
    Fetched();
}

// A download came to its end, one way or another: what waited for it is
// translated, or waits no more.
void Translation::Fetched() {
    State* d = state_.get();
    std::vector<std::string> ready;
    std::string why;
    for (auto it = d->entries.begin(); it != d->entries.end();) {
        const State::Entry& entry = it->second;
        const std::vector<std::string> missing =
            entry.waiting ? Missing(entry.source, entry.target) : std::vector<std::string>();
        const auto notComing = std::find_if(missing.begin(), missing.end(),
                                            [&](const std::string& language) { return !d->fetching.count(language); });
        if (entry.waiting && missing.empty()) ready.push_back(it->first);
        if (notComing == missing.end()) {
            ++it;
            continue;
        }
        if (const auto error = d->errors.find(*notComing); error != d->errors.end())
            why = TrF("{0} could not be downloaded: {1}.", NameOf(*notComing), error->second);
        it = d->entries.erase(it);
    }
    for (const std::string& clientId : ready) Run(clientId);
    if (!why.empty() && onError) onError(why);
    ShowProgress();
}

void Translation::ShowProgress() {
    State* d = state_.get();
    for (auto& [clientId, entry] : d->entries) {
        if (!entry.waiting) continue;
        // The one that is on its way, or the next to be.
        for (const std::string& language : Missing(entry.source, entry.target)) {
            const auto it = d->fetching.find(language);
            if (it == d->fetching.end()) continue;
            entry.shown.caption = TrF("Downloading a language: {0}, {1}", NameOf(language),
                                      UltraLocalisation::FormatPercent(it->second.done, 0));
            if (it->second.started) break;
        }
    }
    if (onMessagesChanged) onMessagesChanged();
    if (onLanguagesChanged) onLanguagesChanged();
}

void Translation::Remove(const std::string& language, std::function<void(bool gone)> done) {
    State* d = state_.get();
    StopFetching(language);
    d->errors.erase(language);
    // After the download has let go of its file.
    d->Downloading().Post([this, d, language, done]() {
        const bool gone = UltraAI::RemoveMarianLanguage(d->root, language);
        d->toUI([this, done, gone]() {
            Rest();
            if (onLanguagesChanged) onLanguagesChanged();
            if (done) done(gone);
        });
    });
}

std::string Translation::Guess(const UltraIMMessage& message, const std::vector<std::string>& sameSender) {
    return UltraAI::GuessMarianLanguage(WordsOf(message), sameSender);
}

void Translation::Translate(const UltraIMMessage& message, const std::string& source, const std::string& target) {
    State* d = state_.get();
    const std::string words = WordsOf(message);
    if (words.empty() || source.empty() || target.empty() || source == target) return;
    const std::vector<std::string> missing = Missing(source, target);
    for (const std::string& language : missing)
        if (!d->fetching.count(language)) return;
    State::Entry& entry = d->entries[message.clientMessageId];
    entry = State::Entry();
    entry.written = message.text;
    entry.words = words;
    entry.source = source;
    entry.target = target;
    entry.waiting = !missing.empty();
    if (entry.waiting) ShowProgress();
    else Run(message.clientMessageId);
}

void Translation::Run(const std::string& clientId) {
    State* d = state_.get();
    State::Entry& entry = d->entries[clientId];
    entry.waiting = false;
    entry.run = ++d->runs;
    entry.shown.caption = Tr("Translating\xE2\x80\xA6");
    UltraAI::TranslateRequest request;
    request.texts = {entry.words};
    request.sourceLanguage = entry.source;
    request.targetLanguage = entry.target;
    d->Translating().Post([this, d, clientId, request, run = entry.run]() {
        if (!d->translator) d->translator = d->makeTranslator();
        UltraAI::TranslateResponse response;
        if (d->translator) response = d->translator->Translate(request);
        d->toUI([this, d, clientId, run, response = std::move(response)]() {
            const auto it = d->entries.find(clientId);
            if (it == d->entries.end() || it->second.run != run) return;        // hidden, or asked anew
            if (response.error.IsOk() && !response.results.empty()) {
                it->second.shown.caption = TrF("Translated automatically from {0}", NameOf(it->second.source));
                it->second.shown.text = response.results.front().text;
            } else {
                d->entries.erase(it);
                if (onError) onError(TrF("The message could not be translated: {0}", response.error.message));
            }
            if (onMessagesChanged) onMessagesChanged();
        });
    });
    if (onMessagesChanged) onMessagesChanged();
}

void Translation::Hide(const std::string& clientId) {
    if (state_->entries.erase(clientId) && onMessagesChanged) onMessagesChanged();
}

void Translation::HideAll() {
    if (state_->entries.empty()) return;
    state_->entries.clear();
    if (onMessagesChanged) onMessagesChanged();
}

const MessageTranslation* Translation::Of(const UltraIMMessage& message) const {
    const auto it = state_->entries.find(message.clientMessageId);
    return it != state_->entries.end() && it->second.written == message.text ? &it->second.shown : nullptr;
}

bool Translation::IsWaiting(const UltraIMMessage& message) const {
    const auto it = state_->entries.find(message.clientMessageId);
    return it != state_->entries.end() && it->second.waiting;
}

void Translation::StopWaiting(const UltraIMMessage& message) {
    const auto it = state_->entries.find(message.clientMessageId);
    if (it == state_->entries.end() || !it->second.waiting) return;
    for (const std::string& language : Missing(it->second.source, it->second.target)) StopFetching(language);
}

void Translation::Rest() {
    State* d = state_.get();
    if (d->translating) d->translating->Post([d]() { d->translator.reset(); });
}

std::vector<std::string> Translation::Missing(const std::string& source, const std::string& target) const {
    std::vector<std::string> missing;
    for (const std::string& language : {source, target})
        if (!UltraAI::HasMarianLanguage(state_->root, language)) missing.push_back(language);
    return missing;
}

#else   // without UltraAI's translator: nothing is offered, so nothing of this is called

struct Translation::State {};

bool Translation::IsBuiltIn() { return false; }
Translation::Translation(ToUI) {}
Translation::~Translation() = default;
static std::vector<std::string> Offered() { return {}; }
static std::string Offer(const std::string& tag) { return tag; }
Translation::LanguageState Translation::StateOf(const std::string&) const { return {}; }
std::string Translation::FetchHost() { return {}; }
void Translation::Fetch(const std::string&) {}
void Translation::StopFetching(const std::string&) {}
void Translation::Remove(const std::string&, std::function<void(bool)>) {}
std::string Translation::Guess(const UltraIMMessage&, const std::vector<std::string>&) { return {}; }
void Translation::Translate(const UltraIMMessage&, const std::string&, const std::string&) {}
void Translation::Hide(const std::string&) {}
void Translation::HideAll() {}
const MessageTranslation* Translation::Of(const UltraIMMessage&) const { return nullptr; }
bool Translation::IsWaiting(const UltraIMMessage&) const { return false; }
void Translation::StopWaiting(const UltraIMMessage&) {}
void Translation::Rest() {}
std::vector<std::string> Translation::Missing(const std::string&, const std::string&) const { return {}; }

#endif

std::vector<std::string> Translation::Languages() {
    std::vector<std::pair<std::string, std::string>> named;
    for (const std::string& language : Offered()) named.emplace_back(NameOf(language), language);
    std::sort(named.begin(), named.end(), [](const auto& a, const auto& b) {
        return UltraLocalisation::CompareText(a.first, b.first) < 0;
    });
    std::vector<std::string> languages;
    for (auto& entry : named) languages.push_back(std::move(entry.second));
    return languages;
}

std::string Translation::NameOf(const std::string& language) { return UltraLocalisation::LanguageName(language); }

std::string Translation::Target(const std::string& chosen) {
    const std::vector<std::string> languages = Offered();
    for (const std::string& tag : {chosen, UltraLocalisation::CurrentLanguage()}) {
        const std::string language = Offer(tag);
        if (std::find(languages.begin(), languages.end(), language) != languages.end()) return language;
    }
    return "en";
}

std::string Translation::WordsOf(const UltraIMMessage& message) {
    // A message's own words: not a file's name or a place's.
    if (message.type != UltraIMMessageType::Text && message.type != UltraIMMessageType::Image &&
        message.type != UltraIMMessageType::Video)
        return {};
    const std::string words = LooksLikeMarkdown(message.text) ? ParseMarkdown(message.text).text : message.text;
#ifdef CHATCUBE_HAS_TRANSLATION
    if (!UltraAI::HasWordsToTranslate(words)) return {};
#endif
    return words;
}

} // namespace ChatCube
