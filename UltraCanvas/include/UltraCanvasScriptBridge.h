// include/UltraCanvasScriptBridge.h
// Scripts across applications, over UltraMessage: lets the UltraScripts of
// this application work with others (application("UltraPaint")), and those of
// others with this one - once its user has allowed it.
//
// An application does nothing for it: UltraCanvasSingleInstance, which every
// application with one window per user has, starts the bridge on its endpoint
// as it begins to listen (ultracanvas_single_instance() in CMake compiles
// both). What an application adds for scripts beyond its windows it says with
// UltraScriptApplications::SetVisitor (UltraScript/UltraScriptApplications.h).
//
// How two applications talk: the topic app.command.invoke, requests with a
// "verb" and "args" -
//
//     script.ask                                  may I? answered when the user has decided: {allowed}
//     script.begin                                -> {session, root}; refused with "NotAllowed", "Busy"
//     script.get / .set / .run / .same            UltraScriptExchange.h's, with the session
//     script.end    {session, keep}
//
// - and answers {result} or {error: {code, message}}. The permission is kept
// by the message broker, for one application's program file and one target
// (UltraMsg_GrantPermission); `ultramsg permissions` lists them and takes
// them back.
//
// The requests of a script are carried out on the UI thread, one after
// another. While a script works with what the application has open
// (UltraScriptVisit::holdsWindow) the UI thread waits for its next request
// instead of going on: nothing else changes the document between two lines of
// the script, as when a script of the application itself runs. The wait ends
// with the script, or when the other application is gone.
//
// NOT part of the core library, which does not link UltraMessage.
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework
#pragma once

#include "UltraScript/UltraScriptApplications.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {

struct UltraCanvasScriptBridgeOptions {
    uint64_t endpoint = 0;                                   // UltraMsgHandle, connected; the owner closes it
    std::string appId;                                       // "org.ultraos.artcreator"
    std::string name;                                        // "ArtCreator"
    std::function<void()> activate;                          // brings the application to the front
    std::function<void(const std::vector<std::string>&)> open;       // opens files; empty: it opens none

    // For a program without a UltraCanvas application, and for tests. The UI
    // thread, for which PostToUIThread stands when this is empty ...
    std::function<void(std::function<void()>)> post;
    // ... the question whether `caller` may control this application ...
    std::function<void(const std::string& caller, const std::string& program, std::function<void(bool allowed)> answer)> askPermission;
    // ... and the start of an application that does not run: true once it is
    // under way.
    std::function<void(const std::string& name, std::function<void(bool started)> answer)> startApplication;
};

class UltraCanvasScriptBridge : public IUltraScriptTransport {
public:
    // Answers scripts of others from now on. Null when the endpoint does not
    // take the subscription. Making it the transport of this application's
    // own scripts is the caller's: UltraScriptApplications::SetTransport.
    static std::shared_ptr<UltraCanvasScriptBridge> Start(UltraCanvasScriptBridgeOptions options);
    ~UltraCanvasScriptBridge() override;

    // On the UI thread, before the endpoint is disconnected; the bridge itself
    // goes after that. A script at work here is ended, and nothing more is
    // answered.
    void Stop();

    bool IsThisApplication(const std::string& name) const override;
    std::string Find(const std::string& name) const override;
    std::shared_ptr<IUltraScriptConnection> Connect(const std::string& name, std::string& error) override;
    void Prepare(const std::vector<std::string>& names, Progress progress, Done done) override;
    std::vector<UltraScriptPermission> Permissions() const override;
    bool Revoke(const UltraScriptPermission& permission) override;

private:
    UltraCanvasScriptBridge() = default;
    struct State;
    class Connection;
    std::shared_ptr<State> state;
};

} // namespace UltraCanvas
