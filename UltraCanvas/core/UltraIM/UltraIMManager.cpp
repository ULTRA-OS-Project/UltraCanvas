// core/UltraIM/UltraIMManager.cpp
// UltraIM - provider registry, event bus and the UltraIM_* entry points
// Version: 0.1.28 - UltraIM_AnswerHistoryAsk
// Version: 0.1.27 - UltraIM_CancelRecovery
// Version: 0.1.26 - UltraIM_AcceptTerms, UltraIM_DeleteAccount; UltraIMProviderInfo::accountDeletion
// Version: 0.1.25 - UltraIM_EditMessage keeps new words for a message still being sent and gives them to it, or
//                   edits it once it was sent; UltraIM_CanEditMessage, _AnnounceMessage, _WordsToSend
// Version: 0.1.24 - UltraIM_SetFileStore, UltraIM_GetFileStore
// Version: 0.1.23 - UltraIM_RequestHistory, _GetHistoryState: the history from another device of the account
// Version: 0.1.22 - UltraIM_FetchConversations has the chats of a network without a server for them (PeerToPeer)
//                   while it is not connected, too: they are on this device
// Version: 0.1.21 - a logout confirmed by an authenticator's code: UltraIM_LogOutDevice and _AskBackIn pass the
//                   code on; UltraIM_StartLogOutCodeSetup, _FinishLogOutCodeSetup, _RemoveLogOutCode
// Version: 0.1.20 - UltraIM_GetDeviceSafety, _RemoveDevice, _LeaveDevice, _LogOutDevice, _LetDeviceBackIn,
//                   _AskBackIn, _MakeSpareKey, _GiveSpareKey, _BecomeMainDevice, _DeleteSpareKey
// Version: 0.1.19 - UltraIM_FetchDevices, _RenameDevice, _StartDeviceLink, _JoinDeviceLink, _ConfirmDeviceLink,
//                   _CancelDeviceLink, _GetDeviceLink; UltraIMProviderInfo::deviceLinking
// Version: 0.1.18 - UltraIM_FetchSecurityCode, UltraIM_SetContactVerified
// Version: 0.1.17 - UltraIM_CanShareScreen, _SetCallScreenShare, _SendCallScreenFrame
// Version: 0.1.16 - UltraIM_Report; UltraIMProviderInfo::reporting (CanReport)
// Version: 0.1.15 - UltraIM_AcceptRequest, _BlockContact, _UnblockContact, _FetchBlockedContacts
// Version: 0.1.14 - UltraIM_SetLastSeenShared
// Version: 0.1.13 - UltraIM_SetReaction, UltraIM_FetchReactionChoices
// Version: 0.1.12 - UltraIM_HasProvider
// Version: 0.1.11 - providers on demand: UltraIM_LoadProvider, UltraIM_ListProviderModules, the
//                   networks in use kept (ultraim-providers.txt) and loaded by UltraIM_LoadUsedProviders
// Version: 0.1.10 - UltraIM_SetGroupDescription, _BlockGroupMember, _UnblockGroupMember, _FetchBlockedMembers
// Version: 0.1.9 - UltraIM_FetchPublicGroups, _JoinGroup, _SetGroupPublic
// Version: 0.1.8 - UltraIM_MakePreview makes a file's preview once: the window and the provider ask for
//                  the same video, and a frame is not grabbed twice
// Version: 0.1.7 - UltraIM_RenameGroup, _AddGroupMembers, _RemoveGroupMember, _LeaveConversation
// Version: 0.1.6 - UltraIM_DeleteMessage's scope, UltraIM_GetDeleteChoices
// Version: 0.1.5 - UltraIM_SearchMessages
// Version: 0.1.4 - UltraIM_SetPreviewMaker, UltraIM_MakePreview
// Version: 0.1.3 - UltraIM_SendVideo, UltraIM_DownloadAttachment
// Version: 0.1.2 - UltraIM_ResendAuthCode
// Version: 0.1.4 - confirming the e-mail and phone; account recovery
// Version: 0.1.3 - a module is loaded only when UltraIM_PluginAbiVersion answers this host's version
// Version: 0.1.2 - the account's profile and its sign-in protection
// Version: 0.1.1 - UltraIM_FetchSharedCredentials
// Version: 0.1.0
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework

#include "UltraIM/UltraIMCore.h"
#include "UltraCrypt/UltraCryptCore.h"
#include "UltraCanvasPathUtf8.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <random>
#include <set>
#include <system_error>
#include <tuple>
#include <unordered_map>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace {

namespace fs = std::filesystem;

using ProviderPtr = std::shared_ptr<IUltraIMProviderPlugin>;

// ============================================================================
// STATE
// One mutex guards everything below. It is never held while a provider, a
// subscriber or the dispatcher runs: a provider may raise an event from
// inside any call, and that must not deadlock.
// ============================================================================

// One of our messages from the moment it is announced or handed to its
// provider until a little after it was sent: its words can change meanwhile
// (WORDS CHANGED WHILE A MESSAGE IS ON ITS WAY, below).
struct OutgoingMessage {
    std::string conversationId;
    UltraIMMessageType type = UltraIMMessageType::Text;
    std::string words;              // as the user has them now
    std::string sentWords;          // as the provider has them
    std::set<std::string> outdated; // what the words were before, for copies that still carry them
    std::string networkId;          // the network's id, once an event told it
    bool isHandedOver = false;      // SendX was called
    bool isTaken = false;           // the words have gone out with the message (UltraIM_WordsToSend)
    bool isSettled = false;         // sent, and every edit made until then passed on
    std::chrono::steady_clock::time_point keepUntil;    // settled: forgotten after this
};

// A settled message is remembered this long: a copy of it that the network
// sends around the edit may still have the words from before.
constexpr std::chrono::seconds kKeepSettled{60};

struct ManagerState {
    std::mutex mutex;
    bool initialized = false;
    UltraIMConfig config;
    std::map<std::string, ProviderPtr> providers;
    UltraIMDispatcher dispatcher;
    UltraIMPreviewMaker previewMaker;
    std::shared_ptr<IUltraIMFileStore> fileStore;
    std::map<std::string, std::pair<int, int>> previews;   // a preview made: its file -> its size
    std::map<UltraIMSubscriptionId, std::shared_ptr<UltraIMEventCallback>> subscribers;
    UltraIMSubscriptionId nextSubscriptionId = 1;
    std::set<std::string> loadedModules;     // canonical UTF-8 paths
    std::map<std::string, UltraIM_PluginInitFn> moduleInits;   // a loaded module's entry point (canonical path)
    std::set<std::string> usedProviders;     // the networks in use (ultraim-providers.txt)
    bool usedRead = false;                   // read from the file yet
    bool hadData = false;                    // the data folder held something when UltraIM started
    std::map<std::pair<std::string, std::string>, OutgoingMessage> outgoing;    // by {provider id, client id}
    // Bumped by Shutdown: a task queued in the dispatcher before it drops out.
    uint64_t generation = 1;
};

ManagerState& State() {
    static ManagerState* state = new ManagerState();   // never destroyed: tasks may outlive main()
    return *state;
}

// Runs task through the installed dispatcher, or right here without one.
void Dispatch(std::function<void()> task) {
    UltraIMDispatcher dispatcher;
    {
        std::lock_guard<std::mutex> lock(State().mutex);
        dispatcher = State().dispatcher;
    }
    if (dispatcher) {
        dispatcher(std::move(task));
    } else {
        task();
    }
}

uint64_t CurrentGeneration() {
    std::lock_guard<std::mutex> lock(State().mutex);
    return State().generation;
}

bool IsGeneration(uint64_t generation) {
    std::lock_guard<std::mutex> lock(State().mutex);
    return State().initialized && State().generation == generation;
}

void NoteProviderUsed(const std::string& providerId, bool used);
void ShowNewestWords(const std::string& providerId, UltraIMMessage& message);
void FollowOutgoing(const UltraIMEvent& event);

void DeliverEvent(const UltraIMEvent& event) {
    // A network that connects is one in use: loaded at the next start.
    if (event.type == UltraIMEventType::ConnectionStateChange &&
        event.connectionState == UltraIMConnectionState::Connected && !event.providerId.empty())
        NoteProviderUsed(event.providerId, true);
    const uint64_t generation = CurrentGeneration();
    Dispatch([event, generation]() {
        std::vector<std::shared_ptr<UltraIMEventCallback>> targets;
        {
            std::lock_guard<std::mutex> lock(State().mutex);
            if (!State().initialized || State().generation != generation) return;
            for (const auto& entry : State().subscribers) targets.push_back(entry.second);
        }
        UltraIMEvent shown = event;
        if (event.type == UltraIMEventType::MessageReceive || event.type == UltraIMEventType::MessageUpdate)
            ShowNewestWords(event.providerId, shown.message);
        for (const auto& target : targets) {
            if (target && *target) (*target)(shown);
        }
        FollowOutgoing(event);
    });
}

// Wraps a provider callback so it reaches the application through the
// dispatcher, and not at all once the manager was shut down meanwhile.
template <typename... Args>
std::function<void(const Args&...)> Redispatch(std::function<void(const Args&...)> callback) {
    if (!callback) return {};
    const uint64_t generation = CurrentGeneration();
    return [callback, generation](const Args&... args) {
        auto task = [callback, generation, values = std::make_tuple(args...)]() {
            if (!IsGeneration(generation)) return;
            std::apply(callback, values);
        };
        Dispatch(std::move(task));
    };
}

ProviderPtr FindProvider(const std::string& providerId) {
    std::lock_guard<std::mutex> lock(State().mutex);
    if (!State().initialized) return nullptr;
    auto it = State().providers.find(providerId);
    return it == State().providers.end() ? nullptr : it->second;
}

std::vector<ProviderPtr> AllProviders() {
    std::lock_guard<std::mutex> lock(State().mutex);
    std::vector<ProviderPtr> result;
    for (const auto& entry : State().providers) result.push_back(entry.second);
    return result;
}

// ============================================================================
// WORDS CHANGED WHILE A MESSAGE IS ON ITS WAY
// A big picture takes a while to go out, and networks edit only what they
// have. So a message of ours is followed from UltraIM_AnnounceMessage or
// SendX on: new words for it are kept here. They go out with the message
// itself where that is still possible - SendX was not called yet, or the
// provider asks again when the file is up (UltraIM_WordsToSend) - and
// otherwise as an edit, right after the MessageDelivered event that says it
// was sent. Until the network's copies have the new words, the old ones they
// still carry are not shown again (ShowNewestWords).
// ============================================================================

bool IsBlank(const std::string& text) {
    return text.find_first_not_of(" \t\r\n") == std::string::npos;
}

std::string WithoutOuterBlanks(const std::string& text) {
    const size_t first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return std::string();
    return text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}

bool TakesEdits(const IUltraIMProviderPlugin& provider) {
    return UltraIM_HasCapability(provider.GetCapabilities(), UltraIMCapabilityFlags::EditMessage);
}

