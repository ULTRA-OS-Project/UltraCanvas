// core/AppEntry/UltraCanvasScriptBridge.cpp
// Scripts across applications, over UltraMessage. See UltraCanvasScriptBridge.h.
//
// Compiled into each application by ultracanvas_single_instance()
// (cmake/UltraCanvasSingleInstance.cmake), never into the core library.
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework

#include "UltraCanvasScriptBridge.h"

#ifdef ULTRACANVAS_SINGLE_INSTANCE_HAVE_ULTRAMESSAGE

#include "UltraCanvasAlert.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasDebug.h"
#include "UltraCanvasDesktopShell.h"
#include "UltraCanvasTextUtils.h"
#include "UltraCanvasWindow.h"
#include "UltraLocalisation/UltraLocalisation.h"
#include "UltraMessage/UltraMessage.h"
#include "UltraScript/UltraScriptInterface.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <set>
#include <thread>
#include <utility>

namespace UltraCanvas {

namespace {

using Clock = std::chrono::steady_clock;
using std::chrono::milliseconds;
using std::chrono::seconds;

constexpr int kBeginTimeoutMs = 10000;
constexpr int kAskTimeoutMs = 35000;                         // longer than a script may run
constexpr int kPermissionTimeoutMs = 10 * 60 * 1000;         // a person answers
constexpr seconds kStartTimeout(30);
constexpr seconds kSilence(45);                              // a script says nothing for longer: it hangs
constexpr size_t kMostWaiting = 1000;                        // requests; a script sends one at a time

const std::string kInstance = ".instance";                   // UltraCanvasSingleInstance's endpoints

bool EndsWith(const std::string& text, const std::string& end) {
    return text.size() > end.size() && text.compare(text.size() - end.size(), end.size(), end) == 0;
}

// "Ultra Paint", "ultrapaint" and "UltraPaint" are one application.
std::string Key(const std::string& name) {
    std::string key;
    for (const char c : ToLowerCase(name)) if (c != ' ' && c != '-' && c != '_') key += c;
    return key;
}

bool IsCalled(const std::string& wanted, const std::string& appId, const std::string& displayName) {
    const std::string id = EndsWith(appId, kInstance) ? appId.substr(0, appId.size() - kInstance.size()) : appId;
    const std::string key = Key(wanted);
    return !key.empty() && (key == Key(displayName) || key == Key(id) || key == Key(id.substr(id.find_last_of('.') + 1)));
}

JSONValue Invocation(const std::string& verb, JSONValue arguments) {
    JSONValue body = JSONValue::MakeObject();
    body.Set("verb", "script." + verb);
    body.Set("args", std::move(arguments));
    return body;
}

UltraCanvasWindowBase* FrontWindow() {
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    if (!app) return nullptr;
    if (auto* dialog = app->GetCurrentModalWindow()) return dialog;
    if (auto* focused = app->GetFocusedWindow()) return focused;
    for (const auto& w : app->GetWindows())
        if (w && w->IsCreated() && !w->GetParentWindow() && w->GetConfig().type != WindowType::Popup && w->GetConfig().type != WindowType::Tooltip) return w.get();
    return nullptr;
}

} // namespace

// ===========================================================================
// THE STATE
// ===========================================================================

struct UltraCanvasScriptBridge::State : std::enable_shared_from_this<State> {
    UltraCanvasScriptBridgeOptions options;
    UltraMsgHandle endpoint = UltraMsgInvalidHandle;
    UltraMsgHandle subscription = UltraMsgInvalidHandle;
    std::string instance;                                    // this application's on the bus
    std::atomic<bool> stopped{false};
    // The UI thread waits for another application: it answers nobody until
    // then, so a script of that one is refused at once.
    std::atomic<bool> asking{false};

    // ----- what arrives, from the bus thread -----
    std::mutex mutex;
    std::condition_variable wake;
    std::deque<UltraMsgMessage> waiting;
    bool posted = false;                                     // Serve() is on its way to the UI thread
    bool serving = false;                                    // and at work there
    int ahead = 0;                                           // actions that come before the next request
    int acting = 0;                                          // and are at work

