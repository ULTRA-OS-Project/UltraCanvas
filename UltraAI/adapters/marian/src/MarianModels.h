// UltraAI/adapters/marian/src/MarianModels.h
// One file of a model fetched and put in its place, apart from the list of
// the real ones so that the tests can try it on a small one.
// Version: 0.1.0
// Last Modified: 2026-12-26
// Author: UltraAI Module
#pragma once

#include "UltraAIMarianModels.h"

namespace UltraAI::Marian {

struct ModelFileEntry {
    const char* direction;      // "de-en": the folder it goes into
    const char* name;           // the file here
    const char* remote;         // the file on the mirror
    uint64_t bytes;
    const char* sha256;         // in small letters
};

// Fetches `entry` into <root>/downloads, going on from what is there, checks
// it and moves it to <root>/<direction>/<name>.
Error InstallModelFile(const std::string& root, const ModelFileEntry& entry, const std::string& baseUrl,
                       const MarianFetchFn& fetch, const std::function<bool(uint64_t bytesNow)>& onProgress);

} // namespace UltraAI::Marian