// The message `id` names, by its client id or the network's; nullptr when it
// is not followed. Forgets what was sent long enough ago. Under the lock.
OutgoingMessage* FindOutgoingLocked(const std::string& providerId, const std::string& id) {
    auto& outgoing = State().outgoing;
    const auto now = std::chrono::steady_clock::now();
    for (auto it = outgoing.begin(); it != outgoing.end();) {
        it = it->second.isSettled && it->second.keepUntil < now ? outgoing.erase(it) : std::next(it);
    }
    if (id.empty()) return nullptr;
    const auto byClient = outgoing.find({providerId, id});
    if (byClient != outgoing.end()) return &byClient->second;
    for (auto& entry : outgoing) {
        if (entry.first.first == providerId && entry.second.networkId == id) return &entry.second;
    }
    return nullptr;
}

OutgoingMessage* FindOutgoingLocked(const std::string& providerId, const UltraIMMessage& message) {
    OutgoingMessage* found = FindOutgoingLocked(providerId, message.clientMessageId);
    return found ? found : FindOutgoingLocked(providerId, message.messageId);
}

// New words for a followed message. Under the lock.
void ChangeWordsLocked(OutgoingMessage& message, const std::string& words) {
    message.outdated.insert(WithoutOuterBlanks(message.words));
    message.outdated.insert(WithoutOuterBlanks(message.sentWords));
    message.outdated.erase(WithoutOuterBlanks(words));
    message.words = words;
}

// Whether the words of a message that is still on its way can change yet.
bool CanChangeBeforeSent(const OutgoingMessage& message, const UltraIMEditSupport& support) {
    // As an edit afterwards, whatever happens until then...
    if (message.type == UltraIMMessageType::Text || support.captions) return true;
    // ...or only as long as they have not gone out with the picture.
    return !message.isHandedOver || (support.lateWords && !message.isTaken);
}

// SendX is about to be called: the words to call it with.
std::string BeginOutgoing(const IUltraIMProviderPlugin& provider, const std::string& providerId,
                          const std::string& conversationId, const std::string& clientId, UltraIMMessageType type,
                          const std::string& words) {
    if (!TakesEdits(provider)) return words;
    std::lock_guard<std::mutex> lock(State().mutex);
    OutgoingMessage& message = State().outgoing[{providerId, clientId}];
    if (message.isHandedOver) message = OutgoingMessage();      // sent again under its id
    const bool isAnnounced = !message.conversationId.empty();
    message.conversationId = conversationId;
    message.type = type;
    if (!isAnnounced) message.words = words;
    message.sentWords = message.words;
    message.isHandedOver = true;
    return message.words;
}

void ReportEditFailed(const std::string& providerId, const std::string& conversationId, const std::string& clientId,
                      const std::string& networkId, const std::string& wordsThere, const std::string& why) {
    UltraIMEvent event;
    event.type = UltraIMEventType::MessageEditFailed;
    event.providerId = providerId;
    event.conversationId = conversationId;
    event.message.providerId = providerId;
    event.message.conversationId = conversationId;
    event.message.clientMessageId = clientId;
    event.message.messageId = networkId.empty() ? clientId : networkId;
    event.message.isOwn = true;
    event.message.text = wordsThere;
    event.errorText = why;
    DeliverEvent(event);
}

// The provider takes edits of this message from now on: the words changed
// since it was handed over are passed on, and what is changed from here goes
// straight to it. An edit made while that runs waits for its turn here, so
// the newest words are the last ones sent.
void PassOnEdits(const ProviderPtr& provider, const std::string& providerId, const std::string& clientId) {
    while (true) {
        std::string conversationId, id, words, wordsThere;
        {
            std::lock_guard<std::mutex> lock(State().mutex);
            const auto it = State().outgoing.find({providerId, clientId});
            if (it == State().outgoing.end() || it->second.isSettled) return;
            OutgoingMessage& message = it->second;
            if (message.words == message.sentWords) {
                message.isSettled = true;
                message.keepUntil = std::chrono::steady_clock::now() + kKeepSettled;
                return;
            }
            conversationId = message.conversationId;
            id = message.networkId.empty() ? clientId : message.networkId;
            wordsThere = message.sentWords;
            words = message.sentWords = message.words;
        }
        const UltraIMResult result = provider->EditMessage(conversationId, id, words);
        if (result) continue;
        {
            std::lock_guard<std::mutex> lock(State().mutex);
            State().outgoing.erase({providerId, clientId});
        }
        ReportEditFailed(providerId, conversationId, clientId, id, wordsThere, result.message);
        return;
    }
}

// SendX answered.
UltraIMResult EndOutgoing(const ProviderPtr& provider, const std::string& providerId, const std::string& clientId,
                          const UltraIMResult& result) {
    if (!TakesEdits(*provider)) return result;
    if (!result) {
        std::lock_guard<std::mutex> lock(State().mutex);
        State().outgoing.erase({providerId, clientId});
    } else if (provider->GetEditSupport().beforeSent) {
        PassOnEdits(provider, providerId, clientId);
    }
    return result;
}

// A copy of a message from the network that still has the words from before an
// edit made here gets the ones the user sees already.
void ShowNewestWords(const std::string& providerId, UltraIMMessage& message) {
    if (!message.isOwn) return;
    std::lock_guard<std::mutex> lock(State().mutex);
    if (State().outgoing.empty()) return;
    OutgoingMessage* followed = FindOutgoingLocked(providerId, message);
    if (!followed) return;
    if (!message.messageId.empty() && message.messageId != message.clientMessageId &&
        message.deliveryStatus != UltraIMDeliveryStatus::Sending &&
        message.deliveryStatus != UltraIMDeliveryStatus::Failed)
        followed->networkId = message.messageId;
    if (!followed->outdated.count(WithoutOuterBlanks(message.text))) return;
    message.text = followed->words;
    if (followed->networkId.empty()) return;    // (still on its way: nobody saw other words)
    message.isEdited = true;
}

// After the application saw the event: what it means for the words kept.
void FollowOutgoing(const UltraIMEvent& event) {
    if (event.type == UltraIMEventType::MessageEditFailed) {
        // The words from before stand after all: copies that have them are right.
        std::lock_guard<std::mutex> lock(State().mutex);
        if (OutgoingMessage* followed = FindOutgoingLocked(event.providerId, event.message))
            followed->outdated.clear();
        return;
    }
    const std::string& clientId = event.message.clientMessageId;
    if (event.type != UltraIMEventType::MessageDelivered || clientId.empty() ||
        event.deliveryStatus == UltraIMDeliveryStatus::Sending)
        return;
    {
        std::lock_guard<std::mutex> lock(State().mutex);
        const auto it = State().outgoing.find({event.providerId, clientId});
        if (it == State().outgoing.end()) return;
        if (event.deliveryStatus == UltraIMDeliveryStatus::Failed) {
            State().outgoing.erase(it);
            return;
        }
        if (it->second.isSettled) return;
        if (!event.message.messageId.empty() && event.message.messageId != clientId)
            it->second.networkId = event.message.messageId;
    }
    if (ProviderPtr provider = FindProvider(event.providerId)) PassOnEdits(provider, event.providerId, clientId);
}

void ForgetOutgoingLocked(const std::string& providerId) {
    auto& outgoing = State().outgoing;
    for (auto it = outgoing.begin(); it != outgoing.end();) {
        it = it->first.first == providerId ? outgoing.erase(it) : std::next(it);
    }
}

UltraIMResult NotFound(const std::string& providerId) {
    {
        std::lock_guard<std::mutex> lock(State().mutex);
        if (!State().initialized)
            return UltraIMResult::Error(UltraIMResultCode::NotInitialized, "UltraIM is not initialized");
    }
    return UltraIMResult::Error(UltraIMResultCode::ProviderNotFound, "No provider '" + providerId + "'");
}

UltraIMProviderInfo DescribeProvider(const IUltraIMProviderPlugin& provider) {
    UltraIMProviderInfo info;
    info.providerId = provider.GetProviderId();
    info.displayName = provider.GetDisplayName();
    info.version = provider.GetVersion();
    info.iconPath = provider.GetIconPath();
    info.capabilities = provider.GetCapabilities();
    info.loginType = provider.GetLoginType();
    info.connectionState = provider.GetConnectionState();
    info.localUserId = provider.GetLocalUserId();
    info.authStep = provider.GetAuthStep();
    info.authHint = provider.GetAuthHint();
    info.authResendHint = provider.GetAuthResendHint();
    info.contactRequests = provider.HasContactRequests();
    info.reporting = provider.CanReport();
    info.deviceLinking = provider.HasDeviceLinking();
    info.accountDeletion = provider.CanDeleteAccount();
    info.hasStoredSession = provider.HasStoredSession();
    return info;
}

// ============================================================================
// PROVIDER MODULES
// ============================================================================

std::atomic<int> g_modulesRegistered{0};   // counted by HostRegisterProvider during one refresh

void HostRegisterProvider(std::shared_ptr<IUltraIMProviderPlugin> provider) {
    if (UltraIM_RegisterProvider(std::move(provider))) ++g_modulesRegistered;
}

const UltraIMPluginHost g_pluginHost = {ULTRAIM_PLUGIN_HOST_ABI_VERSION, &HostRegisterProvider};

bool IsModuleFile(const fs::path& path) {
    const std::string ext = UltraCanvas::PathToUtf8(path.extension());
#if defined(_WIN32)
    return ext == ".dll" || ext == ".DLL";
#elif defined(__APPLE__)
    return ext == ".dylib" || ext == ".so";
#else
    return ext == ".so";
#endif
}

// Whether a module built for `moduleVersion` (-1: it does not say) may be
// called; says why not on stderr. Version 1 modules do not say, and they
// accepted any host - so the host refuses them, not they the host.
bool AcceptModuleVersion(const fs::path& path, int moduleVersion) {
    if (moduleVersion == ULTRAIM_PLUGIN_HOST_ABI_VERSION) return true;
    if (moduleVersion < 0)
        std::fprintf(stderr, "[UltraIM] %s does not say which UltraIM it was built for (an old module); "
                             "skipped - rebuild it\n", UltraCanvas::PathToUtf8(path).c_str());
    else
        std::fprintf(stderr, "[UltraIM] %s was built for UltraIM ABI %d, this is %d; skipped - rebuild it\n",
                     UltraCanvas::PathToUtf8(path).c_str(), moduleVersion, ULTRAIM_PLUGIN_HOST_ABI_VERSION);
    return false;
}