    // ----- a script at work here; on the UI thread -----
    struct Visit {
        std::string session;
        std::string caller;                                  // its instance on the bus
        UltraScriptVisit application;
        std::shared_ptr<UltraScriptProgramObject> program;
        std::unique_ptr<UltraScriptExporter> exporter;
        bool begun = false;
        Clock::time_point heard = Clock::now();
    };
    std::unique_ptr<Visit> visit;
    std::vector<UltraMsgMessage> later;                      // questions for after it
    int sessions = 0;
    std::set<std::string> allowedNow;                        // instances, where nothing keeps the answer
    std::set<std::string> beingAsked;

    // ----- preparing -----
    std::thread preparing;
    std::atomic<bool> isPreparing{false};
    std::mutex answerMutex;
    std::condition_variable answered;

    void Post(std::function<void()> task) const {
        if (options.post) { options.post(std::move(task)); return; }
        if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->PostToUIThread(std::move(task));
    }

    // ----- answers -----
    void Refuse(const UltraMsgMessage& request, const std::string& code, const std::string& message) const {
        JSONValue error = JSONValue::MakeObject();
        error.Set("code", code);
        error.Set("message", message);
        JSONValue body = JSONValue::MakeObject();
        body.Set("error", std::move(error));
        UltraMsg_Reply(endpoint, request, body);
    }

    void Answer(const UltraMsgMessage& request, JSONValue result) const {
        JSONValue body = JSONValue::MakeObject();
        body.Set("result", std::move(result));
        if (!UltraMsg_Reply(endpoint, request, body)) Refuse(request, "TooLarge", "The answer of " + options.name + " is too large");
    }

    // On the bus thread.
    void Take(const UltraMsgMessage& request) {
        const std::string verb = request.body.Get("verb").GetString();
        if (verb.rfind("script.", 0) != 0) { Refuse(request, "UnknownCommand", options.name + " has no command " + verb); return; }
        if (stopped || (!options.post && !UltraCanvasApplicationBase::GetCurrent())) { Refuse(request, "Ending", options.name + " is ending"); return; }
        if (asking && verb == "script.begin") { Refuse(request, "Busy", options.name + " is busy with a script of its own"); return; }
        std::unique_lock<std::mutex> lock(mutex);
        if (waiting.size() >= kMostWaiting) { lock.unlock(); Refuse(request, "Busy", options.name + " is busy"); return; }
        waiting.push_back(request);
        const bool inside = acting > 0;
        const bool call = !serving && !posted && ahead == 0;
        if (call && !inside) posted = true;
        lock.unlock();
        wake.notify_all();
        if (call) inside ? ServeInside() : ServeNext();
    }

    void ServeNext() { Post([self = shared_from_this()]() { self->Serve(); }); }

    // For an action that is still at work when this is reached - a dialog with
    // an event loop of its own: the script goes on from there.
    void ServeInside() {
        Post([self = shared_from_this()]() {
            std::unique_lock<std::mutex> lock(self->mutex);
            const bool inside = self->acting > 0;
            lock.unlock();
            if (inside) self->Serve();
        });
    }

    // What a request leaves to be done once it is answered: a click, the
    // entry of a menu. No other request is carried out before it, or a
    // script's next line could come first; and what the action itself puts
    // off is done before that, too.
    void Act(std::function<void()> action) {
        {
            std::lock_guard<std::mutex> lock(mutex);
            ++ahead;
        }
        Post([self = shared_from_this(), action = std::move(action)]() {
            {
                std::lock_guard<std::mutex> lock(self->mutex);
                --self->ahead;
                ++self->acting;
            }
            struct Finished {
                State& bridge;
                ~Finished() {
                    std::unique_lock<std::mutex> lock(bridge.mutex);
                    --bridge.acting;
                    const bool call = !bridge.waiting.empty() && !bridge.serving && !bridge.posted && bridge.ahead == 0;
                    if (call) bridge.posted = true;
                    lock.unlock();
                    if (call) bridge.ServeNext();
                }
            } finished{*self};
            self->ServeInside();
            action();
        });
    }

