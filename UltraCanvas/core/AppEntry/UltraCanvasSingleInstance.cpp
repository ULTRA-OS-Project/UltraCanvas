// core/AppEntry/UltraCanvasSingleInstance.cpp
// One running copy per user: the lock, the hand-off to the copy already
// running, and bringing its window forward. See UltraCanvasSingleInstance.h.
//
// Compiled into each application that calls ultracanvas_single_instance()
// (cmake/UltraCanvasSingleInstance.cmake), never into the core library: the
// hand-off needs UltraMessage, a separate module the core does not link, and
// the function defines ULTRACANVAS_SINGLE_INSTANCE_HAVE_ULTRAMESSAGE where
// the build has it.
// Version: 1.9.0 - the monitor a start was made on goes with its request
// Version: 1.8.0 - a newer build takes over from an older copy (TakeOverOlderCopies): it
//                  asks the copy to give way on `<appId>.yield`, and ends one built
//                  before there was a take-over when the application allows it
// Version: 1.7.0 - HandOffMessage: what a start says on the terminal about the running
//                  copy, in the person's language
// Version: 1.6.0 - the "already running" alert says why the running copy was not brought
//                  forward - the bus's own reason, or that the copy did not answer - and
//                  its texts go through Tr
// Version: 1.5.0 - BringToFront brings the window to the virtual desktop in view
//                  (MoveToCurrentDesktop), also behind an open dialog
// Version: 1.4.0 - a listening copy that lost the bus (the process hosting
//                  the broker ended) is on it again within a second, hosting
//                  it when nobody does - the endpoint reconnects by itself
//                  (UltraMsgConnectOptions::autoReconnect) and the watch
//                  joins a copy that never got on; it stayed deaf until it
//                  was restarted, and every later start said "already
//                  running" - a pinned UltraSnip preloaded by the desktop, say
// Version: 1.3.0 - a start that cannot hand over retries the lock while it
//                  waits: a copy whose window has closed but whose process is
//                  still ending no longer makes it say "already running"
// Version: 1.2.0 - the answer goes out from the bus thread, so a busy window
//                  no longer makes the other start wait and give up
// Version: 1.1.0 - MakeOpenRequest / RequestPaths / ListenOpen
// Version: 1.0.0
// Last Modified: 2026-12-04
// Author: UltraCanvas Framework

#include "UltraCanvasSingleInstance.h"

#include "UltraCanvasAlert.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasDebug.h"
#include "UltraCanvasDesktopShell.h"   // KillProcess: a copy built before the take-over
#include "UltraCanvasModalDialog.h"   // UltraCanvasDialogManager
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasSettingsFolder.h"
#include "UltraCanvasSystemLanguage.h"
#include "UltraCanvasUtils.h"          // NormalizePath
#include "UltraCanvasWindow.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <system_error>
#include <utility>

#ifdef ULTRACANVAS_SINGLE_INSTANCE_HAVE_ULTRAMESSAGE
#include "UltraMessage/UltraMessage.h"

#include <atomic>
#include <chrono>
#include <thread>
#include <vector>
#endif

namespace UltraCanvas {

    UltraCanvasSingleInstance::UltraCanvasSingleInstance(std::string appId, std::string displayName)
        : appId_(std::move(appId)), displayName_(std::move(displayName)) {}

    UltraCanvasSingleInstance::~UltraCanvasSingleInstance() {
        Close();
    }

    namespace {

        // Why the last hand-off of this process ended in "already running",
        // for the alert that says so: a start that only learns that another
        // copy runs, and not why its window did not come, cannot tell the
        // person what to do about it. One per process, as the instance is;
        // written by Claim() and read by RunAlreadyRunningAlert(), both on
        // the thread that starts the application.
        struct HandOffFailure {
            bool noAnswer = false;   // on the bus, and the running copy did not answer
            std::string busError;    // no bus: what UltraMessage said (its words, not translated)
        };
        HandOffFailure& LastHandOffFailure() {
            static HandOffFailure failure;
            return failure;
        }