// Loads one module and calls its entry point - once it has said it was
// built for this host's version. Modules are never unloaded: a provider's
// code (its vtable, the callbacks it handed out) must outlive every task
// still queued in the dispatcher.
UltraIM_PluginInitFn LoadModule(const fs::path& path) {
#if defined(_WIN32)
    HMODULE module = LoadLibraryW(path.c_str());   // path-string-ok: wide path
    if (!module) {
        std::fprintf(stderr, "[UltraIM] Cannot load %s (error %lu)\n",
                     UltraCanvas::PathToUtf8(path).c_str(), GetLastError());
        return nullptr;
    }
    auto version = reinterpret_cast<UltraIM_PluginAbiVersionFn>(
        reinterpret_cast<void*>(GetProcAddress(module, "UltraIM_PluginAbiVersion")));
    auto init = reinterpret_cast<UltraIM_PluginInitFn>(
        reinterpret_cast<void*>(GetProcAddress(module, "UltraIM_PluginInit")));
#else
    void* module = dlopen(UltraCanvas::PathToUtf8(path).c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!module) {
        std::fprintf(stderr, "[UltraIM] Cannot load %s: %s\n",
                     UltraCanvas::PathToUtf8(path).c_str(), dlerror());
        return nullptr;
    }
    auto version = reinterpret_cast<UltraIM_PluginAbiVersionFn>(dlsym(module, "UltraIM_PluginAbiVersion"));
    auto init = reinterpret_cast<UltraIM_PluginInitFn>(dlsym(module, "UltraIM_PluginInit"));
#endif
    if (!AcceptModuleVersion(path, version ? version() : -1)) return nullptr;
    if (!init) {
        std::fprintf(stderr, "[UltraIM] %s has no UltraIM_PluginInit; skipped\n",
                     UltraCanvas::PathToUtf8(path).c_str());
        return nullptr;
    }
    init(&g_pluginHost);
    return init;
}

// ---- The networks in use ------------------------------------------------------
// <dataDirectory>/ultraim-providers.txt: one provider id a line ('#' starts a
// comment). The modules named there are the ones UltraIM_LoadUsedProviders
// loads; a network is added when it connects and taken out when it is signed
// out of. A person may edit it (a network listed is loaded, one taken out is
// loaded when it is next asked for).

constexpr const char* kUsedProvidersFile = "ultraim-providers.txt";

bool IsProviderId(const std::string& id) {
    if (id.empty() || id.size() > 64) return false;
    for (char c : id) {
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-')) return false;
    }
    return true;
}

fs::path UsedProvidersPath(const UltraIMConfig& config) {
    if (config.dataDirectory.empty()) return fs::path();
    return UltraCanvas::PathFromUtf8(config.dataDirectory) / kUsedProvidersFile;
}

// Whether the file is there; what it lists goes into `out`. Under the lock.
bool ReadUsedProvidersLocked() {
    ManagerState& s = State();
    if (s.usedRead) return true;
    const fs::path path = UsedProvidersPath(s.config);
    std::error_code ec;
    if (path.empty() || !fs::is_regular_file(path, ec)) return false;
    std::ifstream in(path);
    std::string line;
    while (std::getline(in, line)) {
        const size_t hash = line.find('#');
        if (hash != std::string::npos) line.erase(hash);
        while (!line.empty() && (line.back() == ' ' || line.back() == '\t' || line.back() == '\r')) line.pop_back();
        size_t start = 0;
        while (start < line.size() && (line[start] == ' ' || line[start] == '\t')) ++start;
        line.erase(0, start);
        if (IsProviderId(line)) s.usedProviders.insert(line);
    }
    s.usedRead = true;
    return true;
}

// Written whole, through a temporary file (a crash never leaves half a list). Under the lock.
void WriteUsedProvidersLocked() {
    ManagerState& s = State();
    const fs::path path = UsedProvidersPath(s.config);
    if (path.empty()) return;
    std::error_code ec;
    fs::create_directories(path.parent_path(), ec);
    fs::path temporary = path;
    temporary += ".new";
    {
        std::ofstream out(temporary, std::ios::trunc);
        if (!out) return;
        out << "# The networks this application uses: their UltraIM modules are loaded at start.\n"
               "# Written by UltraIM; one provider id a line.\n";
        for (const std::string& id : s.usedProviders) out << id << "\n";
        if (!out) return;
    }
    fs::rename(temporary, path, ec);
    if (ec) fs::remove(temporary, ec);
    s.usedRead = true;
}

void NoteProviderUsed(const std::string& providerId, bool used) {
    if (!IsProviderId(providerId)) return;
    std::lock_guard<std::mutex> lock(State().mutex);
    if (!State().initialized || State().config.dataDirectory.empty()) return;
    ReadUsedProvidersLocked();
    const bool changed = used ? State().usedProviders.insert(providerId).second
                              : State().usedProviders.erase(providerId) > 0;
    if (changed) WriteUsedProvidersLocked();
}

// The module file of `providerId` in `directory` (ultraim_<id> with the
// platform's extension), or "" when there is none.
fs::path ModuleFileFor(const fs::path& directory, const std::string& providerId) {
#if defined(_WIN32)
    const char* extensions[] = {".dll"};
#elif defined(__APPLE__)
    const char* extensions[] = {".dylib", ".so"};
#else
    const char* extensions[] = {".so"};
#endif
    std::error_code ec;
    for (const char* ext : extensions) {
        const fs::path candidate = directory / UltraCanvas::PathFromUtf8("ultraim_" + providerId + ext);
        if (fs::is_regular_file(candidate, ec)) return candidate;
    }
    return fs::path();
}

// The provider id a module file is for ("ultraim_xmpp.so" -> "xmpp"), or "".
std::string ProviderIdOfModule(const fs::path& path) {
    const std::string stem = UltraCanvas::PathToUtf8(path.stem());
    const std::string prefix = "ultraim_";
    if (stem.rfind(prefix, 0) != 0) return std::string();
    const std::string id = stem.substr(prefix.size());
    return IsProviderId(id) ? id : std::string();
}

// Loads one module file unless it was loaded before. Whether it was new.
bool LoadModuleOnce(const fs::path& path) {
    std::error_code ec;
    const std::string key = UltraCanvas::PathToUtf8(fs::weakly_canonical(path, ec));
    {
        std::lock_guard<std::mutex> lock(State().mutex);
        if (!State().loadedModules.insert(key).second) return false;
    }
    UltraIM_PluginInitFn init = LoadModule(path);
    std::lock_guard<std::mutex> lock(State().mutex);
    if (init) State().moduleInits[key] = init;
    return true;
}

// A module loaded before - in an UltraIM since shut down, whose registry went
// with it - asked to register its provider again (modules are never unloaded).
void ReinitModule(const fs::path& path) {
    std::error_code ec;
    const std::string key = UltraCanvas::PathToUtf8(fs::weakly_canonical(path, ec));
    UltraIM_PluginInitFn init = nullptr;
    {
        std::lock_guard<std::mutex> lock(State().mutex);
        auto it = State().moduleInits.find(key);
        if (it != State().moduleInits.end()) init = it->second;
    }
    if (init) init(&g_pluginHost);
}

std::string FallbackUuid() {
    std::random_device device;
    std::mt19937_64 engine((static_cast<uint64_t>(device()) << 32) ^ device());
    uint8_t bytes[16];
    for (auto& b : bytes) b = static_cast<uint8_t>(engine());
    bytes[6] = static_cast<uint8_t>((bytes[6] & 0x0F) | 0x40);
    bytes[8] = static_cast<uint8_t>((bytes[8] & 0x3F) | 0x80);
    static const char* hex = "0123456789abcdef";
    std::string out;
    for (int i = 0; i < 16; ++i) {
        if (i == 4 || i == 6 || i == 8 || i == 10) out += '-';
        out += hex[bytes[i] >> 4];
        out += hex[bytes[i] & 0x0F];
    }
    return out;
}

UltraIMSendOptions WithClientId(const UltraIMSendOptions& options) {
    UltraIMSendOptions result = options;
    if (result.clientMessageId.empty()) result.clientMessageId = UltraIM_NewClientMessageId();
    return result;
}

} // namespace

// ============================================================================
// LIFECYCLE
// ============================================================================

UltraIMResult UltraIM_Initialize(const UltraIMConfig& config) {
    std::lock_guard<std::mutex> lock(State().mutex);
    if (State().initialized) return UltraIMResult::Ok();
    State().config = config;
    State().initialized = true;
    State().usedProviders.clear();      // read again from this configuration's data folder
    State().usedRead = false;
    // Whether this application ran before (its data folder is not empty):
    // with no list of networks yet, only then are they looked for.
    {
        std::error_code ec;
        const fs::path data = config.dataDirectory.empty() ? fs::path() : UltraCanvas::PathFromUtf8(config.dataDirectory);
        State().hadData = !data.empty() && fs::is_directory(data, ec) && !fs::is_empty(data, ec);
    }
    return UltraIMResult::Ok();
}

void UltraIM_Shutdown() {
    std::vector<ProviderPtr> providers;
    {
        std::lock_guard<std::mutex> lock(State().mutex);
        if (!State().initialized) return;
        for (auto& entry : State().providers) providers.push_back(entry.second);
        State().providers.clear();
        State().subscribers.clear();
        State().outgoing.clear();
        State().initialized = false;
        ++State().generation;
    }
    for (auto& provider : providers) {
        provider->SignOut();
        provider->Shutdown();
    }
    std::lock_guard<std::mutex> lock(State().mutex);
    State().dispatcher = nullptr;
}

bool UltraIM_IsInitialized() {
    std::lock_guard<std::mutex> lock(State().mutex);
    return State().initialized;
}

const UltraIMConfig& UltraIM_GetConfig() {
    return State().config;
}

// ============================================================================
// A STORAGE FOR LARGE FILES
// ============================================================================

void UltraIM_SetFileStore(std::shared_ptr<IUltraIMFileStore> store) {
    std::lock_guard<std::mutex> lock(State().mutex);
    State().fileStore.swap(store);      // (the one before goes after the lock)
}

std::shared_ptr<IUltraIMFileStore> UltraIM_GetFileStore() {
    std::lock_guard<std::mutex> lock(State().mutex);
    return State().fileStore;
}

// ============================================================================
// PREVIEW PICTURES
// ============================================================================

void UltraIM_SetPreviewMaker(UltraIMPreviewMaker maker) {
    std::lock_guard<std::mutex> lock(State().mutex);
    State().previewMaker = std::move(maker);
}

