// core/SmartHomePresenceHook.h
// Version: 1.0.0
// Author: UltraCanvas Framework / ULTRA OS
//
// Where a phone says who is home: a small HTTP listener on the home network.
// Two kinds of caller:
//
//   - a shortcut or automation on the phone (iOS Shortcuts, Android's HTTP
//     Shortcuts or Tasker, a geofence app) that opens a URL on arriving and
//     on leaving:
//       http://<this computer>:<port>/presence?person=Anna&state=home&token=…
//       … &state=away, or &lat=52.52&lon=13.40 for a position;
//   - OwnTracks in its HTTP mode, URL http://<this computer>:<port>/owntracks,
//     the token as the password and the person as the user name: its
//     "location" messages give a position, its "transition" messages for a
//     region named Home an arrival or a departure.
//
// Every request carries the token - ?token=, the password of HTTP Basic
// sign-in, or "Authorization: Bearer" - and is refused without it. Plain HTTP:
// for the home network (or behind a TLS proxy), not the open internet.

#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace UltraCanvas {
namespace SmartHome {

class SmartHomePresenceHook {
public:
    // What one request reports: home or away, or a position.
    struct Report {
        std::string Person;
        std::optional<bool> AtHome;
        bool HasPosition = false;
        double Latitude = 0.0, Longitude = 0.0;
    };
    // Takes a report; false when it could not be used (a position with no
    // home location to measure it from).
    using Sink = std::function<bool(const Report&)>;

    static constexpr size_t kMinTokenLength = 16;

    SmartHomePresenceHook() = default;
    ~SmartHomePresenceHook();
    SmartHomePresenceHook(const SmartHomePresenceHook&) = delete;
    SmartHomePresenceHook& operator=(const SmartHomePresenceHook&) = delete;

    // Listens on every interface of this computer, port 1-65535 (0: one the
    // system picks, see Port). False, with the reason in error, when the
    // token is shorter than kMinTokenLength or the port is taken.
    bool Start(int port, const std::string& token, Sink sink, std::string* error = nullptr);
    void Stop();
    bool IsRunning() const { return running; }
    int Port() const { return boundPort; }

    // One request, whole as it came, in; the whole response out, and in
    // note what came of it ("Anna: home", "the token is missing or wrong").
    // What the listener does with each connection - public for the tests.
    static std::string Handle(const std::string& request, const std::string& token, const Sink& sink,
                              std::string* note = nullptr);

    // The last request that came in, for a settings page to show that the
    // phone gets through, or why it does not.
    struct LastRequest {
        int64_t When = 0;        // seconds since the epoch; 0 none yet
        int HttpStatus = 0;      // the HTTP status answered: 200, 401 ...
        std::string Text;        // what came of it
        int64_t Count = 0;       // requests since Start
    };
    LastRequest Last() const;

    // This computer's IPv4 addresses on its networks (not 127.0.0.1): what a
    // phone puts in the URL.
    static std::vector<std::string> LocalAddresses();

private:
    void Serve();
    void Note(const std::string& answer, const std::string& text);

    std::string token;
    Sink sink;
    std::thread thread;
    std::atomic<bool> running{false};
    std::atomic<bool> stopping{false};
    std::atomic<int> boundPort{0};
    intptr_t listener = -1;
    std::mutex startMutex;
    mutable std::mutex lastMutex;
    LastRequest last;   // guarded by lastMutex
};

}  // namespace SmartHome
}  // namespace UltraCanvas