        // The person's language for a start that has no application yet: a
        // second start speaks before UltraCanvasApplicationBase::Initialize
        // has run - the bus words its refusal while Claim() waits, and a
        // start that handed over quits without ever initialising. The
        // catalogues as Initialize loads them: the shipped tree, the
        // person's overrides and Language.conf, the desktop's languages.
        // The name picks the application's own set, which nothing said here
        // needs - these texts are the standard set's - and Initialize loads
        // again under the application's name when the start goes on.
        void LoadLanguageIfNone(const std::string& displayName) {
            if (!UltraLocalisation::CurrentApplication().empty()) return;
            const std::filesystem::path settings = UltraCanvasSettingsFolder();
            UltraLocalisation::SetFolders(NormalizePath(GetResourcesDir() + "media/locale/"),
                                          settings.empty() ? std::string() : PathToUtf8(settings));
            UltraLocalisation::Initialize(displayName, SystemLanguageTags());
        }

    } // namespace

#ifdef ULTRACANVAS_SINGLE_INSTANCE_HAVE_ULTRAMESSAGE
    namespace {

        // The running copy answers from its UI thread, before it acts.
        constexpr int kAnswerTimeoutMs = 3000;
        // A copy started a moment earlier may still be opening and not listen
        // yet; a later start keeps asking for this long. Longer than the
        // Windows exit watchdog's 10 s, so a start made just after a close
        // outlasts a copy that never finishes ending, and then starts.
        constexpr int kStartingGraceMs = 15000;
        constexpr int kRetryPauseMs = 250;
        // The monitor a start was made on, beside what the application asks for.
        constexpr const char* kLaunchScreenKey = "launchScreen";

        struct RequestedScreenScope {
            explicit RequestedScreenScope(const LaunchScreen* screen) {
                UltraCanvasWindowBase::SetRequestedScreen(screen);
            }
            ~RequestedScreenScope() { UltraCanvasWindowBase::SetRequestedScreen(nullptr); }
            RequestedScreenScope(const RequestedScreenScope&) = delete;
            RequestedScreenScope& operator=(const RequestedScreenScope&) = delete;
        };

        // Each application's endpoint has an app id of its own, ".instance"
        // after the application's, so an endpoint the application keeps for
        // something else (UltraMail's feed publisher) is never asked.
        std::string EndpointAppId(const std::string& appId) { return appId + ".instance"; }
        std::string ShowTopic(const std::string& appId) { return appId + ".show"; }
        // A newer start asks the running copy to give way: {"version": its
        // own}, answered {"yield": bool, "version": the running copy's}.
        std::string YieldTopic(const std::string& appId) { return appId + ".yield"; }

        // `quiet` keeps the retry loop from saying the same thing forty times.
        // `why`, when given, takes the bus's reason for a failure.
        UltraMsgHandle Connect(const std::string& appId, const std::string& displayName,
                               bool hostBus, bool quiet, std::string* why = nullptr) {
            UltraMsgConnectOptions options;
            options.appId = EndpointAppId(appId);
            options.displayName = displayName;
            options.startBrokerIfAbsent = hostBus;   // the first copy hosts, so the next start finds it
            UltraMsgResult error;
            const UltraMsgHandle endpoint = UltraMsg_Connect(options, &error);
            if (endpoint == UltraMsgInvalidHandle) {
                if (why) *why = error.message;
                if (!quiet)
                    debugOutput << displayName << ": single instance: no UltraMessage bus ("
                                << error.message << ")" << std::endl;
            }
            return endpoint;
        }

    } // namespace