    bool Holds() const { return visit && visit->begun && visit->application.holdsWindow; }

    // On the UI thread: carries out what has arrived, and stays for more
    // while a script works with what is open here.
    void Serve() {
        std::unique_lock<std::mutex> lock(mutex);
        posted = false;
        if (serving) return;
        serving = true;
        while (!stopped && ahead == 0) {
            if (waiting.empty()) {
                if (!Holds()) break;
                if (wake.wait_for(lock, milliseconds(500), [this] { return !waiting.empty() || stopped; })) continue;
                lock.unlock();
                if (Clock::now() - visit->heard > kSilence || !IsThere(visit->caller)) EndVisit(false);
                lock.lock();
                continue;
            }
            const UltraMsgMessage request = std::move(waiting.front());
            waiting.pop_front();
            lock.unlock();
            Handle(request);
            lock.lock();
        }
        serving = false;
    }

    bool IsThere(const std::string& caller) const {
        std::vector<UltraMsgEndpointInfo> all;
        if (!UltraMsg_ListEndpoints(endpoint, all)) return UltraMsg_IsConnected(endpoint);
        return std::any_of(all.begin(), all.end(), [&](const auto& e) { return e.instanceId == caller; });
    }

    void EndVisit(bool keep) {
        if (!visit) return;
        const auto ended = std::move(visit);
        visit.reset();
        if (ended->begun && ended->application.end) ended->application.end(keep);
        // Who asked for permission meanwhile is asked about now.
        std::lock_guard<std::mutex> lock(mutex);
        waiting.insert(waiting.end(), later.begin(), later.end());
        later.clear();
    }

    // ----- requests -----
    void Handle(const UltraMsgMessage& request) {
        const std::string verb = request.body.Get("verb").GetString().substr(7);
        const JSONValue& arguments = request.body.Get("args");
        const std::string& caller = request.envelope.from.instanceId;
        if (verb == "ask") {
            // A question nobody can answer before the script has ended.
            if (Holds()) later.push_back(request);
            else Permit(request);
            return;
        }
        if (verb == "begin") { Begin(request); return; }
        if (!visit || visit->caller != caller || visit->session != arguments.Get("session").GetString()) {
            Refuse(request, "NoSession", "The script's work with " + options.name + " has ended");
            return;
        }
        visit->heard = Clock::now();
        if (verb == "end") {
            EndVisit(arguments.Get("keep").GetBoolean());
            Answer(request, JSONValue::MakeObject());
            return;
        }
        JSONValue reply;
        std::string error;
        if (visit->exporter->Answer(verb, arguments, reply, error)) Answer(request, std::move(reply));
        else Refuse(request, "ScriptError", error);
        if (visit) visit->heard = Clock::now();
    }

    bool IsAllowed(const std::string& caller, UltraMsgPermission& who) {
        bool allowed = false;
        if (!UltraMsg_CheckPermission(endpoint, caller, allowed, who)) return false;
        return allowed || allowedNow.count(caller) > 0;
    }

    void Permit(const UltraMsgMessage& request) {
        const std::string caller = request.envelope.from.instanceId;
        const auto answer = [self = shared_from_this(), request, caller](bool allowed) {
            self->beingAsked.erase(caller);
            if (self->stopped) return;
            if (allowed) {
                // Kept by the broker, or - where that keeps nothing - here,
                // until one of the two ends.
                if (const UltraMsgResult kept = UltraMsg_GrantPermission(self->endpoint, caller); !kept) {
                    self->allowedNow.insert(caller);
                    debugOutput << self->options.name << ": the permission for " << request.envelope.from.appId << " is not kept (" << kept.message << ")" << std::endl;
                }
            }
            JSONValue result = JSONValue::MakeObject();
            result.Set("allowed", allowed);
            self->Answer(request, std::move(result));
        };
        UltraMsgPermission who;
        if (IsAllowed(caller, who)) { answer(true); return; }
        if (!beingAsked.insert(caller).second) { Refuse(request, "Busy", options.name + " is asking already"); return; }
        const std::string name = who.callerName.empty() ? who.caller : who.callerName;
        if (options.askPermission) { options.askPermission(name, who.callerProgram, answer); return; }
        if (options.activate) options.activate();
        AlertOptions alert;
        alert.severity = AlertSeverity::Question;
        alert.title = options.name;
        alert.heading = TrF("Allow {0} to control {1}?", name, options.name);
        alert.message = TrF("Scripts that run in {0} can then use the windows, buttons and menus of {1}, and read and change what is open in it. You are asked this once.", name, options.name);
        alert.details = who.callerProgram;
        alert.buttons = DialogButtons::YesNo;
        alert.defaultButton = DialogButton::No;
        alert.parent = FrontWindow();
        alert.onResult = [answer](DialogResult result) { answer(result == DialogResult::Yes); };
        UltraCanvasAlert::Show(alert);
    }

