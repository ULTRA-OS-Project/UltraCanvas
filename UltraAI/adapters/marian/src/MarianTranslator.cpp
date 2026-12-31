// UltraAI/adapters/marian/src/MarianTranslator.cpp
// Version: 0.3.0 - a vocabulary for each language; Chinese in both its ways of writing
// Version: 0.2.1 - says that the user's own AI works (UltraAIOwnUse.h)
// Version: 0.2.0 - finds out the source language when none is named
// Version: 0.1.0
// Last Modified: 2026-12-31
// Author: UltraAI Module

#include "UltraAIMarianModels.h"
#include "UltraAIMarianTranslator.h"
#include "UltraAIOwnUse.h"

#include "MarianClockTimes.h"
#include "MarianLanguageGuess.h"
#include "MarianMessageText.h"
#include "MarianModelFile.h"
#include "MarianNetwork.h"
#include "MarianVocabulary.h"

#include "../../../../UltraCanvas/include/UltraCanvasPathUtf8.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <map>
#include <mutex>
#include <set>
#include <tuple>
#include <utility>

namespace UltraAI {

namespace fs = std::filesystem;
using namespace Marian;

namespace {

constexpr const char* kProviderId = "marian";
constexpr const char* kBridgeLanguage = "en";
constexpr const char* kModelFileName = "model.bin";
constexpr const char* kVocabularyFileName = "vocab.spm";         // of both languages; or one each:
constexpr const char* kSourceVocabularyFileName = "srcvocab.spm";
constexpr const char* kTargetVocabularyFileName = "trgvocab.spm";
constexpr const char* kUnknownLanguage = "unknown-language";

// The models were trained on sentences; a longer one is cut between words, or
// at a comma where there is nothing between them.
constexpr size_t kLongestSentence = 128;

Error MakeError(ErrorCode code, std::string message, std::string providerCode = {}) {
    Error e;
    e.code = code;
    e.message = std::move(message);
    e.providerCode = std::move(providerCode);
    return e;
}

bool IsLanguageCode(const std::string& code) {
    if (code == "zh-Hans" || code == "zh-Hant") return true;
    return (code.size() == 2 || code.size() == 3) &&
           std::all_of(code.begin(), code.end(), [](char c) { return c >= 'a' && c <= 'z'; });
}

// Whether spaces stand between the sentences of a language, and its words.
bool WritesSpaces(const std::string& language) {
    return language != "ja" && language != "zh-Hans" && language != "zh-Hant";
}

fs::path ModelFolder(const std::string& root, const std::string& source, const std::string& target) {
    return UltraCanvas::PathFromUtf8(root) / UltraCanvas::PathFromUtf8(source + "-" + target);
}

bool HasModel(const std::string& root, const std::string& source, const std::string& target) {
    std::error_code ec;
    const fs::path folder = ModelFolder(root, source, target);
    const auto there = [&](const char* name) { return fs::is_regular_file(folder / name, ec); };
    return there(kModelFileName) &&
           (there(kVocabularyFileName) || (there(kSourceVocabularyFileName) && there(kTargetVocabularyFileName)));
}

// One direction, loaded.
class Direction {
public:
    static std::shared_ptr<Direction> Load(const fs::path& folder, const std::string& source,
                                           const std::string& target, std::string& error) {
        auto direction = std::make_shared<Direction>();
        direction->source_ = source;
        direction->target_ = target;
        std::error_code ec;
        const bool shared = fs::is_regular_file(folder / kVocabularyFileName, ec);
        const auto vocabulary = [&](const char* name) {
            auto read = std::make_shared<Vocabulary>();
            return read->Read(UltraCanvas::PathToUtf8(folder / name), error) ? read : nullptr;
        };
        direction->reads_ = vocabulary(shared ? kVocabularyFileName : kSourceVocabularyFileName);
        direction->writes_ = shared || !direction->reads_ ? direction->reads_ : vocabulary(kTargetVocabularyFileName);
        ModelFile file;
        if (!direction->writes_ ||
            !file.Read(UltraCanvas::PathToUtf8(folder / kModelFileName), error) ||
            !direction->network_.Build(file, error)) {
            return nullptr;
        }
        const Vocabulary& writes = *direction->writes_;
        if (direction->reads_->Size() != direction->network_.SourceSize() ||
            writes.Size() != direction->network_.TargetSize()) {
            error = "the model and the vocabulary do not belong together";
            return nullptr;
        }
        std::vector<int32_t> notText;
        for (size_t i = 0; i < writes.Size(); ++i) {
            const int32_t id = static_cast<int32_t>(i);
            if (!writes.IsText(id) && id != writes.EndOfSentence()) notText.push_back(id);
        }
        direction->network_.ForbidPieces(notText);
        return direction;
    }

