// tests/PresenceHookTest.cpp
// Where a phone says who is home: the presence hook's requests (a shortcut's
// URL, a form, OwnTracks' JSON), its token, its limits, a real connection on
// the loopback, and the facade that feeds the reports to the home.

#include "SmartHomePresenceHook.h"
#include "UltraCanvasSmartHome.h"
#include "UltraCanvasTextUtils.h"   // Base64Encode

#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

using namespace UltraCanvas;
using namespace UltraCanvas::SmartHome;

namespace {

int failures = 0;

void Check(bool condition, const char* what) {
    std::printf("%s  %s\n", condition ? "ok  " : "FAIL", what);
    if (!condition) ++failures;
}

const std::string kToken = "0123456789abcdef0123456789abcdef";

int StatusOf(const std::string& response) {
    return response.size() >= 12 ? std::atoi(response.substr(9, 3).c_str()) : 0;
}

std::string Body(const std::string& response) {
    const size_t at = response.find("\r\n\r\n");
    return at == std::string::npos ? std::string() : response.substr(at + 4);
}

std::string Get(const std::string& target, const std::string& headers = "") {
    return "GET " + target + " HTTP/1.1\r\nHost: home\r\n" + headers + "\r\n";
}

std::string Post(const std::string& target, const std::string& type, const std::string& body,
                 const std::string& headers = "") {
    return "POST " + target + " HTTP/1.1\r\nHost: home\r\nContent-Type: " + type + "\r\nContent-Length: " +
           std::to_string(body.size()) + "\r\n" + headers + "\r\n" + body;
}

std::string Basic(const std::string& user, const std::string& password) {
    const std::string pair = user + ":" + password;
    return "Authorization: Basic " + Base64Encode(std::vector<uint8_t>(pair.begin(), pair.end()), false) + "\r\n";
}

// One request over a real connection to the loopback; the whole answer.
std::string Exchange(int port, const std::string& request) {
#ifdef _WIN32
    using Socket = SOCKET;
    const Socket none = INVALID_SOCKET;
#else
    using Socket = int;
    const Socket none = -1;
#endif
    Socket s = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == none) return {};
    sockaddr_in to{};
    to.sin_family = AF_INET;
    to.sin_port = htons(static_cast<uint16_t>(port));
    inet_pton(AF_INET, "127.0.0.1", &to.sin_addr);
    std::string answer;
    if (::connect(s, reinterpret_cast<sockaddr*>(&to), sizeof to) == 0) {
        ::send(s, request.data(), static_cast<int>(request.size()), 0);
        char buffer[4096];
        for (;;) {
            const auto got = ::recv(s, buffer, sizeof buffer, 0);
            if (got <= 0) break;
            answer.append(buffer, static_cast<size_t>(got));
        }
    }
#ifdef _WIN32
    closesocket(s);
#else
    close(s);
#endif
    return answer;
}

}  // namespace