    void Begin(const UltraMsgMessage& request) {
        const std::string caller = request.envelope.from.instanceId;
        const std::string callerName = request.envelope.from.displayName;
        UltraMsgPermission who;
        if (!IsAllowed(caller, who)) { Refuse(request, "NotAllowed", options.name + " has not been allowed to be controlled by " + callerName); return; }
        if (visit && visit->caller != caller && IsThere(visit->caller)) { Refuse(request, "Busy", options.name + " is being controlled by another script"); return; }
        EndVisit(false);                                     // one that never said it had ended
        visit = std::make_unique<Visit>();
        visit->session = std::to_string(++sessions);
        visit->caller = caller;
        visit->application.from = callerName;
        visit->application.names = std::make_shared<UltraScriptEnvironment>();
        if (const auto& visitor = UltraScriptApplications::Visitor()) visitor(visit->application);
        visit->program = std::make_shared<UltraScriptProgramObject>(options.name);
        UltraScriptInterfaceOptions windows;
        windows.post = [self = shared_from_this()](std::function<void()> action) { self->Act(std::move(action)); };
        windows.activate = options.activate;
        windows.open = options.open;
        AddUltraScriptInterface(*visit->program, windows);
        visit->program->AddNames(*visit->application.names);
        visit->exporter = std::make_unique<UltraScriptExporter>(visit->program);
        visit->exporter->onUse = [this](const IUltraScriptable& object, const std::string& member) { return Use(object, member); };
        JSONValue result = JSONValue::MakeObject();
        result.Set("session", visit->session);
        result.Set("root", visit->exporter->Root());
        Answer(request, std::move(result));
    }

    // Before a request is carried out: the first about what is open here
    // begins the work with it. From then on the event loop stands still, so
    // a click would do nothing until the end - and then to a document the
    // script is still at work on.
    std::string Use(const IUltraScriptable& object, const std::string& member) {
        const bool isProgram = &object == visit->program.get();
        const bool ofTheApplication = isProgram ? visit->program->IsOfTheApplication(member) : !IsUltraScriptInterface(object);
        if (ofTheApplication) {
            if (visit->begun) return std::string();
            const std::string refusal = visit->application.begin ? visit->application.begin() : std::string();
            visit->begun = refusal.empty();
            return refusal;
        }
        static const std::set<std::string> changes = { "click", "choose", "close", "showTab", "open", "activate", "value", "on" };
        // The question is the person's to answer, not another script's.
        if (!beingAsked.empty()) return options.name + " is asking whether it may be controlled by another application: answer that first";
        if (Holds() && changes.count(member) && !(isProgram && member == "activate"))
            return "The windows of " + options.name + " cannot be used once the script works with what is open in them: do this first, or in a script of its own";
        return std::string();
    }

    // ----- finding applications -----
    // The instance of the application called `name`; empty when it does not run.
    std::string Find(const std::string& name) const {
        std::vector<UltraMsgEndpointInfo> all;
        if (!UltraMsg_ListEndpoints(endpoint, all)) return std::string();
        const UltraMsgEndpointInfo* found = nullptr;
        for (const auto& e : all) {
            if (e.instanceId == instance || !EndsWith(e.appId, kInstance) || !IsCalled(name, e.appId, e.displayName)) continue;
            // A second start waiting for the running copy came later.
            if (!found || e.connectedAtMs < found->connectedAtMs) found = &e;
        }
        return found ? found->instanceId : std::string();
    }