    bool UltraCanvasSingleInstance::AskToYield(const std::vector<std::string>& instances, bool& skipShow) {
        skipShow = false;
        JSONValue ask = JSONValue::MakeObject();
        ask.Set("version", JSONValue(version_));
        std::vector<std::string> unaskable;
        bool answered = false;
        for (const std::string& instance : instances) {
            UltraMsgMessage reply;
            const UltraMsgResult result =
                UltraMsg_Request(endpoint_, instance, YieldTopic(appId_), ask, kAnswerTimeoutMs, reply);
            if (result) {
                if (reply.body.Get("yield").GetBoolean()) {
                    debugOutput << displayName_ << ": the running copy (" << reply.body.Get("version").GetString()
                                << ") is older than " << version_ << " and gives way" << std::endl;
                    return true;
                }
                answered = true;
                continue;   // the same version or a newer one: it comes forward
            }
            // On the bus and without the topic: a copy built before there was
            // a take-over - or a start of either kind still waiting, as this
            // one does, which never listens.
            if (result.code == UltraMsgResultCode::NotHandled) unaskable.push_back(instance);
        }
        // A copy that answered is the running one: the others are starts
        // waiting, as this one, and are never ended.
        if (unaskable.empty() || answered || !endCopiesThatCannotYield_) {
            unaskableInstance_.clear();
            return false;
        }
        // The running copy is the one on the bus longest: it joined when it
        // started to listen, a waiting start only when it was made.
        std::vector<UltraMsgEndpointInfo> endpoints;
        if (!UltraMsg_ListEndpoints(endpoint_, endpoints)) return false;
        const UltraMsgEndpointInfo* oldest = nullptr;
        for (const UltraMsgEndpointInfo& info : endpoints) {
            if (std::find(unaskable.begin(), unaskable.end(), info.instanceId) == unaskable.end()) continue;
            if (!oldest || info.connectedAtMs < oldest->connectedAtMs) oldest = &info;
        }
        if (!oldest) return false;
        // A copy that has just joined may not have subscribed yet: it is
        // ended only when it still cannot be asked on the next try, and
        // nothing is handed to it meanwhile.
        if (oldest->instanceId != unaskableInstance_) {
            unaskableInstance_ = oldest->instanceId;
            skipShow = true;
            return false;
        }
        unaskableInstance_.clear();
        std::string why;
        if (!UltraCanvasDesktopShell::KillProcess(oldest->processId, &why)) {
            debugOutput << displayName_ << ": the older copy (process " << oldest->processId
                        << ") could not be ended (" << why << "); bringing it forward instead" << std::endl;
            return false;
        }
        debugOutput << displayName_ << ": ended the older copy (process " << oldest->processId
                    << "), which cannot be asked to give way" << std::endl;
        return true;
    }

    UltraCanvasSingleInstance::Start UltraCanvasSingleInstance::HandOff(const JSONValue& request,
                                                                        const std::string& lockPath) {
        JSONValue body = request.IsObject() ? request : JSONValue::MakeObject();
        // Where this start was made, for the window that comes forward.
        LaunchScreen startedOn;
        if (GetStartScreen(startedOn)) body.Set(kLaunchScreenKey, JSONValue(LaunchScreenToText(startedOn)));
        HandOffFailure& failure = LastHandOffFailure();
        failure = HandOffFailure();
        std::string busError;
        bool firstTry = true;
        bool takingOver = false;   // the running copy is giving way: wait for the lock
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(kStartingGraceMs);
        do {
            // The copy holding the lock may be on its way out - its window
            // closed, its process still ending - and no longer answers. Once
            // it is gone the lock is free, and this start is the application.
            if (!firstTry && lock_.Acquire(lockPath) == InstanceLockResult::Acquired) {
                debugOutput << displayName_ << ": the running copy has ended; starting" << std::endl;
                tookOver_ = takingOver;
                return Start::First;
            }
            // The running copy hosts the bus once it listens, so this start
            // never hosts one of its own.
            if (endpoint_ == 0) {
                const UltraMsgHandle endpoint = Connect(appId_, displayName_, false, !firstTry, &busError);
                if (endpoint != UltraMsgInvalidHandle) endpoint_ = endpoint;
            }
            if (endpoint_ != 0 && !takingOver) {
                UltraMsgEndpointInfo self;
                std::vector<std::string> instances;
                if (UltraMsg_GetEndpointInfo(endpoint_, self) &&
                    UltraMsg_ResolveApp(endpoint_, EndpointAppId(appId_), instances)) {
                    instances.erase(std::remove(instances.begin(), instances.end(), self.instanceId),
                                    instances.end());
                    bool skipShow = false;
                    if (!version_.empty() && !instances.empty()) takingOver = AskToYield(instances, skipShow);
                    if (takingOver || skipShow) instances.clear();
                    for (const std::string& instance : instances) {
                        UltraMsgMessage reply;
                        if (UltraMsg_Request(endpoint_, instance, ShowTopic(appId_), body, kAnswerTimeoutMs, reply))
                            return Start::HandedOff;
                    }
                }
            }
            firstTry = false;
            std::this_thread::sleep_for(std::chrono::milliseconds(kRetryPauseMs));
        } while (std::chrono::steady_clock::now() < deadline);
        if (lock_.Acquire(lockPath) == InstanceLockResult::Acquired) {
            tookOver_ = takingOver;
            return Start::First;
        }
        // For the alert: never on the bus - its reason - or on it and unanswered.
        if (endpoint_ == 0) failure.busError = busError;
        else failure.noAnswer = true;
        debugOutput << displayName_ << ": the running copy was not brought forward ("
                    << (failure.noAnswer ? std::string("it did not answer on the bus") : failure.busError) << ")"
                    << std::endl;
        return Start::AlreadyRunning;
    }

