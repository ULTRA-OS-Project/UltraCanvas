// UltraAI/src/CapabilityFactories.cpp
// CreateXxx / ListXxxProviders / RegisterXxxProvider implementations for
// every capability except TextLLM (kept in TextLLMFactory.cpp for clarity).
// Each capability owns a small registry; mock adapters self-register when
// the corresponding ULTRAAI_HAS_*_ADAPTER macro is defined.
// Version: 0.3.0 - pictures: the local provider and stable-diffusion-cpp
// Version: 0.2.0 - the qwen-cloud provider (hosted Qwen): embeddings, speech,
//                  images
// Version: 0.1.0
// Last Modified: 2027-01-01
// Author: UltraAI Module

#include "UltraAIEmbeddings.h"
#include "UltraAISpeechToText.h"
#include "UltraAITextToSpeech.h"
#include "UltraAIImageGen.h"
#include "UltraAIVisionAnalyzer.h"
#include "UltraAITranslator.h"
#include "UltraAITextLLMTranslator.h"
#include "UltraAIVideoGen.h"
#include "UltraAIMusicGen.h"
#include "UltraAICodeAssist.h"
#include "UltraAIRouting.h"

#ifdef ULTRAAI_HAS_MOCK_ADAPTER
#include "UltraAIMockEmbeddings.h"
#include "UltraAIMockSpeechToText.h"
#include "UltraAIMockTextToSpeech.h"
#include "UltraAIMockImageGen.h"
#include "UltraAIMockVisionAnalyzer.h"
#ifdef ULTRAAI_HAS_ANTHROPIC_ADAPTER
#include "UltraAIAnthropicVisionAnalyzer.h"
#endif
#include "UltraAIMockTranslator.h"
#include "UltraAIMockVideoGen.h"
#include "UltraAIMockMusicGen.h"
#include "UltraAIMockCodeAssist.h"
#endif

#ifdef ULTRAAI_HAS_OPENAI_ADAPTER
#include "UltraAIOpenAI.h"
#endif
#ifdef ULTRAAI_HAS_LLAMACPP_ADAPTER
#include "UltraAILlamaEmbeddings.h"
#endif
#ifdef ULTRAAI_HAS_QWEN_ADAPTER
#include "UltraAIQwen.h"
#endif
#ifdef ULTRAAI_HAS_QWENCLOUD_ADAPTER
#include "UltraAIQwenCloud.h"
#endif
#ifdef ULTRAAI_HAS_LOCAL_ADAPTER
#include "UltraAILocal.h"
#endif
#ifdef ULTRAAI_HAS_ELEVENLABS_ADAPTER
#include "UltraAIElevenLabs.h"
#endif
#ifdef ULTRAAI_HAS_MINIMAX_ADAPTER
#include "UltraAIMiniMax.h"
#endif
#ifdef ULTRAAI_HAS_COMFYUI_ADAPTER
#include "UltraAIComfyUI.h"
#endif
#ifdef ULTRAAI_HAS_SDCPP_ADAPTER
#include "UltraAIStableDiffusionCpp.h"
#endif
#ifdef ULTRAAI_HAS_MOONSHINE_ADAPTER
#include "UltraAIMoonshine.h"
#endif
#ifdef ULTRAAI_HAS_MARIAN_ADAPTER
#include "UltraAIMarianTranslator.h"
#endif

#include <cmath>
#include <map>
#include <mutex>