    // Asks another application. False with a sentence for the script.
    bool Request(const std::string& target, const std::string& name, const std::string& verb, JSONValue arguments, int timeoutMs,
                 JSONValue& result, std::string& error, std::string* code = nullptr) {
        UltraMsgMessage reply;
        const UltraMsgResult sent = UltraMsg_Request(endpoint, target, UltraMsgTopics::AppCommandInvoke, Invocation(verb, std::move(arguments)), timeoutMs, reply);
        // A refusal of the application's: an answer that says why. The bus
        // says its own with codes of its own.
        if (const JSONValue* refused = reply.body.Find("error"); refused && (sent || sent.code == UltraMsgResultCode::Unknown)) {
            if (code) *code = refused->Get("code").GetString();
            error = refused->Get("message").GetString();
            return false;
        }
        if (!sent) {
            if (code) *code = sent.code == UltraMsgResultCode::NotHandled ? "NotHandled" : sent.code == UltraMsgResultCode::Timeout ? "Timeout" : "Gone";
            error = sent.code == UltraMsgResultCode::NotHandled ? name + " cannot be controlled by scripts"
                  : sent.code == UltraMsgResultCode::Timeout ? name + " does not answer"
                  : sent.code == UltraMsgResultCode::TooLarge ? "This is too much to give to " + name + " at once"
                  : name + " is not running any more";
            return false;
        }
        result = reply.body.Get("result");
        return true;
    }

    // ----- preparing, on a thread of its own -----
    // Hands `question` to the UI thread and waits for its answer; false when
    // the application ends meanwhile.
    bool AskPerson(const std::function<void(std::function<void(bool)>)>& question) {
        struct Reply { bool there = false, yes = false; };
        const auto reply = std::make_shared<Reply>();
        Post([self = shared_from_this(), question, reply]() {
            question([self, reply](bool yes) {
                {
                    std::lock_guard<std::mutex> lock(self->answerMutex);
                    reply->there = true;
                    reply->yes = yes;
                }
                self->answered.notify_all();
            });
        });
        std::unique_lock<std::mutex> lock(answerMutex);
        answered.wait(lock, [&] { return reply->there || stopped; });
        return reply->there && reply->yes;
    }

    void StartApplication(const std::string& name, std::function<void(bool)> answer) const {
        if (options.startApplication) { options.startApplication(name, std::move(answer)); return; }
        const bool isName = !name.empty() && std::all_of(name.begin(), name.end(), [](unsigned char c) { return std::isalnum(c) || c == ' ' || c == '-' || c == '_'; });
        std::string program = name;
        program.erase(std::remove(program.begin(), program.end(), ' '), program.end());
        const std::string file = isName ? UltraCanvasDesktopShell::FindProgram(program) : std::string();
        if (file.empty()) { answer(false); return; }
        AlertOptions alert;
        alert.severity = AlertSeverity::Question;
        alert.title = options.name;
        alert.heading = TrF("Start {0}?", name);
        alert.message = TrF("The script works with {0}, which is not running.", name);
        alert.details = file;                                // the name is the script's word for it
        alert.buttons = DialogButtons::YesNo;
        alert.parent = FrontWindow();
        alert.onResult = [answer = std::move(answer), program](DialogResult result) {
            answer(result == DialogResult::Yes && UltraCanvasDesktopShell::LaunchProgram(program));
        };
        UltraCanvasAlert::Show(alert);
    }