    bool UltraCanvasSingleInstance::JoinBus(bool quiet) {
        if (endpoint_ == 0) {
            const UltraMsgHandle endpoint = Connect(appId_, displayName_, true, quiet);
            if (endpoint == UltraMsgInvalidHandle) return false;
            endpoint_ = endpoint;
        }
        // The answer goes out from the bus thread at once, and only the
        // handler waits for the UI thread. A window that is busy - a native
        // dialog that blocks the loop, a long load - would otherwise leave the
        // other start waiting until it gave up and said "already running";
        // now it quits at once and the request is carried out when the window
        // is free again.
        const auto run = handler_;
        const auto live = live_;
        const std::string name = displayName_;
        const UltraMsgHandle endpoint = endpoint_;
        const auto yielded = yielded_;
        UltraMsgSubscribeOptions options;
        options.onWorkerThread = true;
        // Before the show topic: a copy that answers it answers this too, so
        // a newer start never takes one that is only starting to listen for
        // a copy built before there was a take-over.
        if (!version_.empty() && yieldSubscription_ == 0) {
            const auto onYield = onYield_;
            const UltraMsgHandle yieldSubscription = UltraMsg_Subscribe(endpoint, YieldTopic(appId_),
                [endpoint, live, yielded, onYield, name, mine = version_](const UltraMsgMessage& message) {
                    const std::string theirs = message.body.Get("version").GetString();
                    const bool giveWay = !yielded->load() && CompareVersions(theirs, mine) > 0;
                    JSONValue answer = JSONValue::MakeObject();
                    answer.Set("yield", JSONValue(giveWay));
                    answer.Set("version", JSONValue(mine));
                    if (giveWay) yielded->store(true);
                    UltraMsg_Reply(endpoint, message, answer);
                    if (!giveWay) return;
                    auto* app = UltraCanvasApplicationBase::GetCurrent();
                    // A program without an application (no window, no UI
                    // thread) gives way from here, as it asked.
                    if (!app) {
                        if (onYield && *onYield) (*onYield)();
                        return;
                    }
                    app->PostToUIThread([live, onYield, name, mine, theirs]() {
                        if (!live->load()) return;   // Close() came first: on its way out already
                        debugOutput << name << " " << mine << ": giving way to " << theirs << std::endl;
                        if (onYield && *onYield) (*onYield)();
                        else if (auto* current = UltraCanvasApplicationBase::GetCurrent()) current->RequestExit();
                    });
                },
                options);
            if (yieldSubscription == UltraMsgInvalidHandle) return false;
            yieldSubscription_ = yieldSubscription;
        }
        const UltraMsgHandle subscription = UltraMsg_Subscribe(endpoint, ShowTopic(appId_),
            [endpoint, run, live, name, yielded](const UltraMsgMessage& message) {
                // Giving way to a newer start: a start made meanwhile waits
                // for the lock instead of handing over to a copy that quits.
                if (yielded->load()) {
                    UltraMsg_ReplyError(endpoint, message, "Yielding", name + " is giving way to a newer copy");
                    return;
                }
                UltraMsg_Reply(endpoint, message, JSONValue::MakeObject());
                auto* app = UltraCanvasApplicationBase::GetCurrent();
                if (!app) return;
                app->PostToUIThread([run, live, name, body = message.body]() {
                    if (!live->load()) return;   // Close() came first
                    debugOutput << name << ": another start asked for the window" << std::endl;
                    // While the request is carried out: the window it shows
                    // opens on the monitor the start was made on.
                    LaunchScreen startedOn;
                    const bool known = LaunchScreenFromText(body.Get(kLaunchScreenKey).GetString(), startedOn);
                    const RequestedScreenScope there(known ? &startedOn : nullptr);
                    if (*run) (*run)(body);
                });
            },
            options);
        if (subscription == UltraMsgInvalidHandle) return false;
        subscription_ = subscription;
        if (scriptable_ && !scripts_) {
            UltraCanvasScriptBridgeOptions scripts;
            scripts.endpoint = endpoint;
            scripts.appId = appId_;
            scripts.name = displayName_;
            scripts.activate = [] { BringToFront(); };
            if (open_) scripts.open = [open = open_](const std::vector<std::string>& paths) { (*open)(paths); };
            scripts_ = UltraCanvasScriptBridge::Start(std::move(scripts));
            if (scripts_) UltraScriptApplications::SetTransport(scripts_);
        }
        return true;
    }

