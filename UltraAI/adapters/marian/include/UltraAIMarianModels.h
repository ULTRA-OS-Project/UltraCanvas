// UltraAI/adapters/marian/include/UltraAIMarianModels.h
// The offline translator's languages on this computer: which there are, how
// large each is, fetching one and deleting it. A language is two models, to
// and from English; English itself needs none.
//
// Nothing is fetched on its own. An application calls InstallMarianLanguage
// when its user asked for that language, and says before that how large it is
// and where it comes from. See Docs/Modules/UltraAI/OfflineTranslation.md,
// "Only on request".
// Version: 0.3.0 - MarianLanguageOf
// Version: 0.2.0 - several addresses, tried in order; waits when a server asks to come back later
// Version: 0.1.0
// Last Modified: 2026-12-31
// Author: UltraAI Module
#pragma once

#include "UltraAICommon.h"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace UltraAI {

// The languages there are models for, English with them: "de", "en", "es", ...
std::vector<std::string> MarianLanguages();

// A language tag the way the models are named: "de" for "de-AT" and "DE". The
// two ways of writing Chinese have models of their own: "zh-Hans" for "zh",
// "zh-CN" and "zh-SG", "zh-Hant" for "zh-TW", "zh-HK" and "zh-Hant-MO".
std::string MarianLanguageOf(const std::string& tag);

// The folder the applications of this user share (UTF-8), under the
// machine-local data folder: <root>/UltraAI/translation. The environment
// variable ULTRAAI_MARIAN_MODELS names another.
std::string MarianModelFolder();

// Whether both models of a language are in `modelRoot`. True for English.
bool HasMarianLanguage(const std::string& modelRoot, const std::string& language);

// What a language takes, in bytes; 0 for English and for one without models.
uint64_t MarianLanguageBytes(const std::string& language);

// Fetches `url` into a file. `resume`: go on from what the file already
// holds. `onProgress` is told how much of the file has arrived, what it held
// before included, and ends the transfer by returning false (ErrorCode::
// Cancelled). An answer that is no file is ErrorCode::ProviderError; a server
// that asks to come back later is ErrorCode::RateLimited, with the seconds it
// names, if any, in Error::providerCode.
using MarianFetchFn = std::function<Error(const std::string& url, const std::string& destPathUtf8, bool resume,
                                          const std::function<bool(uint64_t bytesNow)>& onProgress)>;

struct MarianInstallOptions {
    // Where the files are: each address holds all of them, and the next one is
    // asked when one does not give a file. Empty: the environment variable
    // ULTRAAI_MARIAN_MODEL_URL (several separated by semicolons), else the
    // addresses the module names.
    std::vector<std::string> mirrors;
    MarianFetchFn fetch;        // empty: UltraNet
    // How long to wait in all when no address gives a file and one of them asks
    // to come back later. `onProgress` is still called meanwhile, so it can be
    // cancelled.
    int patienceSeconds = 60;
};

// Whether this build can fetch models at all (UltraNet and UltraCrypt in it).
bool CanInstallMarianLanguages();

// The hosts the files come from, in the order they are asked, to tell the user:
// "models.example, huggingface.co".
std::string MarianDownloadHost(const MarianInstallOptions& options = {});

// Fetches what is missing of a language and checks every file against its
// SHA-256 before it counts as there. Blocks: call it off the UI thread.
// `onProgress` returns false to stop; what has arrived is kept, and the next
// call goes on from there. RemoveMarianLanguage deletes that too. When it could
// not be fetched, Error::providerCode is the host the error is from.
Error InstallMarianLanguage(const std::string& modelRoot, const std::string& language,
                            const std::function<bool(uint64_t bytesDone, uint64_t bytesTotal)>& onProgress = nullptr,
                            const MarianInstallOptions& options = {});

// Deletes a language's models, and what was fetched of one that is not whole.
// False when a file could not be deleted. A translator reads its files into
// memory and keeps none open; one made before then answers ModelNotFound.
bool RemoveMarianLanguage(const std::string& modelRoot, const std::string& language);

} // namespace UltraAI