    // What is in the way; empty when the application is ready.
    std::string MakeReady(const std::string& name, const Progress& progress) {
        const auto say = [&](const std::string& what) { if (progress) Post([progress, what]() { progress(what); }); };
        std::string target = Find(name);
        const bool started = target.empty();
        if (started) {
            if (!AskPerson([self = shared_from_this(), name](std::function<void(bool)> answer) { self->StartApplication(name, std::move(answer)); }))
                return TrF("{0} is not running", name);
            say(TrF("Waiting for {0} to start...", name));
            const auto deadline = Clock::now() + kStartTimeout;
            while (target.empty() && !stopped && Clock::now() < deadline) {
                std::this_thread::sleep_for(milliseconds(200));
                target = Find(name);
            }
            if (target.empty()) return TrF("{0} did not start", name);
        }
        say(TrF("Waiting for {0}: it asks whether it may be controlled from here", name));
        const auto deadline = Clock::now() + seconds(5);
        while (!stopped) {
            JSONValue result;
            std::string error, code;
            if (Request(target, name, "ask", JSONValue::MakeObject(), kPermissionTimeoutMs, result, error, &code))
                return result.Get("allowed").GetBoolean() ? std::string() : TrF("{0} may not be controlled from here: this was not allowed", name);
            // On the bus a moment before it listens.
            if (code == "NotHandled" && started && Clock::now() < deadline) { std::this_thread::sleep_for(milliseconds(200)); continue; }
            if (code == "NotHandled") return TrF("{0} cannot be controlled by scripts", name);
            if (code == "Gone") return TrF("{0} is not running", name);
            return TrF("No answer came from {0}", name);
        }
        return TrF("No answer came from {0}", name);
    }
};

// ===========================================================================
// A CONNECTION
// ===========================================================================

class UltraCanvasScriptBridge::Connection : public IUltraScriptConnection {
public:
    Connection(std::shared_ptr<State> bridge, std::string instance, std::string application, JSONValue begun)
        : state(std::move(bridge)), target(std::move(instance)), name(std::move(application)),
          session(begun.Get("session").GetString()), root(begun.Get("root")) {}

    const JSONValue& Root() const override { return root; }

    bool Ask(const std::string& verb, const JSONValue& arguments, JSONValue& reply, std::string& error) override {
        JSONValue withSession = arguments;
        withSession.Set("session", session);
        const bool before = state->asking.exchange(true);
        const bool done = state->Request(target, name, verb, std::move(withSession), kAskTimeoutMs, reply, error);
        state->asking = before;
        return done;
    }