std::string UltraIM_MakePreview(const std::string& path, const std::string& mimeType, int maxSide,
                                int& outWidth, int& outHeight) {
    outWidth = outHeight = 0;
    UltraIMPreviewMaker maker;
    std::string base;
    {
        std::lock_guard<std::mutex> lock(State().mutex);
        maker = State().previewMaker;
        base = State().config.cacheDirectory.empty() ? State().config.dataDirectory : State().config.cacheDirectory;
    }
    if (!maker || path.empty() || maxSide <= 0) return std::string();
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path dir = base.empty() ? fs::temp_directory_path(ec) / "ultraim-previews"
                                      : UltraCanvas::PathFromUtf8(base) / "previews";
    fs::create_directories(dir, ec);
    // Named by the file's path, size and time, so the same file gives the
    // same preview and a changed one a new one.
    // (The write time's count is a 128-bit integer under libc++, which
    // to_string has no overload for: through a fixed width.)
    const long long stamp = static_cast<long long>(
        fs::last_write_time(UltraCanvas::PathFromUtf8(path), ec).time_since_epoch().count());
    const unsigned long long size = static_cast<unsigned long long>(fs::file_size(UltraCanvas::PathFromUtf8(path), ec));
    std::vector<uint8_t> digest;
    const std::string key = path + "|" + std::to_string(size) + "|" + std::to_string(stamp) + "|" + std::to_string(maxSide);
    UltraCrypt_Hash(UltraCryptHashAlgorithm::SHA256, key.data(), key.size(), digest);
    const std::string out = UltraCanvas::PathToUtf8(dir / UltraCanvas::PathFromUtf8(UltraCrypt_ToHex(digest).substr(0, 32) + ".jpg"));
    {
        // Made already (the window shows our video's preview, then the
        // provider sends the same): a video's frame is not grabbed twice.
        std::lock_guard<std::mutex> lock(State().mutex);
        auto it = State().previews.find(out);
        if (it != State().previews.end() && fs::is_regular_file(UltraCanvas::PathFromUtf8(out), ec)) {
            outWidth = it->second.first;
            outHeight = it->second.second;
            return out;
        }
    }
    if (!maker(path, mimeType, maxSide, out, outWidth, outHeight) || outWidth <= 0 || outHeight <= 0) {
        fs::remove(UltraCanvas::PathFromUtf8(out), ec);
        return std::string();
    }
    std::lock_guard<std::mutex> lock(State().mutex);
    State().previews[out] = {outWidth, outHeight};
    return out;
}

// ============================================================================
// PROVIDERS
// ============================================================================

UltraIMResult UltraIM_RegisterProvider(std::shared_ptr<IUltraIMProviderPlugin> provider) {
    if (!provider) return UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "No provider");
    const std::string id = provider->GetProviderId();
    if (id.empty()) return UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "Provider has no id");

    UltraIMConfig config;
    {
        std::lock_guard<std::mutex> lock(State().mutex);
        if (!State().initialized)
            return UltraIMResult::Error(UltraIMResultCode::NotInitialized, "UltraIM is not initialized");
        if (State().providers.count(id))
            return UltraIMResult::Error(UltraIMResultCode::InvalidArgument,
                                        "Provider '" + id + "' is already registered");
        config = State().config;
    }

    UltraIMResult init = provider->Initialize(config, [](const UltraIMEvent& event) { DeliverEvent(event); });
    if (!init) return init;

    {
        std::lock_guard<std::mutex> lock(State().mutex);
        if (State().initialized && !State().providers.count(id)) {
            State().providers[id] = provider;
            return UltraIMResult::Ok();
        }
    }
    // Lost a race with another registration of the same id, or a shutdown.
    provider->Shutdown();
    return UltraIMResult::Error(UltraIMResultCode::InvalidArgument,
                                "Provider '" + id + "' could not be registered");
}

UltraIMResult UltraIM_UnregisterProvider(const std::string& providerId) {
    ProviderPtr provider;
    {
        std::lock_guard<std::mutex> lock(State().mutex);
        auto it = State().providers.find(providerId);
        if (it == State().providers.end())
            return UltraIMResult::Error(UltraIMResultCode::ProviderNotFound, "No provider '" + providerId + "'");
        provider = it->second;
        State().providers.erase(it);
        ForgetOutgoingLocked(providerId);
    }
    provider->SignOut();
    provider->Shutdown();
    return UltraIMResult::Ok();
}

int UltraIM_RefreshProviders() {
    std::string directory;
    {
        std::lock_guard<std::mutex> lock(State().mutex);
        if (!State().initialized) return 0;
        directory = State().config.pluginDirectory;
    }
    if (directory.empty()) return 0;

    std::error_code ec;
    const fs::path base = UltraCanvas::PathFromUtf8(directory);
    if (!fs::is_directory(base, ec)) return 0;

    std::vector<fs::path> candidates;
    for (fs::directory_iterator it(base, ec), end; !ec && it != end; it.increment(ec)) {
        if (it->is_regular_file(ec) && IsModuleFile(it->path())) candidates.push_back(it->path());
    }
    std::sort(candidates.begin(), candidates.end());

    g_modulesRegistered = 0;
    for (const auto& candidate : candidates) {
        if (LoadModuleOnce(candidate)) continue;
        // Loaded in an UltraIM since shut down: its provider registered again
        // (a module whose provider is here already is left alone).
        const std::string id = ProviderIdOfModule(candidate);
        if (id.empty() || !FindProvider(id)) ReinitModule(candidate);
    }
    return g_modulesRegistered;
}

std::vector<std::string> UltraIM_ListProviderModules() {
    std::string directory;
    {
        std::lock_guard<std::mutex> lock(State().mutex);
        if (!State().initialized) return {};
        directory = State().config.pluginDirectory;
    }
    std::vector<std::string> ids;
    if (directory.empty()) return ids;
    std::error_code ec;
    const fs::path base = UltraCanvas::PathFromUtf8(directory);
    for (fs::directory_iterator it(base, ec), end; !ec && it != end; it.increment(ec)) {
        if (!it->is_regular_file(ec) || !IsModuleFile(it->path())) continue;
        const std::string id = ProviderIdOfModule(it->path());
        if (!id.empty()) ids.push_back(id);
    }
    std::sort(ids.begin(), ids.end());
    ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
    return ids;
}

UltraIMResult UltraIM_LoadProvider(const std::string& providerId) {
    std::string directory;
    {
        std::lock_guard<std::mutex> lock(State().mutex);
        if (!State().initialized)
            return UltraIMResult::Error(UltraIMResultCode::NotInitialized, "UltraIM is not initialized");
        if (State().providers.count(providerId)) return UltraIMResult::Ok();
        directory = State().config.pluginDirectory;
    }
    if (!IsProviderId(providerId))
        return UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "Not a provider id: '" + providerId + "'");
    const fs::path module = directory.empty() ? fs::path() : ModuleFileFor(UltraCanvas::PathFromUtf8(directory), providerId);
    if (module.empty())
        return UltraIMResult::Error(UltraIMResultCode::ProviderNotFound,
                                    "No module for '" + providerId + "' (ultraim_" + providerId + ")");
    if (!LoadModuleOnce(module)) ReinitModule(module);
    if (FindProvider(providerId)) return UltraIMResult::Ok();
    return UltraIMResult::Error(UltraIMResultCode::ProviderNotFound,
                                "The module ultraim_" + providerId + " did not register '" + providerId + "'");
}

std::vector<std::string> UltraIM_GetUsedProviders() {
    std::lock_guard<std::mutex> lock(State().mutex);
    if (!State().initialized) return {};
    ReadUsedProvidersLocked();
    return std::vector<std::string>(State().usedProviders.begin(), State().usedProviders.end());
}

int UltraIM_LoadUsedProviders() {
    bool listed = false;
    std::vector<std::string> ids;
    {
        std::lock_guard<std::mutex> lock(State().mutex);
        if (!State().initialized) return 0;
        if (State().config.dataDirectory.empty()) return 0;
        listed = ReadUsedProvidersLocked();
        ids.assign(State().usedProviders.begin(), State().usedProviders.end());
    }
    int loaded = 0;
    if (!listed) {
        // A first start: nothing in use, nothing to look for - the list
        // begins empty.
        std::lock_guard<std::mutex> lock(State().mutex);
        if (!State().hadData) {
            WriteUsedProvidersLocked();
            return 0;
        }
    }
    if (listed) {
        for (const std::string& id : ids) {
            if (FindProvider(id)) continue;
            if (UltraIM_LoadProvider(id)) ++loaded;
        }
        return loaded;
    }
    // No list yet, in a data folder used before (the first start since UltraIM
    // kept one): every module once,
    // and the networks with a sign-in kept are the ones in use from now on -
    // an update signs no one out.
    loaded = UltraIM_RefreshProviders();
    // (Asked outside the lock: a provider may call back into UltraIM.)
    std::vector<std::string> kept;
    for (const auto& provider : AllProviders()) {
        if (provider->HasStoredSession()) kept.push_back(provider->GetProviderId());
    }
    std::lock_guard<std::mutex> lock(State().mutex);
    for (const std::string& id : kept) {
        if (IsProviderId(id)) State().usedProviders.insert(id);
    }
    WriteUsedProvidersLocked();
    return loaded;
}

std::vector<UltraIMProviderInfo> UltraIM_ListProviders() {
    std::vector<UltraIMProviderInfo> result;
    for (const auto& provider : AllProviders()) result.push_back(DescribeProvider(*provider));
    return result;
}

bool UltraIM_GetProviderInfo(const std::string& providerId, UltraIMProviderInfo& outInfo) {
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) return false;
    outInfo = DescribeProvider(*provider);
    return true;
}

bool UltraIM_HasProvider(const std::string& providerId) {
    return FindProvider(providerId) != nullptr;
}

// ============================================================================
// EVENTS
// ============================================================================

void UltraIM_SetEventDispatcher(UltraIMDispatcher dispatcher) {
    std::lock_guard<std::mutex> lock(State().mutex);
    State().dispatcher = std::move(dispatcher);
}

UltraIMSubscriptionId UltraIM_Subscribe(UltraIMEventCallback onEvent) {
    if (!onEvent) return 0;
    std::lock_guard<std::mutex> lock(State().mutex);
    if (!State().initialized) return 0;
    const UltraIMSubscriptionId id = State().nextSubscriptionId++;
    State().subscribers[id] = std::make_shared<UltraIMEventCallback>(std::move(onEvent));
    return id;
}

void UltraIM_Unsubscribe(UltraIMSubscriptionId subscriptionId) {
    std::lock_guard<std::mutex> lock(State().mutex);
    State().subscribers.erase(subscriptionId);
}

// ============================================================================
// SESSIONS
// ============================================================================

void UltraIM_SignIn(const std::string& providerId,
                    const UltraIMCredentials& credentials,
                    UltraIMResultCallback onResult) {
    auto callback = Redispatch<UltraIMResult>(std::move(onResult));
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) {
        if (callback) callback(NotFound(providerId));
        return;
    }
    provider->SignIn(credentials, callback ? callback : [](const UltraIMResult&) {});
}

void UltraIM_ResendAuthCode(const std::string& providerId, UltraIMResultCallback onResult) {
    auto callback = Redispatch<UltraIMResult>(std::move(onResult));
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) {
        if (callback) callback(NotFound(providerId));
        return;
    }
    provider->ResendAuthCode(callback ? callback : [](const UltraIMResult&) {});
}

void UltraIM_SignOut(const std::string& providerId) {
    if (ProviderPtr provider = FindProvider(providerId)) provider->SignOut();
    {
        std::lock_guard<std::mutex> lock(State().mutex);
        ForgetOutgoingLocked(providerId);
    }
    // Signed out of on purpose: no longer loaded at start.
    NoteProviderUsed(providerId, false);
}