    void UltraCanvasSingleInstance::WatchBus() {
        std::unique_lock<std::mutex> wait(watchMutex_);
        while (!watchWake_.wait_for(wait, std::chrono::seconds(1), [this] { return watchStop_; })) {
            wait.unlock();
            {
                std::lock_guard<std::mutex> bus(busMutex_);
                // An endpoint that loses the bus - the process hosting the
                // broker ended - reconnects by itself and keeps its
                // subscription (UltraMsgConnectOptions::autoReconnect). What
                // is left here is a copy that never got onto the bus, or
                // whose subscription was refused: it tries again.
                if (subscription_ == 0) {
                    if (endpoint_ != 0 && !UltraMsg_IsConnected(endpoint_)) {
                        UltraMsg_Disconnect(endpoint_);   // ends its subscriptions too
                        endpoint_ = 0;
                        yieldSubscription_ = 0;
                    }
                    if (JoinBus(true))
                        debugOutput << displayName_ << ": single instance: joined the bus" << std::endl;
                }
            }
            wait.lock();
        }
    }

    void UltraCanvasSingleInstance::Listen(Handler handler) {
        if (watch_.joinable() || !lock_.IsHeld()) return;
        handler_ = std::make_shared<Handler>(std::move(handler));
        live_ = std::make_shared<std::atomic<bool>>(true);
        {
            std::lock_guard<std::mutex> bus(busMutex_);
            JoinBus(false);
        }
        // Even when the bus could not be reached now: the watch keeps trying.
        {
            std::lock_guard<std::mutex> wait(watchMutex_);
            watchStop_ = false;
        }
        watch_ = std::thread([this] { WatchBus(); });
    }

    void UltraCanvasSingleInstance::Close() {
        {
            std::lock_guard<std::mutex> wait(watchMutex_);
            watchStop_ = true;
        }
        watchWake_.notify_all();
        if (watch_.joinable()) watch_.join();
        std::lock_guard<std::mutex> bus(busMutex_);
        const auto scripts = std::move(scripts_);            // gone after the endpoint: one of its threads may wait on it
        scripts_.reset();
        if (scripts) {
            UltraScriptApplications::SetTransport(nullptr);
            scripts->Stop();
        }
        if (subscription_ != 0) UltraMsg_Unsubscribe(subscription_);
        subscription_ = 0;
        if (yieldSubscription_ != 0) UltraMsg_Unsubscribe(yieldSubscription_);
        yieldSubscription_ = 0;
        if (endpoint_ != 0) UltraMsg_Disconnect(endpoint_);
        endpoint_ = 0;
        if (live_) live_->store(false);
        live_.reset();
    }
#else
    UltraCanvasSingleInstance::Start UltraCanvasSingleInstance::HandOff(const JSONValue&,
                                                                        const std::string& lockPath) {
        // Nothing to hand to: the lock alone decides, once more.
        LastHandOffFailure() = HandOffFailure();
        return lock_.Acquire(lockPath) == InstanceLockResult::Acquired ? Start::First : Start::AlreadyRunning;
    }
    void UltraCanvasSingleInstance::Listen(Handler) {}
    void UltraCanvasSingleInstance::Close() {}
#endif