    // `confidence` is lowered to this sentence's when that is lower.
    std::string Translate(const std::string& sentence, double& confidence) const {
        const std::vector<int32_t> ids = reads_->Encode(WriteClockTimes(sentence, source_));
        std::string result;
        for (size_t start = 0; start < ids.size();) {
            size_t end = std::min(ids.size(), start + kLongestSentence);
            if (end < ids.size()) {
                size_t word = end;
                const auto cuts = [&](size_t at) {
                    return WritesSpaces(source_) ? reads_->StartsWord(ids[at]) : reads_->EndsClause(ids[at - 1]);
                };
                while (word > start + 1 && !cuts(word)) --word;
                if (word > start + 1) end = word;
            }
            std::vector<int32_t> source(ids.begin() + static_cast<long>(start),
                                        ids.begin() + static_cast<long>(end));
            source.push_back(reads_->EndOfSentence());
            const Network::Output out =
                network_.Translate(source, writes_->EndOfSentence(), 2 * source.size() + 10);
            // One that never ended is a model repeating itself.
            confidence = std::min(confidence, out.cutOff ? 0.0 : std::exp(out.averageLogProbability));
            if (!result.empty() && WritesSpaces(target_)) result += ' ';
            result += writes_->Decode(out.ids);
            start = end;
        }
        if (target_ == "ja") return WriteWideMarks(result, true);
        if (!WritesSpaces(target_)) return DropInventedEvening(WriteWideMarks(result, false), WriteClockTimes(sentence, source_));
        return target_ == kBridgeLanguage && !WritesSpaces(source_) ? DropInventedDayHalf(result, sentence) : result;
    }

private:
    std::string source_, target_;   // the languages it translates from and to
    std::shared_ptr<const Vocabulary> reads_;
    std::shared_ptr<const Vocabulary> writes_;      // the same one, where both languages share it
    Network network_;
};

class MarianTranslator : public ITranslator {
public:
    explicit MarianTranslator(std::string root) : root_(std::move(root)) {}

    TranslatorProviderCapabilities GetCapabilities() const override {
        TranslatorProviderCapabilities caps;
        caps.providerId = kProviderId;
        TranslatorModelInfo info;
        info.id = kProviderId;
        info.displayName = "Offline translation";
        info.runsLocally = true;
        info.supportsAutoDetect = true;
        std::set<std::string> toBridge, fromBridge, languages;
        for (const LanguagePairInfo& pair : ListMarianModels(root_)) {
            languages.insert(pair.source);
            languages.insert(pair.target);
            if (pair.target == kBridgeLanguage) toBridge.insert(pair.source);
            if (pair.source == kBridgeLanguage) fromBridge.insert(pair.target);
            info.pairs.push_back(pair);
        }
        for (const std::string& source : toBridge) {
            for (const std::string& target : fromBridge) {
                const bool known = source == target || HasModel(root_, source, target);
                if (!known) info.pairs.push_back({source, target, false});
            }
        }
        info.supportedLanguages.assign(languages.begin(), languages.end());
        if (!info.pairs.empty()) caps.models.push_back(std::move(info));
        return caps;
    }

