// UltraAI/adapters/marian/src/MarianModels.cpp
// Version: 0.2.0 - several addresses, tried in order, a release of UltraCanvas first; waits when a server asks to come back later
// Version: 0.1.0
// Last Modified: 2026-12-26
// Author: UltraAI Module

#include "MarianModels.h"

#include "../../../../UltraCanvas/include/UltraCanvasDataFolder.h"
#include "../../../../UltraCanvas/include/UltraCanvasPathUtf8.h"

#ifdef ULTRAAI_MARIAN_HAS_DOWNLOAD
#include "UltraCrypt/UltraCryptCore.h"
#include "UltraNet/UltraNetHttp.h"
#endif

#include <algorithm>
#include <cctype>
#include <chrono>
#include <filesystem>
#include <iterator>
#include <sstream>
#include <thread>
#include <utility>

namespace UltraAI {

namespace fs = std::filesystem;
using Marian::ModelFileEntry;

namespace {

constexpr const char* kBridgeLanguage = "en";

// The one list of the models: scripts/fetch_translation_models.py reads it
// from here. The hashes are those of the files Mozilla publishes.
constexpr ModelFileEntry kModelFiles[] = {
    {"de-en", "model.bin",
     "f44b1b1b-9df6-4ece-971e-0e5ce96fae54.bin",
     31561787, "3e6f7c2c2425d10824797270b382bee718ff34af2cab9308841c82ca46dc6f20"},
    {"de-en", "vocab.spm",
     "8ad4d93e-21e6-4862-81d5-c1c3a7d0767b.spm",
     810073, "69f730becafa48e3bb2c244eab66456877c08959a02f2bd5519b5a3088b62f9c"},
    {"en-de", "model.bin",
     "23db71e7-b6d9-45eb-a47d-0290d7d8ef63.bin",
     31561787, "8df29d9494d19f47fd5d97c6a73474c6f657e9f81c1a607c431d02befdf3810f"},
    {"en-de", "vocab.spm",
     "261225ea-5a52-455b-981c-7d09c6e6da3c.spm",
     810073, "69f730becafa48e3bb2c244eab66456877c08959a02f2bd5519b5a3088b62f9c"},
    {"en-es", "model.bin",
     "a4ba0e94-16de-4058-9a44-5bbbbb3c8640.bin",
     31561787, "3b1c399511c01c84c36fae5c0524df44096288efdc8236e182b5c97d7ad2244c"},
    {"en-es", "vocab.spm",
     "170634fd-511a-4a28-b723-0a1025c67feb.spm",
     816054, "5ae254fa9b15aa182e70fd2a6186b1333c63a29a48043a9224c6aa4fcac058ad"},
    {"en-fr", "model.bin",
     "e0d7f3ee-163a-4b0a-8e44-8b208b39477d.bin",
     31561787, "6322e296d4fecfe395a8d5723da4ec37ecbe6d7613bb1dfcf4b28e2a47498b68"},
    {"en-fr", "vocab.spm",
     "c7c1bcf3-71f6-425a-a6ed-403bd9a0a759.spm",
     814404, "783abf3abe075afdf8d85d233994bef2c3a064e935ab1bed946820aff6ac002a"},
    {"en-pt", "model.bin",
     "357d1004-e004-4f93-bbb5-b6b90641e9b4.bin",
     31561787, "07892fd2544ee79dcb643615d8f2debb9793fae16842e87c328e27a3dd26a770"},
    {"en-pt", "vocab.spm",
     "e5688e52-a5c1-458b-9dbb-459fdcec0b7d.spm",
     816726, "d9f46182823d5bbc84201252b2dfcac28f63e561f0ec827ed858f241864c9def"},
    {"en-ru", "model.bin",
     "a6257317-71eb-4ca0-83ce-279c77f7b613.bin",
     42992955, "0ef9a209c5edc46692750e7505b3695655b1c7c3ec73058b641201ef18c481ce"},
    {"en-ru", "vocab.spm",
     "fcd0f93e-defa-4990-9592-370fb368e81d.spm",
     904455, "56ee63e14e8cb926c394242adc3ed7cc602644c3d33058cff2ce2959d52a6258"},
    {"es-en", "model.bin",
     "d7256ea9-7731-4f15-866c-62998eef93b9.bin",
     31561787, "4aed7734152ae0045d1a69ae49c86cfda18f53c61f90e95e1d1de1c7c7c3b033"},
    {"es-en", "vocab.spm",
     "8695cc3d-7897-4c29-808b-bc983a93d1cd.spm",
     816054, "5ae254fa9b15aa182e70fd2a6186b1333c63a29a48043a9224c6aa4fcac058ad"},
    {"fr-en", "model.bin",
     "8ef78b1c-df6c-49fc-8cae-cf8c0c2a6630.bin",
     31561787, "15f997bc0d13808b0b0fbd0786e684a3c8a52adcd8071844b76123fdacbf2b90"},
    {"fr-en", "vocab.spm",
     "11ecb9da-60dd-4b39-aa12-27883099294b.spm",
     814404, "783abf3abe075afdf8d85d233994bef2c3a064e935ab1bed946820aff6ac002a"},
    {"pt-en", "model.bin",
     "6a2cb71f-cf08-431a-a4a2-22e450750408.bin",
     31561787, "7b854f1ec5a485dd33efd7c1bc01dd7d5a57f566957c5e47722af333f0ce9157"},
    {"pt-en", "vocab.spm",
     "9f79e7dc-18ca-4ee7-ad79-2935e46b7d9a.spm",
     816726, "d9f46182823d5bbc84201252b2dfcac28f63e561f0ec827ed858f241864c9def"},
    {"ru-en", "model.bin",
     "20260901210056--9781ee2a-d15e-4fe8-893d-687193373fff--37b65106-c6cd-4ed2-a28e-3acd72725429.bin",
     31561787, "aa0efa194b3dbd2da129ba0b8db8ef139126cb0914e57072f62061294746f1e2"},
    {"ru-en", "vocab.spm",
     "20260901210058--222363ca-4a98-48a9-9162-65acdffc2572--ba370dc8-709d-42cd-b68c-83b912bd3e38.spm",
     952371, "de8af5f87e231ee4016cec4bb482e6b584cb1ca34dcb624fc7b8398f25bb35df"},
};

// Where the files are, asked in this order: each address followed by "/" and
// the third column above. scripts/fetch_translation_models.py reads this list
// too, and its --copy makes the folder for a further address. Mozilla's own
// host is there for Firefox, not for other programs.
constexpr const char* kMirrors[] = {
    // Our own copy. .github/workflows/translation-models.yml makes the release
    // named here from the list above when `main` has none of that name. It is
    // never changed: with other files above, name the next one here (-r2 ...).
    "https://github.com/ULTRA-OS-Project/UltraCanvas/releases/download/translation-models-r1",
    // Somebody else's byte-identical copy, pinned to one revision.
    "https://huggingface.co/seungduk/bergamot-translation-models/resolve/"
    "04f683efab044e5679099c73099dbef92e778dde/main-workspace/translations-models",
};

constexpr int kSleepStepMs = 100;
constexpr int kFirstWaitMs = 3000;      // when the server does not say how long

Error MakeError(ErrorCode code, std::string message) {
    Error e;
    e.code = code;
    e.message = std::move(message);
    return e;
}

fs::path FileOf(const std::string& root, const ModelFileEntry& entry) {
    return UltraCanvas::PathFromUtf8(root) / entry.direction / UltraCanvas::PathFromUtf8(entry.name);
}

// What has arrived of a file, kept so that the next try goes on from there.
fs::path PartOf(const std::string& root, const ModelFileEntry& entry) {
    const std::string name = std::string(entry.sha256).substr(0, 32) + ".part";
    return UltraCanvas::PathFromUtf8(root) / "downloads" / UltraCanvas::PathFromUtf8(name);
}

// The files of a language: both its directions, to and from English.
std::vector<const ModelFileEntry*> FilesOf(const std::string& language) {
    std::vector<const ModelFileEntry*> files;
    for (const ModelFileEntry& entry : kModelFiles) {
        const std::string direction = entry.direction;
        if (direction == language + "-" + kBridgeLanguage || direction == std::string(kBridgeLanguage) + "-" + language)
            files.push_back(&entry);
    }
    return files;
}

bool IsThere(const std::string& root, const ModelFileEntry& entry) {
    std::error_code ec;
    return fs::is_regular_file(FileOf(root, entry), ec);
}

std::vector<std::string> Mirrors(const MarianInstallOptions& options) {
    std::vector<std::string> addresses = options.mirrors;
    if (addresses.empty()) {
        std::istringstream named(UltraCanvas::GetEnvUtf8("ULTRAAI_MARIAN_MODEL_URL"));
        for (std::string address; std::getline(named, address, ';');)
            if (!address.empty()) addresses.push_back(address);
    }
    if (addresses.empty()) addresses.assign(std::begin(kMirrors), std::end(kMirrors));
    for (std::string& address : addresses)
        while (!address.empty() && address.back() == '/') address.pop_back();
    return addresses;
}

// "huggingface.co" of an address.
std::string HostOf(std::string address) {
    const size_t scheme = address.find("://");
    if (scheme != std::string::npos) address.erase(0, scheme + 3);
    return address.substr(0, address.find('/'));
}

#ifdef ULTRAAI_MARIAN_HAS_DOWNLOAD
Error DefaultFetch(const std::string& url, const std::string& destPathUtf8, bool resume,
                    const std::function<bool(uint64_t)>& onProgress) {
    // Streamed to the file, with a limit on standing still and none on the
    // whole. The transfer ends when the check says so, on this thread.
    uint64_t arrived = 0;
    UltraNetHttpRequest request;
    request.url = url;
    request.options.outputFilePath = destPathUtf8;
    request.options.resumeOutputFile = resume;
    request.options.httpsOnlyRedirects = url.rfind("https://", 0) == 0;
    request.onDownloadProgress = [&arrived](int64_t now, int64_t) {
        arrived = static_cast<uint64_t>(std::max<int64_t>(now, 0));
    };
    bool stopped = false;
    UltraNet_SetThreadAbortCheck([&]() {
        if (!stopped && onProgress && !onProgress(arrived)) stopped = true;
        return stopped;
    });
    UltraNetResponse response;
    const UltraNetResult result = UltraNet_HttpRequest(request, response);
    UltraNet_SetThreadAbortCheck(nullptr);
    if (stopped) return MakeError(ErrorCode::Cancelled, "cancelled");
    if (response.statusCode == 429 || response.statusCode == 503) {
        Error error = MakeError(ErrorCode::RateLimited, "HTTP " + std::to_string(response.statusCode));
        error.providerCode = response.headers.Get("Retry-After");
        return error;
    }
    if (response.statusCode >= 400)
        return MakeError(ErrorCode::ProviderError, "HTTP " + std::to_string(response.statusCode));
    if (!result.success) return MakeError(ErrorCode::NetworkError, result.message);
    return {};
}

bool Sha256Of(const fs::path& path, std::string& hex) {
    std::vector<uint8_t> digest;
    if (!UltraCrypt_HashFile(UltraCryptHashAlgorithm::SHA256, UltraCanvas::PathToUtf8(path), digest).success)
        return false;
    hex = UltraCrypt_ToHex(digest);
    std::transform(hex.begin(), hex.end(), hex.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return true;
}
#else
Error DefaultFetch(const std::string&, const std::string&, bool, const std::function<bool(uint64_t)>&) { return {}; }
#endif

} // namespace

#ifdef ULTRAAI_MARIAN_HAS_DOWNLOAD
namespace {

// The wait a server asked for, in milliseconds; -1 when it named none. (It can
// also name a date, which no server of files does.)
int AskedWaitMs(const Error& error) {
    const std::string& seconds = error.providerCode;
    if (seconds.empty() || seconds.size() > 6 ||
        !std::all_of(seconds.begin(), seconds.end(), [](unsigned char c) { return std::isdigit(c) != 0; }))
        return -1;
    return std::stoi(seconds) * 1000;
}

// One file from one address into `part`, checked. What was there before is kept
// when the address gives no file, unless it was no beginning of this one.
Error FetchFrom(const std::string& address, const ModelFileEntry& entry, const fs::path& part,
                const MarianFetchFn& fetch, const std::function<bool(uint64_t)>& onProgress) {
    std::error_code ec;
    for (;;) {
        uintmax_t before = fs::is_regular_file(part, ec) ? fs::file_size(part, ec) : 0;
        // As long as the whole file, there is nothing left to ask for.
        if (before < entry.bytes) {
            const Error error = fetch(address + "/" + entry.remote, UltraCanvas::PathToUtf8(part), before > 0, onProgress);
            if (!error.IsOk()) {
                // The words of a refusal (404, 429) are no part of the file.
                if (error.code == ErrorCode::ProviderError || error.code == ErrorCode::RateLimited) {
                    if (before > 0) fs::resize_file(part, before, ec);
                    else fs::remove(part, ec);
                }
                return error;
            }
        }
        std::string sha256;
        if (!Sha256Of(part, sha256)) return MakeError(ErrorCode::ProviderError, "the download cannot be checked");
        if (sha256 == entry.sha256) return {};
        fs::remove(part, ec);
        // Gone on from what was left of an earlier try: once more, whole.
        if (before == 0)
            return MakeError(ErrorCode::ProviderError, "the file downloaded is not the one expected; it was deleted");
    }
}

// Which of two failures tells more: one that passes before one that stays.
int Weight(const Error& error) {
    return error.code == ErrorCode::RateLimited ? 2 : error.code == ErrorCode::ProviderError ? 0 : 1;
}

} // namespace

Error Marian::InstallModelFile(const std::string& root, const ModelFileEntry& entry, MirrorList& mirrors,
                               const std::function<bool(uint64_t)>& onProgress) {
    const fs::path part = PartOf(root, entry);
    const fs::path target = FileOf(root, entry);
    std::error_code ec;
    fs::create_directories(part.parent_path(), ec);
    if (!ec) fs::create_directories(target.parent_path(), ec);
    if (ec) return MakeError(ErrorCode::ProviderError, ec.message());

    for (int waitMs = kFirstWaitMs;; waitMs *= 2) {
        Error worst;
        int askedMs = -1;
        const size_t count = mirrors.addresses.size(), first = mirrors.first;
        size_t tried = 0;
        for (; tried < count; ++tried) {
            const size_t which = (first + tried) % count;
            Error error = FetchFrom(mirrors.addresses[which], entry, part, mirrors.fetch, onProgress);
            if (error.IsOk()) { mirrors.first = which; break; }
            if (error.code == ErrorCode::Cancelled) return error;
            // The server that is ready first is the one to wait for.
            if (error.code == ErrorCode::RateLimited) {
                const int asked = AskedWaitMs(error);
                if (asked >= 0) askedMs = askedMs < 0 ? asked : std::min(askedMs, asked);
            }
            error.providerCode = HostOf(mirrors.addresses[which]);
            if (worst.IsOk() || Weight(error) > Weight(worst)) worst = std::move(error);
        }
        if (tried < count) break;
        if (count == 0) return MakeError(ErrorCode::InvalidRequest, "no address to fetch from");

        const int wanted = std::max(askedMs >= 0 ? askedMs : waitMs, kSleepStepMs);
        if (worst.code != ErrorCode::RateLimited || wanted > mirrors.patienceMs) return worst;
        const uintmax_t there = fs::is_regular_file(part, ec) ? fs::file_size(part, ec) : 0;
        for (int waited = 0; waited < wanted; waited += kSleepStepMs) {
            if (onProgress && !onProgress(there)) return MakeError(ErrorCode::Cancelled, "cancelled");
            if (mirrors.sleep) mirrors.sleep(kSleepStepMs);
            else std::this_thread::sleep_for(std::chrono::milliseconds(kSleepStepMs));
        }
        mirrors.patienceMs -= wanted;
    }
    fs::rename(part, target, ec);
    if (ec) return MakeError(ErrorCode::ProviderError, ec.message());
    return {};
}
#else
Error Marian::InstallModelFile(const std::string&, const ModelFileEntry&, MirrorList&,
                               const std::function<bool(uint64_t)>&) {
    return MakeError(ErrorCode::NetworkError, "this build cannot download (it has no UltraNet or no UltraCrypt)");
}
#endif

std::vector<std::string> MarianLanguages() {
    std::vector<std::string> languages = {kBridgeLanguage};
    for (const ModelFileEntry& entry : kModelFiles) {
        const std::string source = std::string(entry.direction).substr(0, 2);
        if (std::find(languages.begin(), languages.end(), source) == languages.end()) languages.push_back(source);
    }
    std::sort(languages.begin(), languages.end());
    return languages;
}

std::string MarianModelFolder() {
    const std::string named = UltraCanvas::GetEnvUtf8("ULTRAAI_MARIAN_MODELS");
    if (!named.empty()) return named;
    return UltraCanvas::PathToUtf8(UltraCanvas::UltraCanvasLocalDataFolderRoot() / "UltraAI" / "translation");
}

bool HasMarianLanguage(const std::string& modelRoot, const std::string& language) {
    if (language == kBridgeLanguage) return true;
    const std::vector<const ModelFileEntry*> files = FilesOf(language);
    return !files.empty() && std::all_of(files.begin(), files.end(), [&](const ModelFileEntry* entry) {
        return IsThere(modelRoot, *entry);
    });
}

uint64_t MarianLanguageBytes(const std::string& language) {
    uint64_t bytes = 0;
    for (const ModelFileEntry* entry : FilesOf(language)) bytes += entry->bytes;
    return bytes;
}

bool CanInstallMarianLanguages() {
#ifdef ULTRAAI_MARIAN_HAS_DOWNLOAD
    return true;
#else
    return false;
#endif
}

std::string MarianDownloadHost(const MarianInstallOptions& options) {
    std::string hosts;
    for (const std::string& address : Mirrors(options)) hosts += (hosts.empty() ? "" : ", ") + HostOf(address);
    return hosts;
}

Error InstallMarianLanguage(const std::string& modelRoot, const std::string& language,
                            const std::function<bool(uint64_t, uint64_t)>& onProgress,
                            const MarianInstallOptions& options) {
    if (language == kBridgeLanguage) return {};
    const std::vector<const ModelFileEntry*> files = FilesOf(language);
    if (files.empty()) return MakeError(ErrorCode::InvalidRequest, "no offline translation models for " + language);
    Marian::MirrorList mirrors;
    mirrors.addresses = Mirrors(options);
    mirrors.fetch = options.fetch ? options.fetch : MarianFetchFn(DefaultFetch);
    mirrors.patienceMs = std::clamp(options.patienceSeconds, 0, 3600) * 1000;
    const uint64_t total = MarianLanguageBytes(language);
    uint64_t before = 0;
    for (const ModelFileEntry* entry : files) {
        if (!IsThere(modelRoot, *entry)) {
            const Error error = Marian::InstallModelFile(modelRoot, *entry, mirrors, [&](uint64_t now) {
                return !onProgress || onProgress(before + std::min(now, entry->bytes), total);
            });
            if (!error.IsOk()) return error;
        }
        before += entry->bytes;
        if (onProgress && !onProgress(before, total)) return MakeError(ErrorCode::Cancelled, "cancelled");
    }
    return {};
}

bool RemoveMarianLanguage(const std::string& modelRoot, const std::string& language) {
    bool gone = true;
    std::error_code ec;
    for (const ModelFileEntry* entry : FilesOf(language)) {
        const fs::path file = FileOf(modelRoot, *entry);
        fs::remove(file, ec);
        gone = gone && !fs::exists(file, ec);
        fs::remove(PartOf(modelRoot, *entry), ec);
        // The direction's folder, when nothing else is in it.
        fs::remove(file.parent_path(), ec);
    }
    return gone;
}

} // namespace UltraAI