UltraIMConnectionState UltraIM_GetConnectionState(const std::string& providerId) {
    ProviderPtr provider = FindProvider(providerId);
    return provider ? provider->GetConnectionState() : UltraIMConnectionState::Disconnected;
}

// ============================================================================
// DATA
// ============================================================================

// Whether a provider can list its chats now: a connected one - and, from the
// moment it signs in, one whose messages go from device to device: no server
// keeps them, so the chats are here whether or not it is reached.
static bool ListsChatsNow(const IUltraIMProviderPlugin& provider) {
    const UltraIMConnectionState state = provider.GetConnectionState();
    if (state == UltraIMConnectionState::Connected) return true;
    return state != UltraIMConnectionState::Disconnected &&
           UltraIM_HasCapability(provider.GetCapabilities(), UltraIMCapabilityFlags::PeerToPeer);
}

void UltraIM_FetchConversations(UltraIMConversationsCallback onResult) {
    auto callback = Redispatch<UltraIMResult, std::vector<UltraIMConversation>>(std::move(onResult));
    if (!callback) return;

    std::vector<ProviderPtr> connected;
    for (const auto& provider : AllProviders()) {
        if (ListsChatsNow(*provider)) connected.push_back(provider);
    }
    if (connected.empty()) {
        callback(UltraIMResult::Ok(), {});
        return;
    }

    struct Merge {
        std::mutex mutex;
        size_t remaining = 0;
        std::vector<UltraIMConversation> conversations;
        std::string errors;
    };
    auto merge = std::make_shared<Merge>();
    merge->remaining = connected.size();

    for (const auto& provider : connected) {
        const std::string id = provider->GetProviderId();
        provider->FetchConversations([merge, callback, id](const UltraIMResult& result,
                                                           const std::vector<UltraIMConversation>& batch) {
            bool last = false;
            {
                std::lock_guard<std::mutex> lock(merge->mutex);
                if (merge->remaining == 0) return;     // a provider answered twice
                if (result) {
                    merge->conversations.insert(merge->conversations.end(), batch.begin(), batch.end());
                } else {
                    if (!merge->errors.empty()) merge->errors += "; ";
                    merge->errors += id + ": " + result.message;
                }
                last = (--merge->remaining == 0);
            }
            if (!last) return;
            std::sort(merge->conversations.begin(), merge->conversations.end(),
                      [](const UltraIMConversation& a, const UltraIMConversation& b) {
                          return a.lastMessageTimeMs > b.lastMessageTimeMs;
                      });
            UltraIMResult summary = UltraIMResult::Ok();
            summary.message = merge->errors;
            callback(summary, merge->conversations);
        });
    }
}

void UltraIM_FetchMessages(const std::string& providerId,
                           const std::string& conversationId,
                           const std::string& beforeMessageId,
                           int limit,
                           UltraIMMessagesCallback onResult) {
    UltraIMMessagesCallback answer;
    if (onResult) {
        answer = [providerId, onResult](const UltraIMResult& result, const std::vector<UltraIMMessage>& messages) {
            std::vector<UltraIMMessage> shown = messages;
            for (UltraIMMessage& message : shown) ShowNewestWords(providerId, message);
            onResult(result, shown);
        };
    }
    auto callback = Redispatch<UltraIMResult, std::vector<UltraIMMessage>>(std::move(answer));
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) {
        if (callback) callback(NotFound(providerId), {});
        return;
    }
    provider->FetchMessages(conversationId, beforeMessageId, limit,
                            callback ? callback : [](const UltraIMResult&, const std::vector<UltraIMMessage>&) {});
}

void UltraIM_SearchMessages(const std::string& providerId, const UltraIMMessageSearch& search,
                            UltraIMSearchCallback onResult) {
    auto callback = Redispatch<UltraIMResult, UltraIMSearchPage>(std::move(onResult));
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) {
        if (callback) callback(NotFound(providerId), UltraIMSearchPage());
        return;
    }
    provider->SearchMessages(search, callback ? callback : [](const UltraIMResult&, const UltraIMSearchPage&) {});
}

void UltraIM_FetchContacts(const std::string& providerId, UltraIMContactsCallback onResult) {
    auto callback = Redispatch<UltraIMResult, std::vector<UltraIMContact>>(std::move(onResult));
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) {
        if (callback) callback(NotFound(providerId), {});
        return;
    }
    provider->FetchContacts(callback ? callback : [](const UltraIMResult&, const std::vector<UltraIMContact>&) {});
}

void UltraIM_FetchNearbyContacts(const std::string& providerId, UltraIMContactsCallback onResult) {
    auto callback = Redispatch<UltraIMResult, std::vector<UltraIMContact>>(std::move(onResult));
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) {
        if (callback) callback(NotFound(providerId), {});
        return;
    }
    provider->FetchNearbyContacts(callback ? callback
                                           : [](const UltraIMResult&, const std::vector<UltraIMContact>&) {});
}

void UltraIM_ExportEncryptionKeys(const std::string& providerId, const std::string& passphrase,
                                  UltraIMKeyExportCallback onResult) {
    auto callback = Redispatch<UltraIMResult, std::string>(std::move(onResult));
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) {
        if (callback) callback(NotFound(providerId), std::string());
        return;
    }
    provider->ExportEncryptionKeys(passphrase, callback ? callback : [](const UltraIMResult&, const std::string&) {});
}

void UltraIM_ImportEncryptionKeys(const std::string& providerId, const std::string& data,
                                  const std::string& passphrase, UltraIMKeyImportCallback onResult) {
    // Redispatch hands its values on by const reference.
    std::function<void(const UltraIMResult&, const int&)> byRef;
    if (onResult) byRef = [onResult](const UltraIMResult& r, const int& imported) { onResult(r, imported); };
    auto callback = Redispatch<UltraIMResult, int>(std::move(byRef));
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) {
        if (callback) callback(NotFound(providerId), 0);
        return;
    }
    provider->ImportEncryptionKeys(data, passphrase, callback ? callback : [](const UltraIMResult&, int) {});
}

void UltraIM_AddContact(const std::string& providerId, const std::string& address,
                        UltraIMConversationCallback onResult) {
    auto callback = Redispatch<UltraIMResult, UltraIMConversation>(std::move(onResult));
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) {
        if (callback) callback(NotFound(providerId), {});
        return;
    }
    provider->AddContact(address, callback ? callback : [](const UltraIMResult&, const UltraIMConversation&) {});
}

void UltraIM_CreateGroup(const std::string& providerId, const std::string& title,
                         const std::vector<std::string>& memberIds,
                         UltraIMConversationCallback onResult) {
    auto callback = Redispatch<UltraIMResult, UltraIMConversation>(std::move(onResult));
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) {
        if (callback) callback(NotFound(providerId), {});
        return;
    }
    provider->CreateGroup(title, memberIds,
                          callback ? callback : [](const UltraIMResult&, const UltraIMConversation&) {});
}

void UltraIM_RenameGroup(const std::string& providerId, const std::string& conversationId,
                         const std::string& title, UltraIMConversationCallback onResult) {
    auto callback = Redispatch<UltraIMResult, UltraIMConversation>(std::move(onResult));
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) {
        if (callback) callback(NotFound(providerId), {});
        return;
    }
    if (conversationId.empty() || title.empty()) {
        if (callback) callback(UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "Empty conversation or name"), {});
        return;
    }
    provider->RenameGroup(conversationId, title,
                          callback ? callback : [](const UltraIMResult&, const UltraIMConversation&) {});
}

void UltraIM_AddGroupMembers(const std::string& providerId, const std::string& conversationId,
                             const std::vector<std::string>& memberIds, UltraIMConversationCallback onResult) {
    auto callback = Redispatch<UltraIMResult, UltraIMConversation>(std::move(onResult));
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) {
        if (callback) callback(NotFound(providerId), {});
        return;
    }
    if (conversationId.empty() || memberIds.empty()) {
        if (callback) callback(UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "No one to add"), {});
        return;
    }
    provider->AddGroupMembers(conversationId, memberIds,
                              callback ? callback : [](const UltraIMResult&, const UltraIMConversation&) {});
}

void UltraIM_RemoveGroupMember(const std::string& providerId, const std::string& conversationId,
                               const std::string& memberId, UltraIMResultCallback onResult) {
    auto callback = Redispatch<UltraIMResult>(std::move(onResult));
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) {
        if (callback) callback(NotFound(providerId));
        return;
    }
    if (conversationId.empty() || memberId.empty()) {
        if (callback) callback(UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "Empty conversation or member"));
        return;
    }
    provider->RemoveGroupMember(conversationId, memberId, callback ? callback : [](const UltraIMResult&) {});
}

void UltraIM_LeaveConversation(const std::string& providerId, const std::string& conversationId,
                               UltraIMResultCallback onResult) {
    auto callback = Redispatch<UltraIMResult>(std::move(onResult));
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) {
        if (callback) callback(NotFound(providerId));
        return;
    }
    if (conversationId.empty()) {
        if (callback) callback(UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "Empty conversation"));
        return;
    }
    provider->LeaveConversation(conversationId, callback ? callback : [](const UltraIMResult&) {});
}

void UltraIM_FetchPublicGroups(const std::string& providerId, const std::string& query,
                               UltraIMPublicGroupsCallback onResult) {
    auto callback = Redispatch<UltraIMResult, std::vector<UltraIMPublicGroup>>(std::move(onResult));
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) {
        if (callback) callback(NotFound(providerId), {});
        return;
    }
    provider->FetchPublicGroups(query, callback ? callback
                                                : [](const UltraIMResult&, const std::vector<UltraIMPublicGroup>&) {});
}

void UltraIM_JoinGroup(const std::string& providerId, const std::string& conversationId,
                       UltraIMConversationCallback onResult) {
    auto callback = Redispatch<UltraIMResult, UltraIMConversation>(std::move(onResult));
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) {
        if (callback) callback(NotFound(providerId), {});
        return;
    }
    if (conversationId.empty()) {
        if (callback) callback(UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "Empty conversation"), {});
        return;
    }
    provider->JoinGroup(conversationId, callback ? callback : [](const UltraIMResult&, const UltraIMConversation&) {});
}

void UltraIM_SetGroupPublic(const std::string& providerId, const std::string& conversationId, bool isPublic,
                            UltraIMConversationCallback onResult) {
    auto callback = Redispatch<UltraIMResult, UltraIMConversation>(std::move(onResult));
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) {
        if (callback) callback(NotFound(providerId), {});
        return;
    }
    if (conversationId.empty()) {
        if (callback) callback(UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "Empty conversation"), {});
        return;
    }
    provider->SetGroupPublic(conversationId, isPublic,
                             callback ? callback : [](const UltraIMResult&, const UltraIMConversation&) {});
}