    TranslateResponse Translate(const TranslateRequest& request) override {
        TranslateResponse response;
        response.model = kProviderId;
        const std::string source = MarianLanguageOf(request.sourceLanguage);
        const std::string target = MarianLanguageOf(request.targetLanguage);
        if (!IsLanguageCode(target)) {
            response.error = MakeError(ErrorCode::InvalidRequest,
                                       "TranslateRequest::targetLanguage is required");
            return response;
        }
        if (!source.empty() && !IsLanguageCode(source)) {
            response.error = MakeError(ErrorCode::InvalidRequest,
                                       "TranslateRequest::sourceLanguage is not a language code");
            return response;
        }

        // The models of every text before the first is translated: a model
        // that is missing is an answer at once.
        struct Task { std::string source; std::vector<std::shared_ptr<Direction>> route; };
        std::vector<Task> tasks;
        for (const std::string& text : request.texts) {
            Task task;
            task.source = source.empty() ? GuessLanguage(text, request.texts) : source;
            if (task.source.empty() && !HasWordsToTranslate(text)) task.source = target;    // nothing to translate
            if (task.source.empty()) {
                response.error = MakeError(ErrorCode::InvalidRequest,
                    "The language of the text is not clear: set TranslateRequest::sourceLanguage",
                    kUnknownLanguage);
                return response;
            }
            if (task.source != target && !FindRoute(task.source, target, task.route, response.error)) return response;
            tasks.push_back(std::move(task));
        }

        // It computes here, where no transport sees it: an Ultra AI Pool
        // rests meanwhile. A text that needs no model is no use of one.
        std::shared_ptr<void> use;
        for (const Task& task : tasks) {
            if (!use && !task.route.empty()) use = OwnUse::Begin();
        }
        for (size_t i = 0; i < request.texts.size(); ++i) {
            const std::string& text = request.texts[i];
            const Task& task = tasks[i];
            TranslateResult result;
            result.detectedSourceLanguage = task.source;
            result.confidence = 1.0;
            result.text = task.route.empty() ? text : TranslateText(text, task.source, target, task.route, result.confidence);
            response.usage.units += static_cast<int32_t>(text.size());
            response.results.push_back(std::move(result));
        }
        return response;
    }

    std::future<TranslateResponse> TranslateAsync(const TranslateRequest& request) override {
        return std::async(std::launch::async, [this, request]() { return Translate(request); });
    }

    // Every language it knows, whether or not there are models for it. A text
    // without a word to go by has no guesses.
    DetectLanguageResponse DetectLanguage(const DetectLanguageRequest& request) override {
        DetectLanguageResponse response;
        for (const std::string& text : request.texts) {
            const std::vector<LanguageScore> scores = ScoreLanguages(text);
            // The scores are log probabilities: their shares of the whole.
            double sum = 0.0;
            for (const LanguageScore& s : scores) sum += std::exp(s.score - scores.front().score);
            std::vector<LanguageGuess> guesses;
            for (const LanguageScore& s : scores) {
                if (guesses.size() >= static_cast<size_t>(std::max(1, request.topN))) break;
                guesses.push_back({s.language, std::exp(s.score - scores.front().score) / sum});
            }
            response.guesses.push_back(std::move(guesses));
        }
        return response;
    }

private:
    static std::string TranslateText(const std::string& text, const std::string& source, const std::string& target,
                                     const std::vector<std::shared_ptr<Direction>>& route,
                                     double& confidence) {
        std::string result;
        const std::vector<MessagePart> parts = SplitSentences(WriteClockTimes(text, source), source);
        for (size_t i = 0; i < parts.size(); ++i) {
            const MessagePart& part = parts[i];
            const bool afterSentence = i > 0 && parts[i - 1].translate;
            if (!part.translate) {
                // Between two sentences, a space is the reader's language's.
                const bool between = afterSentence && i + 1 < parts.size() && parts[i + 1].translate;
                if (!between || part.text != " " || WritesSpaces(target)) result += part.text;
                continue;
            }
            if (afterSentence && WritesSpaces(target)) result += ' ';
            result += TranslateAroundProtected(part.text, [&](const std::string& sentence) {
                std::string translated = sentence;
                for (const auto& direction : route) {
                    translated = direction->Translate(translated, confidence);
                }
                return translated;
            });
        }
        return result;
    }

