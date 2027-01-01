// UltraAI/runtime/src/LocalRuntimeInternal.h
// The parts of the local runtime that are pure or platform-bound and are
// tested on their own: the gallery and catalogue formats, the hardware fit,
// the storage layout, files, hashing, archives and processes. The facade in
// LocalRuntime.cpp composes them.
// Version: 0.6.0 - sd-server's command line; IsPartFile, EngineHealthPath
// Version: 0.5.0 - catalogue sources: the LocalAI gallery reader, the YAML
//                  subset it needs, the Hugging Face search and file lists
// Version: 0.4.0 - whisper-server's command line
// Version: 0.3.0 - gallery signatures
// Version: 0.2.0 - topics
// Version: 0.1.0
// Last Modified: 2027-01-01
// Author: UltraAI Module
#pragma once

#include "UltraAILocalRuntime.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace UltraAI {
namespace local_detail {

// ===== Gallery and catalogue =====

struct Gallery {
    int formatVersion = 0;
    std::string published;              // "2026-10-20"
    std::vector<EngineInfo> engines;
    const EngineInfo* Find(const std::string& engineId) const;
};

struct Catalogue {
    int formatVersion = 0;
    std::string published;
    std::vector<LocalModelInfo> models;
    const LocalModelInfo* Find(const std::string& modelId) const;
};

struct Topics {
    int formatVersion = 0;
    std::string published;
    std::vector<ModelTopic> topics;
    const ModelTopic* Find(const std::string& topicId) const;
};

// Parse the JSON formats of Docs/Modules/UltraAI/LocalRuntime.md. False
// with a message naming the field when the document is not one.
bool ParseGallery(const std::string& json, Gallery& out, std::string& outError);
bool ParseCatalogue(const std::string& json, Catalogue& out, std::string& outError);
bool ParseTopics(const std::string& json, Topics& out, std::string& outError);
// The user's topic settings to and from JSON. `outHadSeenList` says whether
// the document carried a seenModels list (absent the first time).
std::string SerializeTopicPreferences(const TopicPreferences& preferences);
bool ParseTopicPreferences(const std::string& json, TopicPreferences& out, bool& outHadSeenList);
// The model a topic uses, from the user's choice (null or "" = follow the
// server) and the models of the topic's capability as the inventory has
// them (decorated with fit and installed). See LocalRuntime::ModelForTopic.
// `fallback` is Recommend(capability)'s id, used when nothing else fits.
std::string ResolveTopicModel(const ModelTopic& topic, const TopicChoice* choice,
                              const std::vector<LocalModelInfo>& models,
                              const std::string& fallback);
// Serialize user-added models (file: and hf: entries) and read them back.
std::string SerializeModels(const std::vector<LocalModelInfo>& models);
bool ParseModels(const std::string& json, std::vector<LocalModelInfo>& out, std::string& outError);
// The copies shipped with the framework.
const char* BuiltinGalleryJson();
const char* BuiltinCatalogueJson();
const char* BuiltinTopicsJson();
// A Hugging Face "resolve" URL for a file.
std::string HuggingFaceFileUrl(const std::string& repo, const std::string& revision,
                               const std::string& file);
// The tree API URL that reports sizes and LFS hashes: of the repository's
// top folder, or of `folder` inside it ("" = the top).
std::string HuggingFaceTreeUrl(const std::string& repo, const std::string& revision,
                               const std::string& folder = {});
// Whether a file is a vision projector: marked as one, or named "mmproj...".
bool IsProjectorFile(const LocalModelFile& file);
// Whether a file goes with the model rather than being it: a projector, or a
// file with a role (a picture model's text encoder, its VAE).
bool IsPartFile(const LocalModelFile& file);

// ===== Catalogue sources =====

// What a source's address means as an https:// URL: "https://..." as it
// is; LocalAI's "github:owner/repository/path@branch" (branch "main"
// without one) as raw.githubusercontent.com; "huggingface://owner/
// repository/path@revision" (and "hf://") as a Hugging Face resolve URL.
// "" for anything else (http://, oci://, ollama://, file://): not fetched.
std::string ResolveSourceUrl(const std::string& url);
// A source id made usable: lower-cased, anything but letters, digits and
// '-' dropped; "" when nothing is left or it is "file" / "hf".
std::string NormalizeSourceId(const std::string& id);
// The subset of YAML a generated gallery index uses, as JSON text: block
// mappings and sequences, plain / quoted / block (| and >) scalars, flow
// [ ] and { }, comments. Plain true / false, null and whole numbers come
// out typed, everything else as strings. An anchor, an alias, a tag or a
// merge key is refused rather than misread. False with the line in the
// message when the text is not such a document.
bool YamlToJson(const std::string& yaml, std::string& outJson, std::string& outError);
// The models of a catalogue source's document that the local engines can
// run, as Gallery models of `source` (ids "<source id>:<name>"):
//  - a LocalAI model gallery (YAML or JSON list; the entries' url / files /
//    overrides at the top or under "model"): GGUF files for llama-cpp
//    become llama-server models (chat, or embeddings when the entry says
//    so; a projector marked), a whisper ggml .bin a whisper-server model;
//    every other backend is counted in `outSkipped`. File addresses must
//    resolve to https://.
//  - one of our catalogue.json documents: each model as it is, with its
//    engine arguments cut down to SafeEngineArgs and the same demands on
//    its files; one that does not meet them is skipped.
// False with a message when the document is neither.
bool ParseCatalogueSourceDocument(const std::string& text, const CatalogueSource& source,
                                  std::vector<LocalModelInfo>& out, int& outSkipped,
                                  std::string& outError);
// The engine arguments a third party's catalogue may set: --ctx-size N,
// --pooling <word>, --embeddings, --jinja, --parallel N, --batch-size N,
// --ubatch-size N, --steps N, --cfg-scale N, --reasoning-format <word>, --reasoning <word>
// (on / off / auto: a model's thinking step) and --reasoning-effort <word>
// (low / medium / high ...: how long it thinks). Everything else is
// dropped: an engine also takes arguments that name files to read and
// write.
std::vector<std::string> SafeEngineArgs(const std::vector<std::string>& args);
// A file name safe to create inside a model folder: no separator, not "."
// or "..", no control character, not empty.
bool IsSafeModelFileName(const std::string& name);
// The copy of a source's models kept on disk: what was downloaded when,
// and the models. `outSource` takes the id the copy was made for.
std::string SerializeSourceCache(const CatalogueSource& source, const std::string& fetched,
                                 int skipped, const std::vector<LocalModelInfo>& models);
bool ParseSourceCache(const std::string& json, std::string& outSourceId, std::string& outFetched,
                      int& outSkipped, std::vector<LocalModelInfo>& outModels);

// ===== Hugging Face =====

// The search URL: repositories matching `query`, most downloaded first.
std::string HuggingFaceSearchUrl(const std::string& query, bool ggufOnly, int limit);
// The repository's own facts: https://huggingface.co/api/models/<repo>.
std::string HuggingFaceRepoUrl(const std::string& repo);
// Parse the search's reply (a list) and one repository's facts.
bool ParseHuggingFaceSearch(const std::string& json, std::vector<HuggingFaceRepo>& out);
bool ParseHuggingFaceRepo(const std::string& json, HuggingFaceRepo& out);
// The runnable files of a tree listing (recursive): GGUFs and whisper.cpp
// ggml .bin files, the parts of a split GGUF folded into its first part,
// projectors marked, the capability guessed from the repository and the
// name. `fit` is left Unknown.
bool ParseHuggingFaceFiles(const std::string& treeJson, const HuggingFaceRepo& repo,
                           std::vector<HuggingFaceFile>& out);
// "Q4_K_M" from "Qwen3-4B-Q4_K_M.gguf"; "" when the name carries none.
std::string QuantizationOf(const std::string& fileName);
// What a model file would serve, from its repository's pipeline tag and
// tags and its own name: "speechtotext" for a ggml .bin, "embeddings" for
// an embedding repository or name, else "textllm".
std::string GuessCapability(const HuggingFaceRepo& repo, const std::string& fileName);
// Parse the tree API's reply for one file: its size and sha256 (the LFS
// oid). False when the file is not listed.
bool ParseHuggingFaceTree(const std::string& json, const std::string& file,
                          uint64_t& outSize, std::string& outSha256);
// Whether `bytes` carry an Ed25519 signature (`signatureHex`: 128 hex
// characters, whitespace around it ignored) by one of `publicKeysHex`.
// False for a malformed signature or key, or without a crypto backend.
bool VerifyDocumentSignature(const std::string& bytes, const std::string& signatureHex,
                             const std::vector<std::string>& publicKeysHex);
// The keys of a keys.json ({"formatVersion": 1, "algorithm": "ed25519",
// "keys": [hex, ...]}), lower-cased; false when it is not one.
bool ParseGalleryKeys(const std::string& json, std::vector<std::string>& outKeysHex);
// Settings to and from JSON.
std::string SerializeSettings(const LocalRuntimeSettings& settings);
bool ParseSettings(const std::string& json, LocalRuntimeSettings& out);

// ===== Hardware fit =====

// How a model suits a machine, from its memory needs: Recommended when
// gpuMemoryBytes (or 1.2 x the files) fits 70 % of the largest GPU's
// dedicated memory, RunsOnCpu when memoryBytes (or 1.2 x the files) fits
// 70 % of system memory, TooLarge otherwise, Unknown without any size.
// Whether a GPU of unknown kind (AMD's, on Windows) is the one inside the
// processor, by its name.
bool IsIntegratedGpuName(const std::string& vendor, const std::string& model);
// The system memory a GPU may borrow: none for a card, what the inventory
// reports for an integrated one, half the memory where it reports nothing.
uint64_t SharedGpuMemory(bool integrated, uint64_t reported, uint64_t systemMemory);
ModelFit ComputeFit(const LocalModelInfo& model, const HardwareProfile& hardware);
// The bundle Auto picks: the first of the machine's accelerators (or the
// preferred one, when it names one the gallery has) that the engine has a
// non-optional bundle for on this platform, honouring minOs on macOS.
// False when none.
bool ChooseBundleFor(const EngineInfo& engine, const HardwareProfile& hardware,
                     const std::string& preferredAccelerator, EngineBundleInfo& out);
// The GPU-offload and thread arguments for llama.cpp-family engines.
std::vector<std::string> OffloadArgs(const LocalModelInfo& model, const HardwareProfile& hardware,
                                     const std::string& accelerator);
// "--threads N": the physical cores, less two for the desktop above four.
std::vector<std::string> ThreadArgs(const HardwareProfile& hardware);
// Where whisper-server is told to take transcriptions: the OpenAI audio
// API's path, so the OpenAI adapter speaks to it unchanged.
inline constexpr const char* kWhisperInferencePath = "/v1/audio/transcriptions";
// The whole command line for an engine start, without the executable:
// llama-server's (the runtime key, the offload, --alias, --mmproj,
// --embeddings) or whisper-server's (the model, the inference path,
// --language auto, the threads) or sd-server's (the runtime key, the model or
// its parts, the threads, no note of prompt and paths inside a picture); then
// the engine's and the model's own arguments.
std::vector<std::string> BuildEngineArgs(const EngineInfo& engine, const LocalModelInfo& model,
                                         const std::string& accelerator, int port,
                                         const std::string& apiKeyFileUtf8,
                                         const HardwareProfile& hardware);
// What a running engine answers with 200 once it is up: "/health", which
// llama-server and whisper-server give to anybody; sd-server has no such
// path and answers nothing without the key.
std::string EngineHealthPath(const std::string& engineId);
// Bundle folder name: "<version>-<platform>-<accelerator>".
std::string BundleFolderName(const EngineBundleInfo& bundle);
// "linux-x64" and the rest from the macros of this build.
std::string CurrentPlatformId();
// The macOS version of this machine as "major.minor" ("" elsewhere).
std::string CurrentMacOsVersion();
// "14.0" <= "15.2" by numeric parts.
bool VersionAtLeast(const std::string& have, const std::string& need);

// ===== Storage =====

struct Paths {
    std::filesystem::path root;
    std::filesystem::path engines;
    std::filesystem::path models;
    std::filesystem::path downloads;
    std::filesystem::path logs;
    std::filesystem::path runtimeJson;
    std::filesystem::path runtimeLock;
    std::filesystem::path runtimeKey;
    std::filesystem::path settingsJson;
    std::filesystem::path galleryJson;
    std::filesystem::path catalogueJson;
    std::filesystem::path userModelsJson;
    std::filesystem::path topicsJson;
    std::filesystem::path topicPreferencesJson;
    std::filesystem::path catalogues;       // <root>/catalogues/<source id>.json
    std::filesystem::path fileFactsJson;    // sizes and hashes asked of the hosts

