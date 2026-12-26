// UltraAI/adapters/marian/src/MarianModels.h
// One file of a model fetched and put in its place, apart from the list of
// the real ones so that the tests can try it on a small one.
// Version: 0.2.0 - MirrorList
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

// Where to fetch from, for all the files of one language.
struct MirrorList {
    std::vector<std::string> addresses;
    MarianFetchFn fetch;
    int patienceMs = 60000;             // what is left of the time to wait
    std::function<void(int ms)> sleep;  // empty: this thread's
    size_t first = 0;                   // the one that gave the last file is asked first
};

// Fetches `entry` into <root>/downloads, going on from what is there, checks
// it and moves it to <root>/<direction>/<name>. Asks each address in turn; when
// none gives the file and one asks to come back later, waits and asks again.
Error InstallModelFile(const std::string& root, const ModelFileEntry& entry, MirrorList& mirrors,
                       const std::function<bool(uint64_t bytesNow)>& onProgress);

} // namespace UltraAI::Marian