    void UltraCanvasSingleInstance::TakeOverOlderCopies(std::string version, bool endCopiesThatCannotYield) {
        version_ = std::move(version);
        endCopiesThatCannotYield_ = endCopiesThatCannotYield;
    }

    void UltraCanvasSingleInstance::SetOnYield(std::function<void()> onYield) {
        onYield_ = std::make_shared<std::function<void()>>(std::move(onYield));
    }

    int UltraCanvasSingleInstance::CompareVersions(const std::string& a, const std::string& b) {
        // One part's number: its leading digits (a suffix such as "rc1" is
        // ignored); a part without any counts as 0.
        auto part = [](const std::string& text, size_t& at) {
            long long value = 0;
            while (at < text.size() && std::isdigit(static_cast<unsigned char>(text[at])) &&
                   value < 1000000000LL)
                value = value * 10 + (text[at++] - '0');
            while (at < text.size() && text[at] != '.') ++at;
            if (at < text.size()) ++at;   // past the dot
            return value;
        };
        size_t i = 0, j = 0;
        while (i < a.size() || j < b.size()) {
            const long long x = part(a, i);
            const long long y = part(b, j);
            if (x != y) return x < y ? -1 : 1;
        }
        return 0;
    }

    UltraCanvasSingleInstance::Start UltraCanvasSingleInstance::Claim(const JSONValue& request,
                                                                      const std::string& lockDirectory) {
        std::string directory = lockDirectory;
        if (directory.empty()) {
            const std::filesystem::path settings = UltraCanvasSettingsFolder();
            if (settings.empty()) return Start::First;   // no per-user folder: nowhere to lock
            directory = PathToUtf8(settings / "instances");
        }
        std::string error;
        const std::string lockPath = directory + "/" + appId_ + ".lock";
        switch (lock_.Acquire(lockPath, &error)) {
            case InstanceLockResult::Acquired:
            case InstanceLockResult::Unsupported:
                return Start::First;
            case InstanceLockResult::Failed:
                // Better two copies than none.
                debugOutput << displayName_ << ": the instance lock could not be taken (" << error
                            << "); starting without it" << std::endl;
                return Start::First;
            case InstanceLockResult::HeldElsewhere:
                break;
        }
        debugOutput << displayName_ << " is already running; asking it to come forward" << std::endl;
        // Before the bus is asked: what it says when it refuses is shown to
        // the person, in the alert, and is worded when it happens.
        LoadLanguageIfNone(displayName_);
        const Start start = HandOff(request, lockPath);
        Close();
        return start;
    }

    void UltraCanvasSingleInstance::ListenRaise() {
        Listen([](const JSONValue&) { BringToFront(); });
    }

    void UltraCanvasSingleInstance::ListenOpen(OpenHandler openPaths) {
        open_ = openPaths ? std::make_shared<OpenHandler>(std::move(openPaths)) : nullptr;
        Listen([open = open_](const JSONValue& request) {
            const std::vector<std::string> paths = RequestPaths(request);
            if (paths.empty() || !open) {
                BringToFront();
                return;
            }
            (*open)(paths);
        });
    }