    static Paths For(const std::filesystem::path& root);
    // The default root: <LocalDataFolderRoot>/UltraAI.
    static std::filesystem::path DefaultRoot();
    bool EnsureFolders(std::string& outError) const;
};

// A folder name a model id maps to: "file:/x/y.gguf" and "hf:org/repo:f"
// become safe names; catalogue ids are kept.
std::string ModelFolderName(const std::string& modelId);

// Whole-file read and atomic write (temp file + rename) on UTF-8 paths.
bool ReadWholeFile(const std::filesystem::path& path, std::string& out);
bool WriteFileAtomic(const std::filesystem::path& path, const std::string& content,
                     std::string& outError);
// Bytes under a folder, recursively; a file linked into several folders (one
// two models share) counts for its part in each.
uint64_t FolderSizeBytes(const std::filesystem::path& folder);
// Seconds since the epoch.
int64_t NowUnix();

// ===== Hashing and archives =====

// SHA-256 of a file as lowercase hex, through UltraCrypt. False with a
// message when the backend is unavailable or the file unreadable.
bool Sha256File(const std::filesystem::path& path, std::string& outHex, std::string& outError);
// Unpack an archive (tar.gz, zip, ...) into a folder, through VirtualFS.
Error UnpackArchive(const std::filesystem::path& archive, const std::filesystem::path& dest);
// Find a file named `executable` (with ".exe" on Windows) under a folder,
// at any depth; "" when absent. Also accepts `folder` being the file.
std::string FindExecutableIn(const std::filesystem::path& folder, const std::string& executable);
// Mark the files of an unpacked bundle executable on POSIX (a zip made on
// Windows records no mode bits).
void MarkExecutables(const std::filesystem::path& folder);

// ===== Processes =====

struct ProcessStart {
    std::vector<std::string> argv;      // argv[0] is the program
    std::string workingDirUtf8;
    std::string logPathUtf8;            // stdout and stderr, appended
};
// Start a program that outlives this process (its own session / process
// group) and return its id. False with a message when it could not start.
bool StartEngineProcess(const ProcessStart& start, uint64_t& outPid, std::string& outError);
// Whether the process exists. Reaps a child of ours that has exited.
bool IsEngineProcessAlive(uint64_t pid);
// Ask the process to end (SIGTERM / a console control), wait up to
// `graceMs`, then end it (SIGKILL / TerminateProcess).
void StopEngineProcess(uint64_t pid, int graceMs);
// A free TCP port on 127.0.0.1; 0 when none could be found.
int FindFreeLoopbackPort();
// The id of this process.
uint64_t ThisProcessId();
// The last `maxLines` lines of a text file, for an error message.
std::string TailOfFile(const std::filesystem::path& path, int maxLines);

// A lock file shared between the processes that edit runtime.json. Created
// exclusively with this process's id inside; a lock whose holder is dead
// is taken over. Held for the object's lifetime.
class ScopedFileLock {
public:
    ScopedFileLock(const std::filesystem::path& path, int timeoutMs);
    ~ScopedFileLock();
    bool Held() const { return held_; }
private:
    std::filesystem::path path_;
    bool held_ = false;
};

// 32 random bytes as hex, through UltraCrypt (std::random_device when its
// backend is unavailable).
std::string RandomKeyHex();

} // namespace local_detail
} // namespace UltraAI