void UltraIM_SetGroupDescription(const std::string& providerId, const std::string& conversationId,
                                 const std::string& description, UltraIMConversationCallback onResult) {
    auto callback = Redispatch<UltraIMResult, UltraIMConversation>(std::move(onResult));
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) {
        if (callback) callback(NotFound(providerId), {});
        return;
    }
    if (conversationId.empty()) {
        if (callback) callback(UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "Empty conversation"), {});
        return;
    }
    provider->SetGroupDescription(conversationId, description,
                                  callback ? callback : [](const UltraIMResult&, const UltraIMConversation&) {});
}

namespace {
// Block and unblock: the same checks, one call apart.
void ForwardMemberCall(const std::string& providerId, const std::string& conversationId, const std::string& memberId,
                       UltraIMResultCallback onResult,
                       void (IUltraIMProviderPlugin::*call)(const std::string&, const std::string&, UltraIMResultCallback)) {
    auto callback = Redispatch<UltraIMResult>(std::move(onResult));
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) {
        if (callback) callback(NotFound(providerId));
        return;
    }
    if (conversationId.empty() || memberId.empty()) {
        if (callback) callback(UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "Empty conversation or member"));
        return;
    }
    ((*provider).*call)(conversationId, memberId, callback ? callback : [](const UltraIMResult&) {});
}
} // namespace

void UltraIM_BlockGroupMember(const std::string& providerId, const std::string& conversationId,
                              const std::string& memberId, UltraIMResultCallback onResult) {
    ForwardMemberCall(providerId, conversationId, memberId, std::move(onResult), &IUltraIMProviderPlugin::BlockGroupMember);
}

void UltraIM_UnblockGroupMember(const std::string& providerId, const std::string& conversationId,
                                const std::string& memberId, UltraIMResultCallback onResult) {
    ForwardMemberCall(providerId, conversationId, memberId, std::move(onResult),
                      &IUltraIMProviderPlugin::UnblockGroupMember);
}

void UltraIM_FetchBlockedMembers(const std::string& providerId, const std::string& conversationId,
                                 UltraIMContactsCallback onResult) {
    auto callback = Redispatch<UltraIMResult, std::vector<UltraIMContact>>(std::move(onResult));
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) {
        if (callback) callback(NotFound(providerId), {});
        return;
    }
    provider->FetchBlockedMembers(conversationId,
                                  callback ? callback : [](const UltraIMResult&, const std::vector<UltraIMContact>&) {});
}

namespace {
// Accept, block and unblock: about one conversation or one person.
void ForwardPersonCall(const std::string& providerId, const std::string& id, UltraIMResultCallback onResult,
                       void (IUltraIMProviderPlugin::*call)(const std::string&, UltraIMResultCallback)) {
    auto callback = Redispatch<UltraIMResult>(std::move(onResult));
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) {
        if (callback) callback(NotFound(providerId));
        return;
    }
    if (id.empty()) {
        if (callback) callback(UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "Nobody named"));
        return;
    }
    ((*provider).*call)(id, callback ? callback : [](const UltraIMResult&) {});
}
} // namespace

void UltraIM_AcceptRequest(const std::string& providerId, const std::string& conversationId,
                           UltraIMResultCallback onResult) {
    ForwardPersonCall(providerId, conversationId, std::move(onResult), &IUltraIMProviderPlugin::AcceptRequest);
}

void UltraIM_BlockContact(const std::string& providerId, const std::string& contactId,
                          UltraIMResultCallback onResult) {
    ForwardPersonCall(providerId, contactId, std::move(onResult), &IUltraIMProviderPlugin::BlockContact);
}

void UltraIM_UnblockContact(const std::string& providerId, const std::string& contactId,
                            UltraIMResultCallback onResult) {
    ForwardPersonCall(providerId, contactId, std::move(onResult), &IUltraIMProviderPlugin::UnblockContact);
}

void UltraIM_FetchBlockedContacts(const std::string& providerId, UltraIMContactsCallback onResult) {
    auto callback = Redispatch<UltraIMResult, std::vector<UltraIMContact>>(std::move(onResult));
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) {
        if (callback) callback(NotFound(providerId), {});
        return;
    }
    provider->FetchBlockedContacts(callback ? callback
                                            : [](const UltraIMResult&, const std::vector<UltraIMContact>&) {});
}

void UltraIM_FetchSecurityCode(const std::string& providerId, const std::string& contactId,
                               UltraIMSecurityCodeCallback onResult) {
    auto callback = Redispatch<UltraIMResult, UltraIMSecurityCode>(std::move(onResult));
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) {
        if (callback) callback(NotFound(providerId), {});
        return;
    }
    provider->FetchSecurityCode(contactId,
                                callback ? callback : [](const UltraIMResult&, const UltraIMSecurityCode&) {});
}

void UltraIM_SetContactVerified(const std::string& providerId, const std::string& contactId, bool verified,
                                UltraIMResultCallback onResult) {
    auto callback = Redispatch<UltraIMResult>(std::move(onResult));
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) {
        if (callback) callback(NotFound(providerId));
        return;
    }
    provider->SetContactVerified(contactId, verified, callback ? callback : [](const UltraIMResult&) {});
}

// ============================================================================
// SENDING
// ============================================================================

UltraIMResult UltraIM_SendText(const std::string& providerId, const std::string& conversationId,
                               const std::string& text, const UltraIMSendOptions& options) {
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) return NotFound(providerId);
    if (conversationId.empty() || text.empty())
        return UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "Empty conversation or text");
    const UltraIMSendOptions sent = WithClientId(options);
    const std::string words =
        BeginOutgoing(*provider, providerId, conversationId, sent.clientMessageId, UltraIMMessageType::Text, text);
    return EndOutgoing(provider, providerId, sent.clientMessageId, provider->SendText(conversationId, words, sent));
}

UltraIMResult UltraIM_SendFile(const std::string& providerId, const std::string& conversationId,
                               const std::string& localPath, const UltraIMSendOptions& options) {
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) return NotFound(providerId);
    const UltraIMSendOptions sent = WithClientId(options);
    BeginOutgoing(*provider, providerId, conversationId, sent.clientMessageId, UltraIMMessageType::File, std::string());
    return EndOutgoing(provider, providerId, sent.clientMessageId, provider->SendFile(conversationId, localPath, sent));
}

UltraIMResult UltraIM_SendImage(const std::string& providerId, const std::string& conversationId,
                                const std::string& localPath, const std::string& caption,
                                const UltraIMSendOptions& options) {
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) return NotFound(providerId);
    const UltraIMSendOptions sent = WithClientId(options);
    const std::string words =
        BeginOutgoing(*provider, providerId, conversationId, sent.clientMessageId, UltraIMMessageType::Image, caption);
    return EndOutgoing(provider, providerId, sent.clientMessageId,
                       provider->SendImage(conversationId, localPath, words, sent));
}

UltraIMResult UltraIM_SendVideo(const std::string& providerId, const std::string& conversationId,
                                const std::string& localPath, const std::string& caption,
                                const UltraIMSendOptions& options) {
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) return NotFound(providerId);
    const UltraIMSendOptions sent = WithClientId(options);
    const std::string words =
        BeginOutgoing(*provider, providerId, conversationId, sent.clientMessageId, UltraIMMessageType::Video, caption);
    return EndOutgoing(provider, providerId, sent.clientMessageId,
                       provider->SendVideo(conversationId, localPath, words, sent));
}

UltraIMResult UltraIM_SendSticker(const std::string& providerId, const std::string& conversationId,
                                  const std::string& packId, const std::string& stickerId,
                                  const UltraIMSendOptions& options) {
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) return NotFound(providerId);
    return provider->SendSticker(conversationId, packId, stickerId, WithClientId(options));
}

UltraIMResult UltraIM_SendVoiceNote(const std::string& providerId, const std::string& conversationId,
                                    const std::string& localPath, const UltraIMSendOptions& options) {
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) return NotFound(providerId);
    const UltraIMSendOptions sent = WithClientId(options);
    BeginOutgoing(*provider, providerId, conversationId, sent.clientMessageId, UltraIMMessageType::Audio, std::string());
    return EndOutgoing(provider, providerId, sent.clientMessageId,
                       provider->SendVoiceNote(conversationId, localPath, sent));
}

void UltraIM_DownloadAttachment(const std::string& providerId, const std::string& conversationId,
                                const std::string& messageId, UltraIMAttachmentCallback onResult) {
    auto callback = Redispatch<UltraIMResult, UltraIMAttachment>(std::move(onResult));
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) {
        if (callback) callback(NotFound(providerId), UltraIMAttachment());
        return;
    }
    provider->DownloadAttachment(conversationId, messageId,
                                 callback ? callback : [](const UltraIMResult&, const UltraIMAttachment&) {});
}

UltraIMResult UltraIM_DeleteMessage(const std::string& providerId, const std::string& conversationId,
                                    const std::string& messageId, UltraIMDeleteScope scope) {
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) return NotFound(providerId);
    return provider->DeleteMessage(conversationId, messageId, scope);
}

UltraIMDeleteChoices UltraIM_GetDeleteChoices(const std::string& providerId, const std::string& conversationId,
                                              const std::string& messageId) {
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) return UltraIMDeleteChoices();
    return provider->GetDeleteChoices(conversationId, messageId);
}

UltraIMResult UltraIM_EditMessage(const std::string& providerId, const std::string& conversationId,
                                  const std::string& messageId, const std::string& newText) {
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) return NotFound(providerId);
    std::string id = messageId;
    if (TakesEdits(*provider)) {
        const UltraIMEditSupport support = provider->GetEditSupport();
        std::lock_guard<std::mutex> lock(State().mutex);
        if (OutgoingMessage* message = FindOutgoingLocked(providerId, messageId)) {
            if (IsBlank(newText) && message->type == UltraIMMessageType::Text)
                return UltraIMResult::Error(UltraIMResultCode::InvalidArgument,
                                            "A text cannot be empty - delete it instead");
            if (!message->isSettled) {
                if (!CanChangeBeforeSent(*message, support))
                    return UltraIMResult::Error(UltraIMResultCode::PermissionDenied,
                                                "The words have gone out with the file already");
                ChangeWordsLocked(*message, newText);
                return UltraIMResult::Ok();
            }
            ChangeWordsLocked(*message, newText);
            message->sentWords = newText;
            message->keepUntil = std::chrono::steady_clock::now() + kKeepSettled;
            if (!message->networkId.empty()) id = message->networkId;
        }
    }
    const UltraIMResult result = provider->EditMessage(conversationId, id, newText);
    if (!result) {
        // The old words stand: no copy that has them is to be changed.
        std::lock_guard<std::mutex> lock(State().mutex);
        if (OutgoingMessage* message = FindOutgoingLocked(providerId, id)) {
            if (message->isSettled) message->outdated.clear();
        }
    }
    return result;
}

