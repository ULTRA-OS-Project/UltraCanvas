// UltraAI/adapters/marian/src/MarianTranslator.cpp
// Version: 0.2.1 - says that the user's own AI works (UltraAIOwnUse.h)
// Version: 0.2.0 - finds out the source language when none is named
// Version: 0.1.0
// Last Modified: 2026-12-27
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
constexpr const char* kVocabularyFileName = "vocab.spm";
constexpr const char* kUnknownLanguage = "unknown-language";

// The models were trained on sentences; a longer one is cut between words.
constexpr size_t kLongestSentence = 128;

Error MakeError(ErrorCode code, std::string message, std::string providerCode = {}) {
    Error e;
    e.code = code;
    e.message = std::move(message);
    e.providerCode = std::move(providerCode);
    return e;
}

// "de-AT" and "DE" are "de": there is one model for a language.
std::string BaseLanguage(const std::string& tag) {
    std::string base = tag.substr(0, tag.find_first_of("-_"));
    for (char& c : base) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return base;
}

bool IsLanguageCode(const std::string& code) {
    return (code.size() == 2 || code.size() == 3) &&
           std::all_of(code.begin(), code.end(), [](char c) { return c >= 'a' && c <= 'z'; });
}

fs::path ModelFolder(const std::string& root, const std::string& source, const std::string& target) {
    return UltraCanvas::PathFromUtf8(root) / UltraCanvas::PathFromUtf8(source + "-" + target);
}

bool HasModel(const std::string& root, const std::string& source, const std::string& target) {
    std::error_code ec;
    const fs::path folder = ModelFolder(root, source, target);
    return fs::is_regular_file(folder / kModelFileName, ec) &&
           fs::is_regular_file(folder / kVocabularyFileName, ec);
}

// One direction, loaded.
class Direction {
public:
    static std::shared_ptr<Direction> Load(const fs::path& folder, const std::string& source, std::string& error) {
        auto direction = std::make_shared<Direction>();
        direction->source_ = source;
        ModelFile file;
        if (!direction->vocabulary_.Read(UltraCanvas::PathToUtf8(folder / kVocabularyFileName), error) ||
            !file.Read(UltraCanvas::PathToUtf8(folder / kModelFileName), error) ||
            !direction->network_.Build(file, error)) {
            return nullptr;
        }
        const size_t pieces = direction->vocabulary_.Size();
        if (pieces != direction->network_.VocabularySize()) {
            error = "the model and the vocabulary do not belong together";
            return nullptr;
        }
        std::vector<int32_t> notText;
        for (size_t i = 0; i < pieces; ++i) {
            const int32_t id = static_cast<int32_t>(i);
            if (!direction->vocabulary_.IsText(id) && id != direction->vocabulary_.EndOfSentence()) {
                notText.push_back(id);
            }
        }
        direction->network_.ForbidPieces(notText);
        return direction;
    }

    // `confidence` is lowered to this sentence's when that is lower.
    std::string Translate(const std::string& sentence, double& confidence) const {
        const std::vector<int32_t> ids = vocabulary_.Encode(WriteClockTimes(sentence, source_));
        std::string result;
        for (size_t start = 0; start < ids.size();) {
            size_t end = std::min(ids.size(), start + kLongestSentence);
            if (end < ids.size()) {
                size_t word = end;
                while (word > start + 1 && !vocabulary_.StartsWord(ids[word])) --word;
                if (word > start + 1) end = word;
            }
            std::vector<int32_t> source(ids.begin() + static_cast<long>(start),
                                        ids.begin() + static_cast<long>(end));
            source.push_back(vocabulary_.EndOfSentence());
            const Network::Output out =
                network_.Translate(source, vocabulary_.EndOfSentence(), 2 * source.size() + 10);
            // One that never ended is a model repeating itself.
            confidence = std::min(confidence, out.cutOff ? 0.0 : std::exp(out.averageLogProbability));
            if (!result.empty()) result += ' ';
            result += vocabulary_.Decode(out.ids);
            start = end;
        }
        return result;
    }

private:
    std::string source_;            // the language it translates from
    Vocabulary vocabulary_;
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
        const std::string source = BaseLanguage(request.sourceLanguage);
        const std::string target = BaseLanguage(request.targetLanguage);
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
            result.text = task.route.empty() ? text : TranslateText(text, task.source, task.route, result.confidence);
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
    static std::string TranslateText(const std::string& text, const std::string& source,
                                     const std::vector<std::shared_ptr<Direction>>& route,
                                     double& confidence) {
        std::string result;
        for (const MessagePart& part : SplitSentences(WriteClockTimes(text, source), source)) {
            if (!part.translate) {
                result += part.text;
                continue;
            }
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
                direction = Direction::Load(ModelFolder(root_, from, to), from, why);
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
        const size_t dash = name.find('-');
        if (dash == std::string::npos) continue;
        const std::string source = name.substr(0, dash);
        const std::string target = name.substr(dash + 1);
        if (IsLanguageCode(source) && IsLanguageCode(target) && HasModel(modelRoot, source, target)) {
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