    // The direct model, or the two that go through English.
    bool FindRoute(const std::string& source, const std::string& target,
                   std::vector<std::shared_ptr<Direction>>& route, Error& error) {
        std::vector<std::pair<std::string, std::string>> steps;
        if (HasModel(root_, source, target) || source == kBridgeLanguage || target == kBridgeLanguage) {
            steps = {{source, target}};
        } else {
            steps = {{source, kBridgeLanguage}, {kBridgeLanguage, target}};
        }
        for (const auto& [from, to] : steps) {
            if (!HasModel(root_, from, to)) {
                error = MakeError(ErrorCode::ModelNotFound,
                                  "No offline translation model for " + from + "-" + to + " in " + root_,
                                  from + "-" + to);
                return false;
            }
        }
        std::lock_guard<std::mutex> lock(mutex_);
        for (const auto& [from, to] : steps) {
            std::shared_ptr<Direction>& direction = loaded_[from + "-" + to];
            if (!direction) {
                std::string why;
                direction = Direction::Load(ModelFolder(root_, from, to), from, to, why);
                if (!direction) {
                    error = MakeError(ErrorCode::ProviderError,
                                      "The offline translation model cannot be used: " + why);
                    return false;
                }
            }
            route.push_back(direction);
        }
        return true;
    }

    const std::string root_;
    std::mutex mutex_;
    std::map<std::string, std::shared_ptr<Direction>> loaded_;
};

} // namespace

std::vector<LanguagePairInfo> ListMarianModels(const std::string& modelRoot) {
    std::vector<LanguagePairInfo> pairs;
    std::error_code ec;
    for (fs::directory_iterator it(UltraCanvas::PathFromUtf8(modelRoot), ec), end; !ec && it != end;
         it.increment(ec)) {
        const std::string name = UltraCanvas::PathToUtf8(it->path().filename());
        // The dash between the two: "zh-Hans-en" has another one.
        for (size_t dash = name.find('-'); dash != std::string::npos; dash = name.find('-', dash + 1)) {
            const std::string source = name.substr(0, dash);
            const std::string target = name.substr(dash + 1);
            if (IsLanguageCode(source) && IsLanguageCode(target) && HasModel(modelRoot, source, target))
                pairs.push_back({source, target, false});
        }
    }
    std::sort(pairs.begin(), pairs.end(), [](const LanguagePairInfo& a, const LanguagePairInfo& b) {
        return std::tie(a.source, a.target) < std::tie(b.source, b.target);
    });
    return pairs;
}

std::string GuessMarianLanguage(const std::string& text, const std::vector<std::string>& sameWriter) {
    return GuessLanguage(text, sameWriter);
}

bool HasWordsToTranslate(const std::string& text) {
    for (const MessagePart& part : SplitProtected(text))
        if (part.translate && HasLetters(part.text)) return true;
    return false;
}

std::unique_ptr<ITranslator> CreateMarianTranslator(const TranslatorConfig& config, Error* outError) {
    std::string root;
    const auto option = config.providerOptions.find("modelRoot");
    if (option != config.providerOptions.end()) {
        if (const std::string* value = std::get_if<std::string>(&option->second)) root = *value;
    }
    if (root.empty()) root = MarianModelFolder();
    if (outError) *outError = {};
    return std::make_unique<MarianTranslator>(root);
}

} // namespace UltraAI