int main() {
#ifdef _WIN32
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
#endif
    std::vector<SmartHomePresenceHook::Report> got;
    bool accept = true;
    const SmartHomePresenceHook::Sink sink = [&](const SmartHomePresenceHook::Report& r) {
        got.push_back(r);
        // As the home does: a position needs its location (accept), home
        // or away is always taken.
        return accept || !r.HasPosition;
    };
    auto handle = [&](const std::string& request, std::string* note = nullptr) {
        return SmartHomePresenceHook::Handle(request, kToken, sink, note);
    };

    // ----- The token: required, and the right one.
    {
        const std::string none = handle(Get("/presence?person=Anna&state=home"));
        Check(StatusOf(none) == 401 && none.find("WWW-Authenticate: Basic") != std::string::npos && got.empty(),
              "no token: 401, asking for sign-in, nothing reported");
        std::string note;
        Check(StatusOf(handle(Get("/presence?person=Anna&state=home&token=0123456789abcdef0123456789abcdee"), &note)) == 401 &&
                  note == "the token is missing or wrong" && got.empty(),
              "a token one character off: 401, and noted why");
        Check(StatusOf(handle(Get("/presence?person=Anna&state=home&token=" + kToken.substr(0, 31)))) == 401,
              "a token one character short: 401");
        Check(StatusOf(SmartHomePresenceHook::Handle(Get("/presence?person=Anna&state=home&token=short"), "short", sink)) == 401,
              "a hook with a token under 16 characters takes nothing, even that token");
    }

    // ----- A shortcut's URL.
    {
        std::string note;
        const std::string r = handle(Get("/presence?person=Anna%20Lena&state=home&token=" + kToken), &note);
        Check(StatusOf(r) == 200 && got.size() == 1 && got[0].Person == "Anna Lena" && got[0].AtHome == true &&
                  !got[0].HasPosition && note == "Anna Lena: home",
              "?person=Anna%20Lena&state=home: Anna Lena is home");
        Check(Body(r).find("\"home\":true") != std::string::npos, "the answer says so, as JSON");
        got.clear();
        handle(Get("/presence/?person=Ben&state=leave&token=" + kToken));
        Check(got.size() == 1 && got[0].AtHome == false, "state=leave: Ben is away (a trailing slash is the same path)");
        got.clear();
        handle(Get("/presence?person=Ben&lat=52.52&lon=13.405&token=" + kToken));
        Check(got.size() == 1 && got[0].HasPosition && !got[0].AtHome && got[0].Latitude == 52.52 && got[0].Longitude == 13.405,
              "lat= and lon=: a position");
        got.clear();
        Check(StatusOf(handle(Get("/presence?person=Ben&state=maybe&token=" + kToken))) == 400 && got.empty(),
              "state=maybe: 400");
        Check(StatusOf(handle(Get("/presence?state=home&token=" + kToken))) == 400, "no person: 400");
        Check(StatusOf(handle(Get("/presence?person=Ben&lat=north&lon=1&token=" + kToken))) == 400, "a latitude that is no number: 400");
        Check(StatusOf(handle(Get("/presence?person=Ben&token=" + kToken))) == 400, "neither a state nor a position: 400");
        Check(StatusOf(handle(Get("/presence?person=" + std::string(65, 'x') + "&state=home&token=" + kToken))) == 400,
              "a name over 64 characters: 400");
        Check(StatusOf(handle(Get("/presence?person=A%0Ab&state=home&token=" + kToken))) == 400,
              "a name with a line break in it: 400");
        Check(got.empty(), "and none of those reached the home");
    }

    // ----- A form, and the token in a header.
    {
        got.clear();
        handle(Post("/presence", "application/x-www-form-urlencoded", "person=Carla&state=home&token=" + kToken));
        Check(got.size() == 1 && got[0].Person == "Carla" && got[0].AtHome == true, "a form: person, state and token in the body");
        got.clear();
        handle(Get("/presence?person=Carla&state=away", "Authorization: Bearer " + kToken + "\r\n"));
        Check(got.size() == 1 && got[0].AtHome == false, "Authorization: Bearer <token>");
        got.clear();
        handle(Get("/presence?state=home", Basic("Dana", kToken)));
        Check(got.size() == 1 && got[0].Person == "Dana", "HTTP Basic sign-in: the user name is the person, the password the token");
        Check(StatusOf(handle(Get("/presence?state=home", Basic("Dana", "wrong-wrong-wrong-wrong")))) == 401,
              "with the wrong password: 401");
    }

    // ----- OwnTracks in HTTP mode.
    {
        got.clear();
        const std::string location = R"({"_type":"location","tid":"an","lat":52.5201,"lon":13.4049,"acc":12,"tst":1765800000})";
        std::string r = handle(Post("/owntracks", "application/json", location, Basic("anna", kToken) + "X-Limit-U: anna\r\nX-Limit-D: phone\r\n"));
        Check(StatusOf(r) == 200 && Body(r) == "[]" && got.size() == 1 && got[0].Person == "anna" && got[0].HasPosition &&
                  got[0].Latitude == 52.5201,
              "a location: the position, and the empty array OwnTracks expects");
        got.clear();
        r = handle(Post("/owntracks", "application/json",
                        R"({"_type":"transition","event":"leave","desc":"Home","lat":52.52,"lon":13.40,"tst":1765800000})",
                        Basic("anna", kToken)));
        Check(StatusOf(r) == 200 && got.size() == 1 && got[0].AtHome == false && !got[0].HasPosition,
              "leaving the region named Home: away");
        got.clear();
        handle(Post("/owntracks", "application/json", R"({"_type":"transition","event":"enter","desc":"Work"})", Basic("anna", kToken)));
        Check(got.empty(), "entering another region: nothing for presence");
        handle(Post("/owntracks", "application/json", R"({"_type":"waypoints","waypoints":[]})", Basic("anna", kToken)));
        Check(got.empty(), "a message of another kind: taken, nothing reported");
        // Without the home's location a position means nothing; the regions
        // the phone says it is in do.
        accept = false;
        got.clear();
        std::string note;
        r = handle(Post("/owntracks", "application/json", R"({"_type":"location","lat":1,"lon":2,"inregions":["home"]})",
                        Basic("anna", kToken)), &note);
        Check(got.size() == 2 && got[1].AtHome == true && StatusOf(r) == 200, "no home location: inregions [home] says home");
        got.clear();
        r = handle(Post("/owntracks", "application/json", R"({"_type":"location","lat":1,"lon":2})", Basic("anna", kToken)), &note);
        Check(StatusOf(r) == 200 && Body(r) == "[]" && note.find("location is not set") != std::string::npos,
              "nor any region: OwnTracks gets its array (it would only send it again), the note says why");
        r = handle(Get("/presence?person=Ben&lat=1&lon=2&token=" + kToken), &note);
        Check(StatusOf(r) == 422, "a shortcut's position the home cannot use: 422");
        accept = true;
        Check(StatusOf(handle(Post("/owntracks", "application/json", "{not json", Basic("anna", kToken)))) == 400,
              "a body that is not JSON: 400");
    }

    // ----- What is not a report.
    {
        Check(StatusOf(handle("PUT /presence HTTP/1.1\r\n\r\n")) == 405, "PUT: 405");
        Check(StatusOf(handle(Get("/other?token=" + kToken))) == 404, "another path: 404");
        Check(StatusOf(handle("hello\r\n\r\n")) == 400, "not HTTP: 400");
    }

    // ----- A real connection on the loopback.
    {
        SmartHomePresenceHook hook;
        std::string error;
        Check(!hook.Start(0, "too-short", sink, &error) && !error.empty() && !hook.IsRunning(),
              "a token under 16 characters: not started, and why");
        Check(hook.Start(0, kToken, sink, &error) && hook.IsRunning() && hook.Port() > 0, "started on a port the system picked");
        got.clear();
        const std::string r = Exchange(hook.Port(), Get("/presence?person=Eve&state=home&token=" + kToken));
        Check(StatusOf(r) == 200 && got.size() == 1 && got[0].Person == "Eve", "a GET over the network reports Eve home");
        SmartHomePresenceHook::LastRequest last = hook.Last();
        Check(last.HttpStatus == 200 && last.Text == "Eve: home" && last.Count == 1 && last.When > 0, "and is the last request, noted");
        const std::string big = "POST /presence HTTP/1.1\r\nContent-Length: 100000\r\n\r\n";
        Check(StatusOf(Exchange(hook.Port(), big)) == 413, "a body over 16 KB: 413, unread");
        const std::string chunked = "POST /presence HTTP/1.1\r\nTransfer-Encoding: chunked\r\n\r\n";
        Check(StatusOf(Exchange(hook.Port(), chunked)) == 411, "a body in chunks: 411");
        const std::string split = Post("/presence", "application/x-www-form-urlencoded", "person=Finn&state=away&token=" + kToken);
        got.clear();
        Check(StatusOf(Exchange(hook.Port(), split)) == 200 && got.size() == 1 && got[0].Person == "Finn", "a POST with its body read whole");
        Check(hook.Last().Count == 4, "four requests since it started");
        hook.Stop();
        Check(!hook.IsRunning() && hook.Port() == 0, "stopped");
        std::printf("      this computer's addresses: %zu\n", SmartHomePresenceHook::LocalAddresses().size());
    }

    // ----- Through the facade: the reports reach the home.
    {
        auto& api = SmartHomeAPI::Instance();
        api.Initialize();
        const std::string token = SmartHomeAPI::NewPresenceToken();
        bool hex = token.size() == 32;
        for (char c : token) hex = hex && std::strchr("0123456789abcdef", c) != nullptr;
        Check(hex && token != SmartHomeAPI::NewPresenceToken(), "NewPresenceToken: 32 hexadecimal characters, new each time");
        std::string error;
        Check(!api.StartPresenceHook(0, "short", &error) && !error.empty(), "the facade refuses a short token");
        Check(api.StartPresenceHook(0, token, &error), "and starts with a good one");
        SmartHomePresenceHookStatus status = api.GetPresenceHookStatus();
        Check(status.Running && status.Port > 0, "its status: running, on a port");
        Exchange(status.Port, Get("/presence?person=Gina&state=home&token=" + token));
        bool home = false;
        for (const auto& p : api.GetPresence()) home = home || (p.Person == "Gina" && p.AtHome);
        Check(home, "Gina reported home over HTTP is home for the automations");
        Exchange(status.Port, Get("/presence?person=Gina&state=away&token=" + token));
        bool away = false;
        for (const auto& p : api.GetPresence()) away = away || (p.Person == "Gina" && !p.AtHome);
        Check(away, "and away when the phone says she left");
        status = api.GetPresenceHookStatus();
        Check(status.Requests == 2 && status.LastStatus == 200 && status.LastResult == "Gina: away", "the status names the last request");
        api.StopPresenceHook();
        Check(!api.GetPresenceHookStatus().Running, "stopped through the facade");
        api.RemovePerson("Gina");
        api.Shutdown();
    }

    if (failures) {
        std::printf("\nFAIL - %d check(s) failed\n", failures);
        return 1;
    }
    std::puts("\nPASS - the presence hook");
    return 0;
}
