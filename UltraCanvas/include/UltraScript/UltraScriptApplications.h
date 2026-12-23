// include/UltraScript/UltraScriptApplications.h
// Other applications in a script: application("UltraPaint"), and what an
// application gives a script that comes from another.
//
// An application that runs scripts:
//
//     const auto wanted = UltraScriptApplications::NamedIn(script);
//     UltraScriptApplications::Prepare(wanted, showProgress, [=](const std::string& refusal) {
//         if (!refusal.empty()) return ShowError(refusal);        // not there, not allowed
//         UltraScriptEnvironment names;
//         UltraScriptApplications others("ArtCreator");
//         others.AddTo(names);                                    // application()
//         UltraScriptResult result = UltraScriptExecutor(names).Execute(script);
//         others.End(result);                                     // before its own work is kept
//     });
//
// Prepare starts what is not running, with the person's leave, and has each
// application ask whether this one may control it - once: the answer is kept.
//
// An application that has objects of its own says so once, at the start:
//
//     UltraScriptApplications::SetVisitor([](UltraScriptVisit& visit) { ... });
//
// One that does not is controlled by its windows (UltraScriptInterface.h).
//
// What carries it all is the transport: UltraCanvasScriptBridge over
// UltraMessage in every application with a single instance
// (UltraCanvasSingleInstance.h). Where there is none - a browser, a phone -
// application() says that no other application can be reached.
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework
#pragma once

#include "DataFormats/UltraCanvasJSON.h"
#include "UltraScript/UltraScriptExchange.h"

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {

// ===== A SCRIPT OF ANOTHER APPLICATION, AT WORK IN THIS ONE =====
struct UltraScriptVisit {
    std::string from;                                        // the application the script runs in
    std::shared_ptr<UltraScriptEnvironment> names;           // to add the application's own to; empty but for the library

    // The script is about to use one of these for the first time. A reason
    // refuses it.
    std::function<std::string()> begin;
    // It has ended, after a begin: its work stays, or goes as if it had never
    // been. Also called, with false, when the other application is gone.
    std::function<void(bool keep)> end;
    // Nothing else reaches the application between begin and end, as while a
    // script of its own runs: no event, no timer, no window.
    bool holdsWindow = true;
};
using UltraScriptVisitor = std::function<void(UltraScriptVisit& visit)>;

// ===== THE TRANSPORT =====
class IUltraScriptConnection {
public:
    virtual ~IUltraScriptConnection() = default;
    virtual const JSONValue& Root() const = 0;               // UltraScriptExporter::Root of the other one
    virtual bool Ask(const std::string& verb, const JSONValue& arguments, JSONValue& reply, std::string& error) = 0;
    virtual bool End(bool keep, std::string& error) = 0;
};

// "from" may control "to": its user has allowed it, in "to".
struct UltraScriptPermission {
    std::string from, fromProgram, to;                       // names to show, and the program file
    std::string caller, target;                              // the transport's own
};

class IUltraScriptTransport {
public:
    using Progress = std::function<void(const std::string& what)>;
    using Done = std::function<void(const std::string& refusal)>;
    virtual ~IUltraScriptTransport() = default;
    virtual bool IsThisApplication(const std::string& name) const = 0;
    // Which running application this name means - the same text for all the
    // names it goes by; empty when it does not run.
    virtual std::string Find(const std::string& name) const = 0;
    // Null with the reason. The application must run and have allowed it.
    virtual std::shared_ptr<IUltraScriptConnection> Connect(const std::string& name, std::string& error) = 0;
    // Both callbacks on the UI thread, `done` once.
    virtual void Prepare(const std::vector<std::string>& names, Progress progress, Done done) = 0;
    // What has been allowed on this computer, between any applications.
    virtual std::vector<UltraScriptPermission> Permissions() const = 0;
    virtual bool Revoke(const UltraScriptPermission& permission) = 0;
};

// ===== FOR ONE RUN OF A SCRIPT =====
class UltraScriptApplications {
public:
    // `thisApplication`: application() of that name is the application the
    // script runs in, with the names of its own scripts.
    explicit UltraScriptApplications(std::string thisApplication) : own(std::move(thisApplication)) {}
    ~UltraScriptApplications();                              // as End(false)
    UltraScriptApplications(const UltraScriptApplications&) = delete;
    UltraScriptApplications& operator=(const UltraScriptApplications&) = delete;

    // The function application(), and the classes behind it for the
    // dictionary. Last, when `names` has everything else; `names` must live
    // as long as the script runs.
    void AddTo(UltraScriptEnvironment& names);
    // Tells every application the script worked with that it has ended, and
    // whether its work is kept. An application that cannot be told any more
    // makes a success a failure: what this one did is then not kept either.
    void End(UltraScriptResult& result);

    // ----- before a run -----
    static bool CanReach();                                  // whether there is a transport
    // The applications a script names in so many words: application("X").
    static std::vector<std::string> NamedIn(const UltraScriptProgram& program);
    static std::vector<std::string> NamedIn(const std::string& script);
    // With nothing to prepare `done` is called at once.
    static void Prepare(const std::vector<std::string>& names, IUltraScriptTransport::Progress progress, IUltraScriptTransport::Done done);

    // ----- this application, for scripts of others -----
    static void SetVisitor(UltraScriptVisitor visitor);
    static const UltraScriptVisitor& Visitor();

    static void SetTransport(std::shared_ptr<IUltraScriptTransport> transport);
    static std::shared_ptr<IUltraScriptTransport> Transport();

private:
    UltraScriptValue Open(UltraScriptCall& call, const std::string& name);

    struct Opened {
        std::shared_ptr<IUltraScriptConnection> connection;
        std::shared_ptr<UltraScriptImporter> importer;
    };
    std::string own;
    const UltraScriptEnvironment* names = nullptr;
    UltraScriptValue ownObject;
    std::map<std::string, Opened> open;                      // by what the transport finds under the name
    std::map<std::string, std::string> found;                // that, by the names the script uses
};

} // namespace UltraCanvas