namespace UltraAI {

namespace {

template<typename Interface, typename Config>
struct Registry {
    using FactoryFn =
        std::function<std::unique_ptr<Interface>(const Config&, Error*)>;
    std::mutex mu;
    std::map<std::string, FactoryFn> providers;
    std::function<void()> ensureBuiltins;
    const char* capabilityName = "";
};

template<typename Interface, typename Config>
std::unique_ptr<Interface> Create(Registry<Interface, Config>& r,
                                  const Config& cfg,
                                  Error* outError) {
    std::lock_guard<std::mutex> lock(r.mu);
    if (r.ensureBuiltins) r.ensureBuiltins();

    Error tmp;
    Error* err = outError ? outError : &tmp;

    if (!cfg.providerId.empty()) {
        auto it = r.providers.find(cfg.providerId);
        if (it == r.providers.end()) {
            err->code    = ErrorCode::ModelNotFound;
            err->message = "No provider registered for id '" +
                           cfg.providerId + "'";
            return nullptr;
        }
        auto inst = it->second(cfg, err);
        if (!inst && err->code == ErrorCode::Ok) {
            err->code    = ErrorCode::ProviderError;
            err->message = "Provider '" + cfg.providerId +
                           "' factory returned null";
        }
        return inst;
    }

    // Default route (UltraAIRouting.h): walk the preference order, falling
    // through providers that cannot construct in this build.
    std::vector<std::string> registered;
    registered.reserve(r.providers.size());
    for (const auto& kv : r.providers) registered.push_back(kv.first);
    for (const std::string& id :
         ResolveProviderOrder(r.capabilityName, registered)) {
        *err = {};
        auto inst = r.providers[id](cfg, err);
        if (inst) return inst;
    }
    if (err->code == ErrorCode::Ok) {
        err->code    = ErrorCode::ModelNotFound;
        err->message = registered.empty()
            ? "No provider registered"
            : std::string("No local provider for ") + r.capabilityName +
              "; name a provider, set a default, or allow cloud fallback";
    }
    return nullptr;
}

template<typename Interface, typename Config>
std::vector<std::string> List(Registry<Interface, Config>& r) {
    std::lock_guard<std::mutex> lock(r.mu);
    if (r.ensureBuiltins) r.ensureBuiltins();
    std::vector<std::string> ids;
    ids.reserve(r.providers.size());
    for (const auto& kv : r.providers) ids.push_back(kv.first);
    return ids;
}

template<typename Interface, typename Config>
bool Register(Registry<Interface, Config>& r,
              const std::string& providerId,
              std::function<std::unique_ptr<Interface>(const Config&, Error*)> fn) {
    std::lock_guard<std::mutex> lock(r.mu);
    r.providers[providerId] = std::move(fn);
    return true;
}

// ===== Per-capability singletons =====

Registry<IEmbeddings, EmbeddingsConfig>& EmbedsReg() {
    static Registry<IEmbeddings, EmbeddingsConfig> r;
    static std::once_flag init;
    std::call_once(init, [&]() {
        r.capabilityName = "embeddings";
        r.ensureBuiltins = [&]() {
#ifdef ULTRAAI_HAS_MOCK_ADAPTER
            if (!r.providers.count("mock")) {
                r.providers["mock"] = [](const EmbeddingsConfig&, Error*) {
                    return CreateMockEmbeddings();
                };
            }
#endif
#ifdef ULTRAAI_HAS_OPENAI_ADAPTER
            if (!r.providers.count("openai")) {
                r.providers["openai"] = [](const EmbeddingsConfig& cfg,
                                           Error* err) {
                    return CreateOpenAIEmbeddings(cfg, err);
                };
            }
#endif
#ifdef ULTRAAI_HAS_LLAMACPP_ADAPTER
            if (!r.providers.count("llama-cpp")) {
                r.providers["llama-cpp"] = [](const EmbeddingsConfig& cfg,
                                              Error* err) {
                    return CreateLlamaEmbeddings(cfg, err);
                };
            }
#endif
#ifdef ULTRAAI_HAS_QWEN_ADAPTER
            if (!r.providers.count("qwen")) {
                r.providers["qwen"] = [](const EmbeddingsConfig& cfg,
                                         Error* err) {
                    return CreateQwenEmbeddings(cfg, err);
                };
            }
#endif
#ifdef ULTRAAI_HAS_QWENCLOUD_ADAPTER
            if (!r.providers.count("qwen-cloud")) {
                r.providers["qwen-cloud"] = [](const EmbeddingsConfig& cfg, Error* err) {
                    return CreateQwenCloudEmbeddings(cfg, err);
                };
            }
#endif
#ifdef ULTRAAI_HAS_LOCAL_ADAPTER
            if (!r.providers.count("local")) {
                r.providers["local"] = [](const EmbeddingsConfig& cfg,
                                          Error* err) {
                    return CreateLocalEmbeddings(cfg, err);
                };
            }
#endif
        };
    });
    return r;
}

Registry<ISpeechToText, SpeechToTextConfig>& SttReg() {
    static Registry<ISpeechToText, SpeechToTextConfig> r;
    static std::once_flag init;
    std::call_once(init, [&]() {
        r.capabilityName = "speechtotext";
        r.ensureBuiltins = [&]() {
#ifdef ULTRAAI_HAS_MOCK_ADAPTER
            if (!r.providers.count("mock")) {
                r.providers["mock"] = [](const SpeechToTextConfig&, Error*) {
                    return CreateMockSpeechToText();
                };
            }
#endif
#ifdef ULTRAAI_HAS_OPENAI_ADAPTER
            // The audio API (a cloud provider: used when chosen; a custom
            // baseUrl points it at a self-hosted whisper server).
            if (!r.providers.count("openai")) {
                r.providers["openai"] = [](const SpeechToTextConfig& cfg, Error* err) {
                    return CreateOpenAISpeechToText(cfg, err);
                };
            }
#endif
#ifdef ULTRAAI_HAS_QWENCLOUD_ADAPTER
            if (!r.providers.count("qwen-cloud")) {
                r.providers["qwen-cloud"] = [](const SpeechToTextConfig& cfg, Error* err) {
                    return CreateQwenCloudSpeechToText(cfg, err);
                };
            }
#endif
#ifdef ULTRAAI_HAS_LOCAL_ADAPTER
            // whisper.cpp's server, downloaded and started by the local
            // runtime: first on the local-first route.
            if (!r.providers.count("local")) {
                r.providers["local"] = [](const SpeechToTextConfig& cfg, Error* err) {
                    return CreateLocalSpeechToText(cfg, err);
                };
            }
#endif
        };
    });
    return r;
}

Registry<ITextToSpeech, TextToSpeechConfig>& TtsReg() {
    static Registry<ITextToSpeech, TextToSpeechConfig> r;
    static std::once_flag init;
    std::call_once(init, [&]() {
        r.capabilityName = "texttospeech";
        r.ensureBuiltins = [&]() {
#ifdef ULTRAAI_HAS_MOCK_ADAPTER
            if (!r.providers.count("mock")) {
                r.providers["mock"] = [](const TextToSpeechConfig&, Error*) {
                    return CreateMockTextToSpeech();
                };
            }
#endif
#ifdef ULTRAAI_HAS_MINIMAX_ADAPTER
            if (!r.providers.count("minimax")) {
                r.providers["minimax"] = [](const TextToSpeechConfig& cfg,
                                            Error* err) {
                    return CreateMiniMaxTextToSpeech(cfg, err);
                };
            }
#endif
#ifdef ULTRAAI_HAS_ELEVENLABS_ADAPTER
            if (!r.providers.count("elevenlabs")) {
                r.providers["elevenlabs"] = [](const TextToSpeechConfig& cfg,
                                               Error* err) {
                    return CreateElevenLabsTextToSpeech(cfg, err);
                };
            }
#endif
#ifdef ULTRAAI_HAS_QWENCLOUD_ADAPTER
            if (!r.providers.count("qwen-cloud")) {
                r.providers["qwen-cloud"] = [](const TextToSpeechConfig& cfg, Error* err) {
                    return CreateQwenCloudTextToSpeech(cfg, err);
                };
            }
#endif
#ifdef ULTRAAI_HAS_MOONSHINE_ADAPTER
            if (!r.providers.count("moonshine")) {
                r.providers["moonshine"] = [](const TextToSpeechConfig& cfg,
                                              Error* err) {
                    return CreateMoonshineTextToSpeech(cfg, err);
                };
            }
#endif
        };
    });
    return r;
}

Registry<IImageGen, ImageGenConfig>& ImgReg() {
    static Registry<IImageGen, ImageGenConfig> r;
    static std::once_flag init;
    std::call_once(init, [&]() {
        r.capabilityName = "imagegen";
        r.ensureBuiltins = [&]() {
#ifdef ULTRAAI_HAS_MOCK_ADAPTER
            if (!r.providers.count("mock")) {
                r.providers["mock"] = [](const ImageGenConfig&, Error*) {
                    return CreateMockImageGen();
                };
            }
#endif
#ifdef ULTRAAI_HAS_LOCAL_ADAPTER
#ifdef ULTRAAI_HAS_SDCPP_ADAPTER
            if (!r.providers.count("local")) {
                r.providers["local"] = [](const ImageGenConfig& cfg,
                                          Error* err) {
                    return CreateLocalImageGen(cfg, err);
                };
            }
#endif
#endif
#ifdef ULTRAAI_HAS_SDCPP_ADAPTER
            if (!r.providers.count("stable-diffusion-cpp")) {
                r.providers["stable-diffusion-cpp"] = [](const ImageGenConfig& cfg,
                                                         Error* err) {
                    return CreateStableDiffusionCppImageGen(cfg, err);
                };
            }
#endif
#ifdef ULTRAAI_HAS_COMFYUI_ADAPTER
            if (!r.providers.count("comfyui")) {
                r.providers["comfyui"] = [](const ImageGenConfig& cfg,
                                            Error* err) {
                    return CreateComfyUIImageGen(cfg, err);
                };
            }
#endif
#ifdef ULTRAAI_HAS_MINIMAX_ADAPTER
            if (!r.providers.count("minimax")) {
                r.providers["minimax"] = [](const ImageGenConfig& cfg,
                                            Error* err) {
                    return CreateMiniMaxImageGen(cfg, err);
                };
            }
#endif
#ifdef ULTRAAI_HAS_QWENCLOUD_ADAPTER
            if (!r.providers.count("qwen-cloud")) {
                r.providers["qwen-cloud"] = [](const ImageGenConfig& cfg, Error* err) {
                    return CreateQwenCloudImageGen(cfg, err);
                };
            }
#endif
        };
    });
    return r;
}

Registry<IVisionAnalyzer, VisionAnalyzerConfig>& VisReg() {
    static Registry<IVisionAnalyzer, VisionAnalyzerConfig> r;
    static std::once_flag init;
    std::call_once(init, [&]() {
        r.capabilityName = "visionanalyzer";
        r.ensureBuiltins = [&]() {
#ifdef ULTRAAI_HAS_MOCK_ADAPTER
            if (!r.providers.count("mock")) {
                r.providers["mock"] = [](const VisionAnalyzerConfig&, Error*) {
                    return CreateMockVisionAnalyzer();
                };
            }
#endif
#ifdef ULTRAAI_HAS_ANTHROPIC_ADAPTER
            // OCR through Claude (a cloud provider: used when chosen).
            if (!r.providers.count("anthropic")) {
                r.providers["anthropic"] = [](const VisionAnalyzerConfig& cfg, Error* err) {
                    return CreateAnthropicVisionAnalyzer(cfg, err);
                };
            }
#endif
        };
    });
    return r;
}

Registry<ITranslator, TranslatorConfig>& TrReg() {
    static Registry<ITranslator, TranslatorConfig> r;
    static std::once_flag init;
    std::call_once(init, [&]() {
        r.capabilityName = "translator";
        r.ensureBuiltins = [&]() {
#ifdef ULTRAAI_HAS_MOCK_ADAPTER
            if (!r.providers.count("mock")) {
                r.providers["mock"] = [](const TranslatorConfig&, Error*) {
                    return CreateMockTranslator();
                };
            }
#endif
#ifdef ULTRAAI_HAS_MARIAN_ADAPTER
            // Asked for by its id only: Routing.cpp does not pick it, as it
            // answers for no language whose model was not fetched.
            if (!r.providers.count("marian")) {
                r.providers["marian"] = [](const TranslatorConfig& cfg, Error* err) {
                    return CreateMarianTranslator(cfg, err);
                };
            }
#endif
            // Every text-LLM provider translates through the text-LLM
            // translator (UltraAITextLLMTranslator.h), under its own id, so
            // "anthropic", "qwen" or "llama-cpp" name a translator as they
            // name a chat model. Re-scanned on every call so a provider
            // registered at runtime appears too; the mock keeps its own
            // translator, and an id registered explicitly is never replaced.
            for (const std::string& id : ListTextLLMProviders()) {
                if (id == "mock" || r.providers.count(id)) continue;
                r.providers[id] = [](const TranslatorConfig& cfg, Error* err) {
                    return CreateTextLLMTranslator(cfg, err);
                };
            }
        };
    });
    return r;
}

Registry<IVideoGen, VideoGenConfig>& VidReg() {
    static Registry<IVideoGen, VideoGenConfig> r;
    static std::once_flag init;
    std::call_once(init, [&]() {
        r.capabilityName = "videogen";
        r.ensureBuiltins = [&]() {
#ifdef ULTRAAI_HAS_MOCK_ADAPTER
            if (!r.providers.count("mock")) {
                r.providers["mock"] = [](const VideoGenConfig&, Error*) {
                    return CreateMockVideoGen();
                };
            }
#endif
#ifdef ULTRAAI_HAS_COMFYUI_ADAPTER
            if (!r.providers.count("comfyui")) {
                r.providers["comfyui"] = [](const VideoGenConfig& cfg,
                                            Error* err) {
                    return CreateComfyUIVideoGen(cfg, err);
                };
            }
#endif
#ifdef ULTRAAI_HAS_MINIMAX_ADAPTER
            if (!r.providers.count("minimax")) {
                r.providers["minimax"] = [](const VideoGenConfig& cfg,
                                            Error* err) {
                    return CreateMiniMaxVideoGen(cfg, err);
                };
            }
#endif
        };
    });
    return r;
}

Registry<IMusicGen, MusicGenConfig>& MusReg() {
    static Registry<IMusicGen, MusicGenConfig> r;
    static std::once_flag init;
    std::call_once(init, [&]() {
        r.capabilityName = "musicgen";
        r.ensureBuiltins = [&]() {
#ifdef ULTRAAI_HAS_MOCK_ADAPTER
            if (!r.providers.count("mock")) {
                r.providers["mock"] = [](const MusicGenConfig&, Error*) {
                    return CreateMockMusicGen();
                };
            }
#endif
        };
    });
    return r;
}

Registry<ICodeAssist, CodeAssistConfig>& CodeReg() {
    static Registry<ICodeAssist, CodeAssistConfig> r;
    static std::once_flag init;
    std::call_once(init, [&]() {
        r.capabilityName = "codeassist";
        r.ensureBuiltins = [&]() {
#ifdef ULTRAAI_HAS_MOCK_ADAPTER
            if (!r.providers.count("mock")) {
                r.providers["mock"] = [](const CodeAssistConfig&, Error*) {
                    return CreateMockCodeAssist();
                };
            }
#endif
        };
    });
    return r;
}

} // namespace

// =====================================================================
// Public factory functions
// =====================================================================

std::unique_ptr<IEmbeddings> CreateEmbeddings(const EmbeddingsConfig& cfg, Error* err) {
    return Create(EmbedsReg(), cfg, err);
}
std::vector<std::string> ListEmbeddingsProviders() { return List(EmbedsReg()); }
bool RegisterEmbeddingsProvider(
    const std::string& id,
    std::function<std::unique_ptr<IEmbeddings>(const EmbeddingsConfig&, Error*)> fn) {
    return Register(EmbedsReg(), id, std::move(fn));
}

std::unique_ptr<ISpeechToText> CreateSpeechToText(const SpeechToTextConfig& cfg, Error* err) {
    return Create(SttReg(), cfg, err);
}
std::vector<std::string> ListSpeechToTextProviders() { return List(SttReg()); }
bool RegisterSpeechToTextProvider(
    const std::string& id,
    std::function<std::unique_ptr<ISpeechToText>(const SpeechToTextConfig&, Error*)> fn) {
    return Register(SttReg(), id, std::move(fn));
}

std::unique_ptr<ITextToSpeech> CreateTextToSpeech(const TextToSpeechConfig& cfg, Error* err) {
    return Create(TtsReg(), cfg, err);
}
std::vector<std::string> ListTextToSpeechProviders() { return List(TtsReg()); }
bool RegisterTextToSpeechProvider(
    const std::string& id,
    std::function<std::unique_ptr<ITextToSpeech>(const TextToSpeechConfig&, Error*)> fn) {
    return Register(TtsReg(), id, std::move(fn));
}

std::unique_ptr<IImageGen> CreateImageGen(const ImageGenConfig& cfg, Error* err) {
    return Create(ImgReg(), cfg, err);
}
std::vector<std::string> ListImageGenProviders() { return List(ImgReg()); }
bool RegisterImageGenProvider(
    const std::string& id,
    std::function<std::unique_ptr<IImageGen>(const ImageGenConfig&, Error*)> fn) {
    return Register(ImgReg(), id, std::move(fn));
}

std::unique_ptr<IVisionAnalyzer> CreateVisionAnalyzer(
    const VisionAnalyzerConfig& cfg, Error* err) {
    return Create(VisReg(), cfg, err);
}
std::vector<std::string> ListVisionAnalyzerProviders() { return List(VisReg()); }
bool RegisterVisionAnalyzerProvider(
    const std::string& id,
    std::function<std::unique_ptr<IVisionAnalyzer>(const VisionAnalyzerConfig&, Error*)> fn) {
    return Register(VisReg(), id, std::move(fn));
}

std::unique_ptr<ITranslator> CreateTranslator(const TranslatorConfig& cfg, Error* err) {
    return Create(TrReg(), cfg, err);
}
std::vector<std::string> ListTranslatorProviders() { return List(TrReg()); }
bool RegisterTranslatorProvider(
    const std::string& id,
    std::function<std::unique_ptr<ITranslator>(const TranslatorConfig&, Error*)> fn) {
    return Register(TrReg(), id, std::move(fn));
}

std::unique_ptr<IVideoGen> CreateVideoGen(const VideoGenConfig& cfg, Error* err) {
    return Create(VidReg(), cfg, err);
}
std::vector<std::string> ListVideoGenProviders() { return List(VidReg()); }
bool RegisterVideoGenProvider(
    const std::string& id,
    std::function<std::unique_ptr<IVideoGen>(const VideoGenConfig&, Error*)> fn) {
    return Register(VidReg(), id, std::move(fn));
}

std::unique_ptr<IMusicGen> CreateMusicGen(const MusicGenConfig& cfg, Error* err) {
    return Create(MusReg(), cfg, err);
}
std::vector<std::string> ListMusicGenProviders() { return List(MusReg()); }
bool RegisterMusicGenProvider(
    const std::string& id,
    std::function<std::unique_ptr<IMusicGen>(const MusicGenConfig&, Error*)> fn) {
    return Register(MusReg(), id, std::move(fn));
}

std::unique_ptr<ICodeAssist> CreateCodeAssist(const CodeAssistConfig& cfg, Error* err) {
    return Create(CodeReg(), cfg, err);
}
std::vector<std::string> ListCodeAssistProviders() { return List(CodeReg()); }
bool RegisterCodeAssistProvider(
    const std::string& id,
    std::function<std::unique_ptr<ICodeAssist>(const CodeAssistConfig&, Error*)> fn) {
    return Register(CodeReg(), id, std::move(fn));
}

// =====================================================================
// IEmbeddings::CosineSimilarity (declared in UltraAIEmbeddings.h)
// =====================================================================

double IEmbeddings::CosineSimilarity(const EmbeddingVector& a,
                                     const EmbeddingVector& b) {
    if (a.values.size() != b.values.size() || a.values.empty()) return 0.0;
    double dot = 0.0, na = 0.0, nb = 0.0;
    for (size_t i = 0; i < a.values.size(); ++i) {
        dot += static_cast<double>(a.values[i]) * b.values[i];
        na  += static_cast<double>(a.values[i]) * a.values[i];
        nb  += static_cast<double>(b.values[i]) * b.values[i];
    }
    if (na == 0.0 || nb == 0.0) return 0.0;
    return dot / (std::sqrt(na) * std::sqrt(nb));
}

} // namespace UltraAI
