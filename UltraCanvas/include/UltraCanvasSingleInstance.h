// include/UltraCanvasSingleInstance.h
// One running copy of an application per user. A second start does not open
// another window: it asks the copy already running to come forward - handing
// it whatever this start was asked for - and quits.
//
//   UltraCanvasSingleInstance instance("org.ultraos.deviceexplorer", "DeviceExplorer");
//   const auto start = instance.Claim();
//   if (start == UltraCanvasSingleInstance::Start::HandedOff) return 0;
//   UltraCanvasApplication app;
//   app.Initialize("DeviceExplorer");
//   if (start == UltraCanvasSingleInstance::Start::AlreadyRunning)
//       return UltraCanvasSingleInstance::RunAlreadyRunningAlert(app, "DeviceExplorer");
//   ... create and show the window ...
//   instance.ListenRaise();      // a later start brings the main window forward
//   app.Run();
//   instance.Close();            // before the windows go
//
// An application that opens files hands the second start's files over
// instead, and the running copy opens them:
//
//   instance.Claim(UltraCanvasSingleInstance::MakeOpenRequest(paths));
//   ...
//   instance.ListenOpen([&](const std::vector<std::string>& paths) { window->OpenFiles(paths); });
//
// Who runs is decided by an operating-system lock (UltraCanvasInstanceLock.h)
// on `<settings folder>/instances/<appId>.lock`, which the system drops when
// the process ends, however it ends: two starts at the same moment can never
// both stay, and a crash never blocks the next start. The request to come
// forward travels over UltraMessage, the per-user message bus, as the topic
// `<appId>.show`; the first copy hosts the bus when nothing else does.
//
// NOT part of the core library: the source is compiled into each application
// that asks for it, with `ultracanvas_single_instance(<target>)`
// (cmake/UltraCanvasSingleInstance.cmake), which also links UltraMessage where
// the build has it. Without UltraMessage the lock still stops a second copy;
// it just cannot bring the first one forward, and Claim() answers
// AlreadyRunning.
//
// An application that runs in the background for a long time - started with
// the desktop, closed only to the tray - would otherwise keep an old build
// running after an update: starting the new one just brought the old window
// forward. Such an application opts in before Claim(), and a start of a newer
// build takes over instead - the older copy quits and this one runs:
//
//   instance.TakeOverOlderCopies(ULTRANOTIFICATIONS_VERSION, true);
//   const auto start = instance.Claim();   // First when it took over
// Version: 1.10.0 - a start takes its monitor along: the window it brings
//                  forward opens, or moves, there (UltraCanvasLaunchScreen.h)
// Version: 1.9.0 - scripts of other applications can control this one, with its
//                  user's leave (UltraCanvasScriptBridge.h, SetScriptable)
// Version: 1.8.0 - TakeOverOlderCopies / SetOnYield / CompareVersions: a newer
//                  build takes over from an older copy instead of raising it
// Version: 1.7.0 - HandOffMessage: the terminal's line about the running copy, translated
// Version: 1.6.0 - RunAlreadyRunningAlert says why the running copy did not come forward
// Version: 1.5.0 - BringToFront brings the window to the virtual desktop in view
// Version: 1.4.0 - the listening copy rejoins the bus when it loses it (the
//                  broker's host ended): a later start is handed over again
//                  instead of saying "already running"
// Version: 1.3.0 - Claim retakes the lock while it waits for an answer, so a
//                  copy still ending does not make it say "already running"
// Version: 1.2.0 - answered from the bus thread; Listen before the start-up
//                  files are opened
// Version: 1.1.0 - MakeOpenRequest / ListenOpen: the second start's files go
//                  to the running copy, as absolute paths
// Version: 1.0.0
// Last Modified: 2026-12-04
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasApplication.h"
#include "UltraCanvasInstanceLock.h"
#include "UltraCanvasScriptBridge.h"
#include "DataFormats/UltraCanvasJSON.h"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace UltraCanvas {

    class UltraCanvasSingleInstance {
    public:
        enum class Start {
            First,           // this process is the application: it holds the lock
            HandedOff,       // another copy runs and took the request: quit
            AlreadyRunning   // another copy runs but did not answer: say so, quit
        };
        using Handler = std::function<void(const JSONValue& request)>;
        using OpenHandler = std::function<void(const std::vector<std::string>& paths)>;

        // `appId` is reverse-DNS ("org.ultraos.deviceexplorer"): the lock
        // file's name and the bus topic come from it. `displayName` is what
        // the "already running" alert and the bus call the application.
        UltraCanvasSingleInstance(std::string appId, std::string displayName);
        ~UltraCanvasSingleInstance();
        UltraCanvasSingleInstance(const UltraCanvasSingleInstance&) = delete;
        UltraCanvasSingleInstance& operator=(const UltraCanvasSingleInstance&) = delete;

        // Takes the lock - in `lockDirectory` when given, else in the per-user
        // settings folder. When another copy holds it, offers it `request`
        // (an object; empty means "just come forward"), waiting up to fifteen
        // seconds for a copy that is still starting. Meanwhile it tries the
        // lock again: a copy whose window has closed but whose process is
        // still ending does not answer, and once it has gone this start is
        // the application (First). A lock that cannot be
        // taken for any other reason (an unwritable folder, a platform
        // without locks) does not stop the start: it answers First.
        Start Claim(const JSONValue& request = JSONValue::MakeObject(),
                    const std::string& lockDirectory = std::string());

        // Before Claim(): this build is `version` (the application's own, from
        // its changelog), and a running copy of an older one hands over to it
        // instead of being brought forward - it quits, and Claim() answers
        // First once it has gone (TookOver() is then true). A running copy of
        // the same or a newer version is brought forward as before. The
        // running copy answers only when it opted in too; a copy built before
        // there was a take-over cannot be asked, and with
        // `endCopiesThatCannotYield` it is ended instead
        // (UltraCanvasDesktopShell::KillProcess: anything it has not saved is
        // lost, so only for an application that holds nothing of its own -
        // without it such a copy is brought forward as before). Also makes
        // this copy, once it listens, give way to a newer start (SetOnYield).
        void TakeOverOlderCopies(std::string version, bool endCopiesThatCannotYield = false);
        // What this copy does, on the UI thread, when a newer start takes
        // over; by default the application exits
        // (UltraCanvasApplicationBase::RequestExit). A program with no
        // application has it run on the bus thread. The newer start waits
        // for this process to end - up to fifteen seconds, as for a copy
        // still starting - so whatever this does must end it.
        void SetOnYield(std::function<void()> onYield);
        // True when Claim() answered First because an older copy gave way
        // (or was ended) for this one.
        bool TookOver() const { return tookOver_; }
        // Compares two versions part by part ("0.1.10" after "0.1.9"; a
        // missing part counts as 0, the letters after a part's digits are
        // ignored): negative when `a` is older than `b`, 0 when the same,
        // positive when newer.
        static int CompareVersions(const std::string& a, const std::string& b);

        // From now on a later start's request arrives in `handler`, on the UI
        // thread. The other start is answered at once from the bus thread,
        // so it quits even while this window is busy; the handler runs when
        // the UI thread is free. Call after the application exists, from the
        // First copy - and before anything at start-up that can block (opening
        // the command line's files can show a native error dialog), so a
        // start made meanwhile is answered.
        void Listen(Handler handler);
        // Listen() with the usual handler: BringToFront().
        void ListenRaise();
        // Listen() for an application that opens files: a later start's
        // files (MakeOpenRequest) arrive in `openPaths`, absolute and UTF-8,
        // and the application opens them - in a new window, a tab, whatever
        // it does with a file - and raises what it opened. A later start
        // without files gets BringToFront() instead.
        void ListenOpen(OpenHandler openPaths);

        // The request for Claim() that carries this start's files:
        // {"paths": [...]}. Each path is made absolute against this
        // process's working folder first - the running copy was started
        // somewhere else - and an argument with "://" in it (a URL) passes
        // through as it is.
        static JSONValue MakeOpenRequest(const std::vector<std::string>& paths);
        // The paths of such a request; empty when it carries none.
        static std::vector<std::string> RequestPaths(const JSONValue& request);
        // While it listens, UltraScripts of other applications can control
        // this one once its user has allowed it, and its own scripts others
        // (UltraCanvasScriptBridge.h). Call with false before Listen() for an
        // application no script should reach.
        void SetScriptable(bool scriptable) { scriptable_ = scriptable; }
        // Stops listening and leaves the bus; no handler runs after it
        // returns. The lock is kept until the object goes, so no second copy
        // slips in while this one shuts down.
        void Close();

        // Restores and raises the application's main window - the first
        // window that is not a dialog - or, when a dialog is open, that
        // dialog, which keeps what is typed in it. A window on another
        // virtual desktop comes to the one in view, where the start that
        // asked for it was made (UltraCanvasWindowBase::MoveToCurrentDesktop).
        static void BringToFront();
        // Says "<displayName> is already running" and runs the event loop
        // until the alert is dismissed. Returns EXIT_SUCCESS, for main().
        // When this process's Claim() answered AlreadyRunning, the alert
        // also says why the running copy's window did not come: the bus's
        // own reason when the bus could not be joined, or that the copy did
        // not answer. In the language of the application (Tr).
        static int RunAlreadyRunningAlert(UltraCanvasApplication& app, const std::string& displayName);

        // What a start says on the terminal about the copy already running,
        // for the applications that are started from one (a resident tool
        // with --background, a command-line request): one line, without the
        // line end, in the person's language. A start that handed over
        // quits before it has an application, so this loads the language
        // itself when nothing has yet (as Initialize() would).
        enum class HandOffNote {
            Running,          // "<name> is already running."
            BroughtForward,   // "<name> is already running: brought it forward."
            RequestTaken,     // "<name> is already running: handed the request to it."
            OpeningHere       // "<name> is already running but did not answer: opening a window here."
        };
        static std::string HandOffMessage(const std::string& displayName,
                                          HandOffNote note = HandOffNote::BroughtForward);

        const std::string& GetAppId() const { return appId_; }

    private:
        // Offers `request` to the running copy until the grace period ends,
        // retaking the lock at `lockPath` between tries: HandedOff, First
        // when the lock came free, else AlreadyRunning.
        Start HandOff(const JSONValue& request, const std::string& lockPath);
        // With TakeOverOlderCopies: asks the copies on the bus to give way to
        // this version. True when one did - or, with
        // endCopiesThatCannotYield_, when the running copy (the one on the
        // bus longest) cannot be asked twice in a row and was ended - and
        // this start now waits for the lock. `skipShow` is set when the
        // show request must wait for the next try: such a copy was seen
        // once and is asked again before anything is handed to it.
        bool AskToYield(const std::vector<std::string>& instances, bool& skipShow);
        // Connects (hosting the bus when nobody does) and subscribes to the
        // show topic with `handler_`; false when the bus cannot be reached.
        // Called with busMutex_ held.
        bool JoinBus(bool quiet);
        // The watch thread: every second, a listener not on the bus - it
        // could not be reached at Listen(), or the subscription was refused -
        // tries again. One that loses the bus later is brought back by its
        // endpoint (UltraMsgConnectOptions::autoReconnect).
        void WatchBus();

        std::string appId_;
        std::string displayName_;
        InstanceLock lock_;
        uint64_t endpoint_ = 0;
        uint64_t subscription_ = 0;
        uint64_t yieldSubscription_ = 0;
        // TakeOverOlderCopies.
        std::string version_;
        bool endCopiesThatCannotYield_ = false;
        bool tookOver_ = false;
        // The running copy that could not be asked to give way on the last
        // try: it is ended only when the next try finds it the same.
        std::string unaskableInstance_;
        // SetOnYield; empty means RequestExit.
        std::shared_ptr<std::function<void()>> onYield_;
        // Set once this copy gave way: a later start's request is then
        // refused, so that start waits for the lock instead of handing over
        // to a copy on its way out.
        std::shared_ptr<std::atomic<bool>> yielded_ = std::make_shared<std::atomic<bool>>(false);
        // Cleared by Close(): a request already queued for the UI thread is
        // then dropped instead of run.
        std::shared_ptr<std::atomic<bool>> live_;
        // What Listen() was given, kept for rejoining the bus.
        std::shared_ptr<Handler> handler_;
        // Scripts of other applications (UltraCanvasScriptBridge.h), from
        // Listen() to Close(), and what ListenOpen() was given for them.
        std::shared_ptr<UltraCanvasScriptBridge> scripts_;
        std::shared_ptr<OpenHandler> open_;
        bool scriptable_ = true;
        std::mutex busMutex_;                 // endpoint_, subscription_ once listening
        std::thread watch_;
        std::mutex watchMutex_;
        std::condition_variable watchWake_;
        bool watchStop_ = false;
    };

} // namespace UltraCanvas