    bool End(bool keep, std::string& error) override {
        JSONValue arguments = JSONValue::MakeObject();
        arguments.Set("keep", keep);
        JSONValue reply;
        return Ask("end", arguments, reply, error);
    }

private:
    const std::shared_ptr<State> state;
    const std::string target, name, session;
    const JSONValue root;
};

// ===========================================================================
// THE BRIDGE
// ===========================================================================

std::shared_ptr<UltraCanvasScriptBridge> UltraCanvasScriptBridge::Start(UltraCanvasScriptBridgeOptions options) {
    auto state = std::make_shared<State>();
    state->endpoint = options.endpoint;
    state->options = std::move(options);
    UltraMsgEndpointInfo self;
    if (!UltraMsg_GetEndpointInfo(state->endpoint, self)) return nullptr;
    state->instance = self.instanceId;
    UltraMsgSubscribeOptions direct;
    direct.onWorkerThread = true;
    UltraMsgResult error;
    state->subscription = UltraMsg_Subscribe(state->endpoint, UltraMsgTopics::AppCommandInvoke,
        [weak = std::weak_ptr<State>(state)](const UltraMsgMessage& message) { if (const auto now = weak.lock()) now->Take(message); }, direct, &error);
    if (state->subscription == UltraMsgInvalidHandle) {
        debugOutput << state->options.name << ": scripts of other applications: " << error.message << std::endl;
        return nullptr;
    }
    std::shared_ptr<UltraCanvasScriptBridge> bridge(new UltraCanvasScriptBridge());
    bridge->state = std::move(state);
    return bridge;
}

UltraCanvasScriptBridge::~UltraCanvasScriptBridge() {
    Stop();
    if (state->preparing.joinable()) state->preparing.join();
}

void UltraCanvasScriptBridge::Stop() {
    if (state->stopped.exchange(true)) return;
    UltraMsg_Unsubscribe(state->subscription);
    { std::lock_guard<std::mutex> lock(state->mutex); }      // whoever waits has seen it, or waits already
    state->wake.notify_all();
    { std::lock_guard<std::mutex> lock(state->answerMutex); }
    state->answered.notify_all();
    state->EndVisit(false);
}

bool UltraCanvasScriptBridge::IsThisApplication(const std::string& name) const { return IsCalled(name, state->options.appId, state->options.name); }

std::string UltraCanvasScriptBridge::Find(const std::string& name) const { return state->Find(name); }

std::shared_ptr<IUltraScriptConnection> UltraCanvasScriptBridge::Connect(const std::string& name, std::string& error) {
    const std::string target = state->Find(name);
    if (target.empty()) { error = name + " is not running"; return nullptr; }
    JSONValue begun;
    std::string code;
    const bool before = state->asking.exchange(true);
    const bool done = state->Request(target, name, "begin", JSONValue::MakeObject(), kBeginTimeoutMs, begun, error, &code);
    state->asking = before;
    // Prepare() asks for what NamedIn() finds, and a name put together finds none.
    if (code == "NotAllowed") error += ". It asks for that before the script when the name is written out: application(\"" + name + "\")";
    return done ? std::make_shared<Connection>(state, target, name, std::move(begun)) : nullptr;
}

void UltraCanvasScriptBridge::Prepare(const std::vector<std::string>& names, Progress progress, Done done) {
    if (state->stopped || state->isPreparing.exchange(true)) {
        done(Tr("Another script is waiting for an application"));
        return;
    }
    if (state->preparing.joinable()) state->preparing.join();
    state->preparing = std::thread([self = state, names, progress = std::move(progress), done = std::move(done)]() {
        std::string refusal;
        for (const auto& name : names) {
            refusal = self->MakeReady(name, progress);
            if (!refusal.empty()) break;
        }
        self->isPreparing = false;
        if (!self->stopped) self->Post([done, refusal]() { done(refusal); });
    });
}

std::vector<UltraScriptPermission> UltraCanvasScriptBridge::Permissions() const {
    std::vector<UltraMsgPermission> kept;
    UltraMsg_ListPermissions(state->endpoint, kept);
    std::vector<UltraScriptPermission> all;
    for (const auto& k : kept) {
        UltraScriptPermission p;
        p.caller = k.caller;
        p.target = k.target;
        p.from = k.callerName.empty() ? k.caller : k.callerName;
        p.fromProgram = k.callerProgram;
        p.to = k.targetName.empty() ? k.target : k.targetName;
        all.push_back(std::move(p));
    }
    return all;
}

bool UltraCanvasScriptBridge::Revoke(const UltraScriptPermission& permission) {
    return static_cast<bool>(UltraMsg_RevokePermission(state->endpoint, permission.caller, permission.target));
}

} // namespace UltraCanvas

#else

namespace UltraCanvas {

// Built without UltraMessage: no application is reached, and none asks.
struct UltraCanvasScriptBridge::State {};
std::shared_ptr<UltraCanvasScriptBridge> UltraCanvasScriptBridge::Start(UltraCanvasScriptBridgeOptions) { return nullptr; }
UltraCanvasScriptBridge::~UltraCanvasScriptBridge() = default;
void UltraCanvasScriptBridge::Stop() {}
bool UltraCanvasScriptBridge::IsThisApplication(const std::string&) const { return false; }
std::string UltraCanvasScriptBridge::Find(const std::string&) const { return std::string(); }
std::shared_ptr<IUltraScriptConnection> UltraCanvasScriptBridge::Connect(const std::string&, std::string&) { return nullptr; }
void UltraCanvasScriptBridge::Prepare(const std::vector<std::string>&, Progress, Done done) { done(std::string()); }
std::vector<UltraScriptPermission> UltraCanvasScriptBridge::Permissions() const { return {}; }
bool UltraCanvasScriptBridge::Revoke(const UltraScriptPermission&) { return false; }

} // namespace UltraCanvas

#endif