bool UltraIM_CanEditMessage(const std::string& providerId, const UltraIMMessage& message) {
    if (!message.isOwn || message.deliveryStatus == UltraIMDeliveryStatus::Failed) return false;
    if (message.type == UltraIMMessageType::SystemEvent || message.type == UltraIMMessageType::Sticker) return false;
    // A picture or a video can be given words it did not have; a file or a
    // recording has a caption to change only where it came with one.
    if ((message.type == UltraIMMessageType::File || message.type == UltraIMMessageType::Audio) && message.text.empty())
        return false;
    ProviderPtr provider = FindProvider(providerId);
    if (!provider || !TakesEdits(*provider)) return false;
    const UltraIMEditSupport support = provider->GetEditSupport();
    if (message.deliveryStatus == UltraIMDeliveryStatus::Sending && !support.beforeSent) {
        // One not followed (it was sent before this start) has nowhere to
        // keep its new words.
        std::lock_guard<std::mutex> lock(State().mutex);
        const OutgoingMessage* followed = FindOutgoingLocked(providerId, message);
        return followed && (followed->isSettled ? message.type == UltraIMMessageType::Text || support.captions
                                                : CanChangeBeforeSent(*followed, support));
    }
    return message.type == UltraIMMessageType::Text || support.captions;
}

void UltraIM_AnnounceMessage(const std::string& providerId, const UltraIMMessage& message) {
    if (message.clientMessageId.empty() || message.conversationId.empty()) return;
    ProviderPtr provider = FindProvider(providerId);
    if (!provider || !TakesEdits(*provider)) return;
    OutgoingMessage announced;
    announced.conversationId = message.conversationId;
    announced.type = message.type;
    announced.words = announced.sentWords = message.text;
    std::lock_guard<std::mutex> lock(State().mutex);
    State().outgoing[{providerId, message.clientMessageId}] = std::move(announced);
}

std::string UltraIM_WordsToSend(const std::string& providerId, const std::string& clientMessageId,
                                const std::string& words) {
    std::lock_guard<std::mutex> lock(State().mutex);
    const auto it = State().outgoing.find({providerId, clientMessageId});
    if (it == State().outgoing.end() || it->second.isSettled) return words;
    it->second.sentWords = it->second.words;
    it->second.isTaken = true;
    return it->second.words;
}

void UltraIM_SetReaction(const std::string& providerId, const std::string& conversationId,
                         const std::string& messageId, const std::string& emoji, bool chosen,
                         UltraIMResultCallback onResult) {
    auto callback = Redispatch<UltraIMResult>(std::move(onResult));
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) {
        if (callback) callback(NotFound(providerId));
        return;
    }
    provider->SetReaction(conversationId, messageId, emoji, chosen, callback ? callback : [](const UltraIMResult&) {});
}

void UltraIM_FetchReactionChoices(const std::string& providerId, const std::string& conversationId,
                                  const std::string& messageId, UltraIMReactionsCallback onResult) {
    auto callback = Redispatch<UltraIMResult, std::vector<std::string>>(std::move(onResult));
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) {
        if (callback) callback(NotFound(providerId), {});
        return;
    }
    provider->FetchReactionChoices(conversationId, messageId,
                                   callback ? callback : [](const UltraIMResult&, const std::vector<std::string>&) {});
}

void UltraIM_Report(const std::string& providerId, const std::string& conversationId,
                    const std::vector<std::string>& messageIds, const std::string& optionId,
                    const std::string& text, UltraIMReportCallback onResult) {
    auto callback = Redispatch<UltraIMResult, UltraIMReportState>(std::move(onResult));
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) {
        if (callback) callback(NotFound(providerId), {});
        return;
    }
    provider->Report(conversationId, messageIds, optionId, text,
                     callback ? callback : [](const UltraIMResult&, const UltraIMReportState&) {});
}

UltraIMResult UltraIM_MarkRead(const std::string& providerId, const std::string& conversationId,
                               const std::string& upToMessageId) {
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) return NotFound(providerId);
    return provider->MarkRead(conversationId, upToMessageId);
}

UltraIMResult UltraIM_SetTyping(const std::string& providerId, const std::string& conversationId,
                                bool isTyping) {
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) return NotFound(providerId);
    return provider->SetTyping(conversationId, isTyping);
}

void UltraIM_FetchStickerPacks(const std::string& providerId, UltraIMStickerPacksCallback onResult) {
    auto callback = Redispatch<UltraIMResult, std::vector<UltraIMStickerPack>>(std::move(onResult));
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) {
        if (callback) callback(NotFound(providerId), {});
        return;
    }
    provider->FetchStickerPacks(callback ? callback
                                         : [](const UltraIMResult&, const std::vector<UltraIMStickerPack>&) {});
}

// ============================================================================
// CALLS
// ============================================================================

bool UltraIM_CanCall(const std::string& providerId, const std::string& conversationId, bool video) {
    ProviderPtr provider = FindProvider(providerId);
    return provider && provider->CanCall(conversationId, video);
}

UltraIMResult UltraIM_StartCall(const std::string& providerId, const std::string& conversationId,
                                bool video, std::string& outCallId) {
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) return NotFound(providerId);
    if (!provider->CanCall(conversationId, video))
        return UltraIMResult::Error(UltraIMResultCode::CapabilityMissing,
                                    "Calls are not available in this conversation");
    return provider->StartCall(conversationId, video, outCallId);
}

UltraIMResult UltraIM_AcceptCall(const std::string& providerId, const std::string& callId, bool video) {
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) return NotFound(providerId);
    return provider->AcceptCall(callId, video);
}

UltraIMResult UltraIM_EndCall(const std::string& providerId, const std::string& callId) {
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) return NotFound(providerId);
    return provider->EndCall(callId);
}

UltraIMResult UltraIM_SetCallMuted(const std::string& providerId, const std::string& callId, bool muted) {
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) return NotFound(providerId);
    return provider->SetCallMuted(callId, muted);
}

UltraIMResult UltraIM_SetCallCamera(const std::string& providerId, const std::string& callId, bool on) {
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) return NotFound(providerId);
    return provider->SetCallCamera(callId, on);
}

UltraIMResult UltraIM_SetCallVideoSinks(const std::string& providerId, const std::string& callId,
                                        UltraIMVideoFrameCallback remote, UltraIMVideoFrameCallback local) {
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) return NotFound(providerId);
    return provider->SetCallVideoSinks(callId, std::move(remote), std::move(local));
}

bool UltraIM_CanShareScreen(const std::string& providerId, const std::string& callId) {
    ProviderPtr provider = FindProvider(providerId);
    return provider && provider->CanShareScreen(callId);
}

UltraIMResult UltraIM_SetCallScreenShare(const std::string& providerId, const std::string& callId, bool on,
                                         int width, int height) {
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) return NotFound(providerId);
    return provider->SetCallScreenShare(callId, on, width, height);
}

UltraIMResult UltraIM_SendCallScreenFrame(const std::string& providerId, const std::string& callId,
                                          const uint8_t* rgba, int width, int height) {
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) return NotFound(providerId);
    return provider->SendCallScreenFrame(callId, rgba, width, height);
}

// ============================================================================
// SHARED CREDENTIALS
// ============================================================================

void UltraIM_FetchSharedCredentials(const std::string& providerId, const std::string& forProviderId,
                                    UltraIMSharedCredentialsCallback onResult) {
    auto callback = Redispatch<UltraIMResult, UltraIMCredentials>(std::move(onResult));
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) {
        if (callback) callback(NotFound(providerId), UltraIMCredentials());
        return;
    }
    provider->FetchSharedCredentials(forProviderId,
                                     callback ? callback : [](const UltraIMResult&, const UltraIMCredentials&) {});
}

void UltraIM_FetchAccountProfile(const std::string& providerId, UltraIMAccountProfileCallback onResult) {
    auto callback = Redispatch<UltraIMResult, UltraIMAccountProfile>(std::move(onResult));
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) {
        if (callback) callback(NotFound(providerId), UltraIMAccountProfile());
        return;
    }
    provider->FetchAccountProfile(callback ? callback : [](const UltraIMResult&, const UltraIMAccountProfile&) {});
}

void UltraIM_UpdateAccountProfile(const std::string& providerId, const UltraIMAccountProfile& profile,
                                  UltraIMResultCallback onResult) {
    auto callback = Redispatch<UltraIMResult>(std::move(onResult));
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) {
        if (callback) callback(NotFound(providerId));
        return;
    }
    provider->UpdateAccountProfile(profile, callback ? callback : [](const UltraIMResult&) {});
}

UltraIMSignInProtection UltraIM_GetSignInProtection(const std::string& providerId) {
    ProviderPtr provider = FindProvider(providerId);
    return provider ? provider->GetSignInProtection() : UltraIMSignInProtection::DeviceKey;
}

UltraIMResult UltraIM_StartAuthenticatorSetup(const std::string& providerId, std::string& outOtpAuthUri) {
    outOtpAuthUri.clear();
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) return NotFound(providerId);
    return provider->StartAuthenticatorSetup(outOtpAuthUri);
}

void UltraIM_SetSignInProtection(const std::string& providerId, const UltraIMProtectionChange& change,
                                 UltraIMResultCallback onResult) {
    auto callback = Redispatch<UltraIMResult>(std::move(onResult));
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) {
        if (callback) callback(NotFound(providerId));
        return;
    }
    provider->SetSignInProtection(change, callback ? callback : [](const UltraIMResult&) {});
}

namespace {
template <typename Call>
void ForwardResult(const std::string& providerId, UltraIMResultCallback onResult, Call call) {
    auto callback = Redispatch<UltraIMResult>(std::move(onResult));
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) {
        if (callback) callback(NotFound(providerId));
        return;
    }
    call(*provider, callback ? callback : [](const UltraIMResult&) {});
}
} // namespace

void UltraIM_VerifyContact(const std::string& providerId, UltraIMContactChannel channel, const std::string& code,
                           UltraIMResultCallback onResult) {
    ForwardResult(providerId, std::move(onResult), [&](IUltraIMProviderPlugin& p, UltraIMResultCallback cb) {
        p.VerifyContact(channel, code, std::move(cb));
    });
}

void UltraIM_ResendContactCode(const std::string& providerId, UltraIMContactChannel channel,
                               UltraIMResultCallback onResult) {
    ForwardResult(providerId, std::move(onResult), [&](IUltraIMProviderPlugin& p, UltraIMResultCallback cb) {
        p.ResendContactCode(channel, std::move(cb));
    });
}

void UltraIM_SetRecoveryEnabled(const std::string& providerId, bool enabled, UltraIMResultCallback onResult) {
    ForwardResult(providerId, std::move(onResult), [&](IUltraIMProviderPlugin& p, UltraIMResultCallback cb) {
        p.SetRecoveryEnabled(enabled, std::move(cb));
    });
}