    JSONValue UltraCanvasSingleInstance::MakeOpenRequest(const std::vector<std::string>& paths) {
        JSONValue request = JSONValue::MakeObject();
        JSONValue list = JSONValue::MakeArray();
        for (const std::string& path : paths) {
            if (path.empty()) continue;
            if (path.find("://") != std::string::npos) {
                list.Append(JSONValue(path));
                continue;
            }
            std::error_code ec;
            const std::filesystem::path absolute = std::filesystem::absolute(PathFromUtf8(path), ec);
            list.Append(JSONValue(ec ? path : PathToUtf8(absolute.lexically_normal())));
        }
        request.Set("paths", list);
        return request;
    }

    std::vector<std::string> UltraCanvasSingleInstance::RequestPaths(const JSONValue& request) {
        std::vector<std::string> paths;
        const JSONValue& list = request.Get("paths");
        if (!list.IsArray()) return paths;
        for (size_t i = 0; i < list.GetSize(); ++i) {
            const JSONValue& path = list.At(i);
            if (path.IsString() && !path.GetString().empty()) paths.push_back(path.GetString());
        }
        return paths;
    }

    void UltraCanvasSingleInstance::BringToFront() {
        // An open dialog keeps what is typed in it: it is what comes forward.
        const auto dialogs = UltraCanvasDialogManager::GetActiveDialogs();
        auto* app = UltraCanvasApplication::GetInstance();
        UltraCanvasWindowBase* main = nullptr;
        if (app) {
            for (const auto& window : app->GetWindows()) {
                if (!window || !window->IsCreated() || window->GetParentWindow()) continue;
                if (window->GetConfig().type == WindowType::Tooltip || window->GetConfig().type == WindowType::Popup) continue;
                const WindowState state = window->GetState();
                if (state == WindowState::Closing || state == WindowState::Closed) continue;
                main = window.get();
                break;
            }
        }
        if (main) {
            if (main->IsMinimized()) main->Restore();
            else if (main->GetState() == WindowState::Hidden) main->Show();
        }
        // Onto the virtual desktop in view, where the start that asked was
        // made: RaiseAndFocus brings the window it raises, and the main
        // window follows a dialog that does not name it as its parent.
        if (!dialogs.empty()) {
            if (main) main->MoveToCurrentDesktop();
            if (main) main->FollowRequestedScreen(false);
            dialogs.back()->RaiseAndFocus();
            return;
        }
        if (main) main->RaiseAndFocus();
    }

    std::string UltraCanvasSingleInstance::HandOffMessage(const std::string& displayName, HandOffNote note) {
        LoadLanguageIfNone(displayName);   // a start that handed over has no application yet
        switch (note) {
            case HandOffNote::Running:
                return TrF("{0} is already running.", displayName);
            case HandOffNote::RequestTaken:
                return TrF("{0} is already running: handed the request to it.", displayName);
            case HandOffNote::OpeningHere:
                return TrF("{0} is already running but did not answer: opening a window here.", displayName);
            case HandOffNote::BroughtForward:
                break;
        }
        return TrF("{0} is already running: brought it forward.", displayName);
    }

    int UltraCanvasSingleInstance::RunAlreadyRunningAlert(UltraCanvasApplication& app,
                                                          const std::string& displayName) {
        AlertOptions opts;
        opts.severity = AlertSeverity::Info;
        opts.title    = displayName;
        opts.message  = TrF("{0} is already running.", displayName);
        opts.details  = TrF("Only one {0} runs at a time. Switch to the window that is already open.", displayName);
        // Why that window did not come by itself, when Claim() found out: the
        // person can then do something about it - a bus that refuses its
        // folder, a copy that hangs - instead of looking for a window that
        // may be on another desktop or behind everything.
        const HandOffFailure& failure = LastHandOffFailure();
        if (failure.noAnswer) {
            opts.details += "\n\n" + Tr("It did not answer when asked to come forward.");
        } else if (!failure.busError.empty()) {
            opts.details += "\n\n" + TrF("It could not be asked to come forward: {0}", failure.busError);
        }
        opts.onResult = [&app](DialogResult) { app.Exit(); };
        UltraCanvasAlert::Show(opts);
        app.Run();
        return EXIT_SUCCESS;
    }

} // namespace UltraCanvas