void UltraIM_SetLastSeenShared(const std::string& providerId, bool shared, UltraIMResultCallback onResult) {
    ForwardResult(providerId, std::move(onResult), [&](IUltraIMProviderPlugin& p, UltraIMResultCallback cb) {
        p.SetLastSeenShared(shared, std::move(cb));
    });
}

void UltraIM_StartRecovery(const std::string& providerId, const std::string& server, const std::string& address,
                           UltraIMRecoveryChallengeCallback onResult) {
    auto callback = Redispatch<UltraIMResult, UltraIMRecoveryChallenge>(std::move(onResult));
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) {
        if (callback) callback(NotFound(providerId), UltraIMRecoveryChallenge());
        return;
    }
    provider->StartRecovery(server, address,
                            callback ? callback : [](const UltraIMResult&, const UltraIMRecoveryChallenge&) {});
}

void UltraIM_FinishRecovery(const std::string& providerId, const UltraIMRecoveryAnswer& answer,
                            UltraIMResultCallback onResult) {
    ForwardResult(providerId, std::move(onResult), [&](IUltraIMProviderPlugin& p, UltraIMResultCallback cb) {
        p.FinishRecovery(answer, std::move(cb));
    });
}

void UltraIM_ShowPlanPass(const std::string& providerId, const std::string& pass, UltraIMResultCallback onResult) {
    ForwardResult(providerId, std::move(onResult), [&](IUltraIMProviderPlugin& p, UltraIMResultCallback cb) {
        p.ShowPlanPass(pass, std::move(cb));
    });
}

void UltraIM_StopRecovery(const std::string& providerId, UltraIMResultCallback onResult) {
    ForwardResult(providerId, std::move(onResult), [&](IUltraIMProviderPlugin& p, UltraIMResultCallback cb) {
        p.StopRecovery(std::move(cb));
    });
}

bool UltraIM_GetPendingRecovery(const std::string& providerId, UltraIMPendingRecovery& outRecovery) {
    ProviderPtr provider = FindProvider(providerId);
    return provider && provider->GetPendingRecovery(outRecovery);
}

void UltraIM_CancelRecovery(const std::string& providerId) {
    if (ProviderPtr provider = FindProvider(providerId)) provider->CancelRecovery();
}

// ---- The account's devices ----------------------------------------------------

void UltraIM_FetchDevices(const std::string& providerId, UltraIMDevicesCallback onResult) {
    auto callback = Redispatch<UltraIMResult, std::vector<UltraIMDevice>>(std::move(onResult));
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) {
        if (callback) callback(NotFound(providerId), {});
        return;
    }
    provider->FetchDevices(callback ? callback : [](const UltraIMResult&, const std::vector<UltraIMDevice>&) {});
}

void UltraIM_RenameDevice(const std::string& providerId, const std::string& deviceId, const std::string& name,
                          UltraIMResultCallback onResult) {
    ForwardResult(providerId, std::move(onResult), [&](IUltraIMProviderPlugin& p, UltraIMResultCallback cb) {
        p.RenameDevice(deviceId, name, std::move(cb));
    });
}

void UltraIM_StartDeviceLink(const std::string& providerId, const std::string& server, const std::string& deviceName,
                             UltraIMDeviceLinkCallback onResult) {
    auto callback = Redispatch<UltraIMResult, UltraIMDeviceLink>(std::move(onResult));
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) {
        if (callback) callback(NotFound(providerId), UltraIMDeviceLink());
        return;
    }
    provider->StartDeviceLink(server, deviceName,
                              callback ? callback : [](const UltraIMResult&, const UltraIMDeviceLink&) {});
}

void UltraIM_JoinDeviceLink(const std::string& providerId, const UltraIMDeviceLinkRequest& request,
                            UltraIMDeviceLinkCallback onResult) {
    auto callback = Redispatch<UltraIMResult, UltraIMDeviceLink>(std::move(onResult));
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) {
        if (callback) callback(NotFound(providerId), UltraIMDeviceLink());
        return;
    }
    provider->JoinDeviceLink(request, callback ? callback : [](const UltraIMResult&, const UltraIMDeviceLink&) {});
}

void UltraIM_ConfirmDeviceLink(const std::string& providerId, bool confirmed, UltraIMResultCallback onResult) {
    ForwardResult(providerId, std::move(onResult), [&](IUltraIMProviderPlugin& p, UltraIMResultCallback cb) {
        p.ConfirmDeviceLink(confirmed, std::move(cb));
    });
}

void UltraIM_CancelDeviceLink(const std::string& providerId) {
    if (ProviderPtr provider = FindProvider(providerId)) provider->CancelDeviceLink();
}

UltraIMDeviceLink UltraIM_GetDeviceLink(const std::string& providerId) {
    ProviderPtr provider = FindProvider(providerId);
    return provider ? provider->GetDeviceLink() : UltraIMDeviceLink();
}

UltraIMDeviceSafety UltraIM_GetDeviceSafety(const std::string& providerId) {
    ProviderPtr provider = FindProvider(providerId);
    return provider ? provider->GetDeviceSafety() : UltraIMDeviceSafety();
}

void UltraIM_RemoveDevice(const std::string& providerId, const std::string& deviceId, bool eraseHistory,
                          UltraIMResultCallback onResult) {
    ForwardResult(providerId, std::move(onResult), [&](IUltraIMProviderPlugin& p, UltraIMResultCallback cb) {
        p.RemoveDevice(deviceId, eraseHistory, std::move(cb));
    });
}

void UltraIM_LeaveDevice(const std::string& providerId, bool eraseHistory, UltraIMResultCallback onResult) {
    ForwardResult(providerId, std::move(onResult), [&](IUltraIMProviderPlugin& p, UltraIMResultCallback cb) {
        p.LeaveDevice(eraseHistory, std::move(cb));
    });
}

void UltraIM_AcceptTerms(const std::string& providerId, const std::string& version, UltraIMResultCallback onResult) {
    ForwardResult(providerId, std::move(onResult), [&](IUltraIMProviderPlugin& p, UltraIMResultCallback cb) {
        p.AcceptTerms(version, std::move(cb));
    });
}

void UltraIM_DeleteAccount(const std::string& providerId, const std::string& code, UltraIMResultCallback onResult) {
    ForwardResult(providerId, std::move(onResult), [&](IUltraIMProviderPlugin& p, UltraIMResultCallback cb) {
        p.DeleteAccount(code, std::move(cb));
    });
}

void UltraIM_LogOutDevice(const std::string& providerId, const std::string& deviceId, const std::string& code,
                          UltraIMResultCallback onResult) {
    ForwardResult(providerId, std::move(onResult), [&](IUltraIMProviderPlugin& p, UltraIMResultCallback cb) {
        p.LogOutDevice(deviceId, code, std::move(cb));
    });
}

void UltraIM_LetDeviceBackIn(const std::string& providerId, const std::string& deviceId,
                             UltraIMResultCallback onResult) {
    ForwardResult(providerId, std::move(onResult), [&](IUltraIMProviderPlugin& p, UltraIMResultCallback cb) {
        p.LetDeviceBackIn(deviceId, std::move(cb));
    });
}

void UltraIM_AskBackIn(const std::string& providerId, const std::string& code, UltraIMResultCallback onResult) {
    ForwardResult(providerId, std::move(onResult), [&](IUltraIMProviderPlugin& p, UltraIMResultCallback cb) {
        p.AskBackIn(code, std::move(cb));
    });
}

UltraIMResult UltraIM_StartLogOutCodeSetup(const std::string& providerId, std::string& outOtpAuthUri) {
    outOtpAuthUri.clear();
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) return NotFound(providerId);
    return provider->StartLogOutCodeSetup(outOtpAuthUri);
}

void UltraIM_FinishLogOutCodeSetup(const std::string& providerId, const std::string& code,
                                   UltraIMResultCallback onResult) {
    ForwardResult(providerId, std::move(onResult), [&](IUltraIMProviderPlugin& p, UltraIMResultCallback cb) {
        p.FinishLogOutCodeSetup(code, std::move(cb));
    });
}

void UltraIM_RemoveLogOutCode(const std::string& providerId, UltraIMResultCallback onResult) {
    ForwardResult(providerId, std::move(onResult), [&](IUltraIMProviderPlugin& p, UltraIMResultCallback cb) {
        p.RemoveLogOutCode(std::move(cb));
    });
}

void UltraIM_RequestHistory(const std::string& providerId, UltraIMHistoryScope scope, UltraIMResultCallback onResult) {
    ForwardResult(providerId, std::move(onResult), [&](IUltraIMProviderPlugin& p, UltraIMResultCallback cb) {
        p.RequestHistory(scope, std::move(cb));
    });
}

UltraIMHistoryState UltraIM_GetHistoryState(const std::string& providerId) {
    ProviderPtr provider = FindProvider(providerId);
    return provider ? provider->GetHistoryState() : UltraIMHistoryState();
}

void UltraIM_AnswerHistoryAsk(const std::string& providerId, const std::string& deviceId, bool allow,
                              UltraIMResultCallback onResult) {
    ForwardResult(providerId, std::move(onResult), [&](IUltraIMProviderPlugin& p, UltraIMResultCallback cb) {
        p.AnswerHistoryAsk(deviceId, allow, std::move(cb));
    });
}

void UltraIM_MakeSpareKey(const std::string& providerId, const std::string& deviceId,
                          UltraIMSpareKeyCallback onResult) {
    auto callback = Redispatch<UltraIMResult, std::vector<std::string>>(std::move(onResult));
    ProviderPtr provider = FindProvider(providerId);
    if (!provider) {
        if (callback) callback(NotFound(providerId), {});
        return;
    }
    provider->MakeSpareKey(deviceId, callback ? callback : [](const UltraIMResult&, const std::vector<std::string>&) {});
}

void UltraIM_GiveSpareKey(const std::string& providerId, const std::string& typedPassphrase,
                          UltraIMResultCallback onResult) {
    ForwardResult(providerId, std::move(onResult), [&](IUltraIMProviderPlugin& p, UltraIMResultCallback cb) {
        p.GiveSpareKey(typedPassphrase, std::move(cb));
    });
}

void UltraIM_BecomeMainDevice(const std::string& providerId, const std::string& passphrase,
                              UltraIMResultCallback onResult) {
    ForwardResult(providerId, std::move(onResult), [&](IUltraIMProviderPlugin& p, UltraIMResultCallback cb) {
        p.BecomeMainDevice(passphrase, std::move(cb));
    });
}

void UltraIM_DeleteSpareKey(const std::string& providerId, UltraIMResultCallback onResult) {
    ForwardResult(providerId, std::move(onResult), [&](IUltraIMProviderPlugin& p, UltraIMResultCallback cb) {
        p.DeleteSpareKey(std::move(cb));
    });
}

// ============================================================================
// HELPERS
// ============================================================================

std::string UltraIM_NewClientMessageId() {
    std::string id;
    if (UltraCrypt_GenerateUuidV4(id)) return id;
    return FallbackUuid();
}
