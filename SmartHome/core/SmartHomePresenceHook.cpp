// core/SmartHomePresenceHook.cpp
// Version: 1.0.0
// Author: UltraCanvas Framework / ULTRA OS
//
// One connection at a time, on the listener's own thread: a phone's report
// is a few hundred bytes, once in a while. Each connection gets five seconds
// and 16 KB, then an answer and the connection closed.

#include "SmartHomePresenceHook.h"

#include "DataFormats/UltraCanvasJSON.h"
#include "UltraCanvasTextUtils.h"   // Base64Decode, TryParseFloat

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <chrono>
#include <cstring>
#include <map>
#include <set>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX   // keep std::min / std::max usable
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace UltraCanvas {
namespace SmartHome {

namespace {

constexpr size_t kMaxRequest = 16 * 1024;
constexpr int kConnectionSeconds = 5;
constexpr size_t kMaxName = 64;

#ifdef _WIN32
using SocketHandle = SOCKET;
const SocketHandle kNoSocket = INVALID_SOCKET;
void CloseSocket(SocketHandle s) { closesocket(s); }
struct WinsockUser {
    WinsockUser() { WSADATA data; WSAStartup(MAKEWORD(2, 2), &data); }
    ~WinsockUser() { WSACleanup(); }
};
#else
using SocketHandle = int;
const SocketHandle kNoSocket = -1;
void CloseSocket(SocketHandle s) { close(s); }
#endif

std::string Lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string Trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

int HexDigit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

// application/x-www-form-urlencoded: '+' a space, %XX a byte.
std::string UrlDecode(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '+') { out += ' '; continue; }
        if (s[i] == '%' && i + 2 < s.size() && HexDigit(s[i + 1]) >= 0 && HexDigit(s[i + 2]) >= 0) {
            out += static_cast<char>(HexDigit(s[i + 1]) * 16 + HexDigit(s[i + 2]));
            i += 2;
            continue;
        }
        out += s[i];
    }
    return out;
}

void ParseForm(const std::string& text, std::map<std::string, std::string>& into) {
    size_t start = 0;
    while (start <= text.size()) {
        size_t end = text.find('&', start);
        if (end == std::string::npos) end = text.size();
        const std::string pair = text.substr(start, end - start);
        if (!pair.empty()) {
            const size_t eq = pair.find('=');
            const std::string key = Lower(UrlDecode(pair.substr(0, eq)));
            const std::string value = eq == std::string::npos ? std::string() : UrlDecode(pair.substr(eq + 1));
            if (!key.empty() && !into.count(key)) into[key] = value;
        }
        start = end + 1;
    }
}

// The same length and every byte compared, whichever differs first.
bool SameSecret(const std::string& a, const std::string& b) {
    unsigned char diff = a.size() == b.size() ? 0 : 1;
    const std::string& longer = a.size() >= b.size() ? a : b;
    for (size_t i = 0; i < longer.size(); ++i) {
        const unsigned char x = i < a.size() ? static_cast<unsigned char>(a[i]) : 0;
        const unsigned char y = i < b.size() ? static_cast<unsigned char>(b[i]) : 0;
        diff |= static_cast<unsigned char>(x ^ y);
    }
    return diff == 0;
}

// A person's name as given: no control characters, at most 64 bytes.
std::string CleanName(const std::string& raw) {
    std::string name = Trim(raw);
    if (name.size() > kMaxName) return {};
    for (char c : name) if (static_cast<unsigned char>(c) < 0x20 || c == 0x7F) return {};
    return name;
}

std::optional<bool> StateWord(const std::string& raw) {
    static const std::set<std::string> home{"home", "arrive", "arrived", "in", "enter", "1", "true", "yes", "on"};
    static const std::set<std::string> away{"away", "leave", "left", "out", "exit", "0", "false", "no", "off"};
    const std::string w = Lower(Trim(raw));
    if (home.count(w)) return true;
    if (away.count(w)) return false;
    return std::nullopt;
}

std::string Response(int status, const std::string& body, bool askSignIn = false) {
    const char* reason = status == 200 ? "OK" : status == 400 ? "Bad Request" : status == 401 ? "Unauthorized"
                       : status == 404 ? "Not Found" : status == 405 ? "Method Not Allowed"
                       : status == 411 ? "Length Required" : status == 413 ? "Payload Too Large"
                       : status == 422 ? "Unprocessable Content" : "Error";
    std::string out = "HTTP/1.1 " + std::to_string(status) + " " + reason + "\r\n";
    out += "Content-Type: application/json\r\n";
    out += "Content-Length: " + std::to_string(body.size()) + "\r\n";
    out += "Cache-Control: no-store\r\n";
    if (askSignIn) out += "WWW-Authenticate: Basic realm=\"SmartHome presence\"\r\n";
    out += "Connection: close\r\n\r\n";
    return out + body;
}

std::string Error(int status, const std::string& message, bool askSignIn = false) {
    JSONValue body = JSONValue::MakeObject();
    body.Set("error", message);
    return Response(status, JSON::Serialize(body), askSignIn);
}

// Where the head of a request ends ("\r\n\r\n", or "\n\n" from a sloppy
// client), npos while it has not.
size_t HeadEnd(const std::string& request, size_t& separator) {
    const size_t crlf = request.find("\r\n\r\n");
    const size_t lf = request.find("\n\n");
    if (crlf != std::string::npos && (lf == std::string::npos || crlf < lf)) { separator = 4; return crlf; }
    separator = 2;
    return lf;
}

struct Request {
    std::string method, path, query, body;
    std::map<std::string, std::string> headers;   // names in lower case
};

// False: not an HTTP request at all.
bool Parse(const std::string& raw, Request& out) {
    size_t separator = 0;
    const size_t end = HeadEnd(raw, separator);
    if (end == std::string::npos) return false;
    const std::string head = raw.substr(0, end);
    out.body = raw.substr(end + separator);
    size_t lineEnd = head.find('\n');
    std::string line = Trim(head.substr(0, lineEnd));
    const size_t sp1 = line.find(' ');
    const size_t sp2 = sp1 == std::string::npos ? std::string::npos : line.find(' ', sp1 + 1);
    if (sp1 == std::string::npos || sp2 == std::string::npos) return false;
    out.method = line.substr(0, sp1);
    std::string target = line.substr(sp1 + 1, sp2 - sp1 - 1);
    if (line.compare(sp2 + 1, 5, "HTTP/") != 0) return false;
    const size_t q = target.find('?');
    out.path = target.substr(0, q);
    out.query = q == std::string::npos ? std::string() : target.substr(q + 1);
    while (lineEnd != std::string::npos) {
        const size_t next = head.find('\n', lineEnd + 1);
        line = head.substr(lineEnd + 1, next == std::string::npos ? std::string::npos : next - lineEnd - 1);
        lineEnd = next;
        const size_t colon = line.find(':');
        if (colon == std::string::npos) continue;
        out.headers[Lower(Trim(line.substr(0, colon)))] = Trim(line.substr(colon + 1));
    }
    return true;
}

// "/presence", "/presence/", "/owntracks/anna/phone" ...: the first segment.
std::string FirstSegment(const std::string& path) {
    const size_t start = path.find_first_not_of('/');
    if (start == std::string::npos) return {};
    const size_t end = path.find('/', start);
    return Lower(path.substr(start, end == std::string::npos ? std::string::npos : end - start));
}

}  // namespace

SmartHomePresenceHook::~SmartHomePresenceHook() { Stop(); }

std::string SmartHomePresenceHook::Handle(const std::string& raw, const std::string& token, const Sink& sink,
                                          std::string* note) {
    auto refuse = [&](int status, const std::string& message, bool askSignIn = false) {
        if (note) *note = message;
        return Error(status, message, askSignIn);
    };
    Request request;
    if (!Parse(raw, request)) return refuse(400, "not an HTTP request");
    if (request.method != "GET" && request.method != "POST") return refuse(405, "GET or POST");
    const std::string where = FirstSegment(request.path);
    const bool ownTracks = where == "owntracks";
    if (where != "presence" && !ownTracks) return refuse(404, "the paths are /presence and /owntracks");

    std::map<std::string, std::string> params;
    ParseForm(request.query, params);
    const std::string contentType = Lower(request.headers["content-type"]);
    const std::string body = Trim(request.body);
    const bool jsonBody = !body.empty() && (contentType.find("json") != std::string::npos || body.front() == '{');
    if (!jsonBody && !body.empty()) ParseForm(body, params);

    // Who is asking, and with what: the token from the query or the form,
    // else the password of Basic sign-in (its user the person), else Bearer.
    std::string given = params.count("token") ? params["token"] : std::string();
    std::string signedInAs;
    const std::string authorization = request.headers["authorization"];
    if (Lower(authorization.substr(0, 6)) == "basic ") {
        const std::vector<uint8_t> decoded = Base64Decode(authorization.substr(6));
        const std::string pair(decoded.begin(), decoded.end());
        const size_t colon = pair.find(':');
        if (colon != std::string::npos) {
            signedInAs = pair.substr(0, colon);
            if (given.empty()) given = pair.substr(colon + 1);
        }
    } else if (Lower(authorization.substr(0, 7)) == "bearer " && given.empty()) {
        given = Trim(authorization.substr(7));
    }
    if (token.size() < kMinTokenLength || !SameSecret(given, token)) return refuse(401, "the token is missing or wrong", true);

    Report report;
    std::string person = params.count("person") ? params["person"] : signedInAs;
    if (person.empty()) person = request.headers["x-limit-u"];   // OwnTracks' user

    if (jsonBody) {
        JSONParseResult parsed;
        const JSONValue message = JSON::Parse(body, &parsed);
        if (!parsed.success || !message.IsObject()) return refuse(400, "the body is not a JSON object");
        const std::string type = message.Get("_type").GetString();
        if (person.empty()) person = message.Get("tid").GetString();   // OwnTracks' two-letter tracker id
        report.Person = CleanName(person);
        if (report.Person.empty()) return refuse(400, "say who: person=, or the user name of the sign-in");
        // OwnTracks wants an array back, of messages for the phone: none.
        const std::string done = ownTracks ? Response(200, "[]") : std::string();
        if (type == "location") {
            const JSONValue& lat = message.Get("lat");
            const JSONValue& lon = message.Get("lon");
            if (!lat.IsNumber() || !lon.IsNumber()) return refuse(400, "a location needs lat and lon");
            report.HasPosition = true;
            report.Latitude = lat.GetNumber();
            report.Longitude = lon.GetNumber();
            if (!sink || !sink(report)) {
                // No home location to measure from: the regions OwnTracks
                // says the phone is in, when it says.
                const JSONValue* regions = message.Find("inregions");
                if (!regions || !regions->IsArray()) {
                    // OwnTracks would send it again and again: taken, and noted.
                    const std::string why = "the home's location is not set, and no region named Home";
                    if (ownTracks) { if (note) *note = why; return done; }
                    return refuse(422, why);
                }
                Report byRegion;
                byRegion.Person = report.Person;
                byRegion.AtHome = std::any_of(regions->GetElements().begin(), regions->GetElements().end(),
                                              [](const JSONValue& r) { return Lower(r.GetString()) == "home"; });
                if (!sink || !sink(byRegion)) return refuse(422, "the report could not be used");
            }
        } else if (type == "transition") {
            // Arriving at or leaving a region; only the one named Home counts.
            if (Lower(Trim(message.Get("desc").GetString())) != "home") {
                if (note) *note = report.Person + ": a region that is not Home";
                return ownTracks ? done : Response(200, "{}");
            }
            const std::optional<bool> state = StateWord(message.Get("event").GetString());
            if (!state) return refuse(400, "a transition is enter or leave");
            report.AtHome = state;
            if (!sink || !sink(report)) return refuse(422, "the report could not be used");
        } else {
            // Waypoints, cards, status: nothing for presence, but taken.
            if (note) *note = report.Person + ": " + (type.empty() ? std::string("a message") : type) + ", nothing for presence";
            return ownTracks ? done : Response(200, "{}");
        }
        if (note) *note = report.Person + (report.AtHome ? (*report.AtHome ? ": home" : ": away") : ": a position");
        if (ownTracks) return done;
    } else {
        report.Person = CleanName(person);
        if (report.Person.empty()) return refuse(400, "say who: person=, or the user name of the sign-in");
        const std::string stateText = params.count("state") ? params["state"] : params["home"];
        double lat = 0, lon = 0;
        const std::string latText = params.count("lat") ? params["lat"] : params["latitude"];
        const std::string lonText = params.count("lon") ? params["lon"] : params["longitude"];
        if (!stateText.empty()) {
            report.AtHome = StateWord(stateText);
            if (!report.AtHome) return refuse(400, "state is home or away");
        } else if (!latText.empty() || !lonText.empty()) {
            if (!TryParseFloat(Trim(latText), lat) || !TryParseFloat(Trim(lonText), lon))
                return refuse(400, "lat and lon are numbers in degrees, with a dot");
            report.HasPosition = true;
            report.Latitude = lat;
            report.Longitude = lon;
        } else {
            return refuse(400, "say state=home or away, or lat= and lon=");
        }
        if (!sink || !sink(report)) {
            return refuse(422, report.HasPosition ? "the home's location is not set, or the position is out of range"
                                                 : "the report could not be used");
        }
    }

    if (note) *note = report.Person + (report.AtHome ? (*report.AtHome ? ": home" : ": away") : ": a position");
    JSONValue answer = JSONValue::MakeObject();
    answer.Set("person", report.Person);
    if (report.AtHome) answer.Set("home", JSONValue(*report.AtHome));
    if (report.HasPosition) answer.Set("position", JSONValue(true));
    return Response(200, JSON::Serialize(answer));
}

bool SmartHomePresenceHook::Start(int port, const std::string& newToken, Sink newSink, std::string* error) {
    std::lock_guard<std::mutex> lock(startMutex);
    Stop();
    auto fail = [&](const std::string& why) { if (error) *error = why; return false; };
    if (newToken.size() < kMinTokenLength) return fail("the token is shorter than 16 characters");
    if (port < 0 || port > 65535) return fail("the port is 1 to 65535");
#ifdef _WIN32
    static WinsockUser winsock;
#endif
    SocketHandle s = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == kNoSocket) return fail("no socket");
    int yes = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&yes), sizeof yes);
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(static_cast<uint16_t>(port));
    if (::bind(s, reinterpret_cast<sockaddr*>(&address), sizeof address) != 0 || ::listen(s, 8) != 0) {
        CloseSocket(s);
        return fail("port " + std::to_string(port) + " is taken");
    }
    sockaddr_in bound{};
    socklen_t length = sizeof bound;
    getsockname(s, reinterpret_cast<sockaddr*>(&bound), &length);
    boundPort = ntohs(bound.sin_port);
    listener = static_cast<intptr_t>(s);
    token = newToken;
    sink = std::move(newSink);
    {
        std::lock_guard<std::mutex> guard(lastMutex);
        last = LastRequest{};
    }
    stopping = false;
    running = true;
    thread = std::thread([this]() { Serve(); });
    return true;
}

void SmartHomePresenceHook::Stop() {
    if (!thread.joinable()) return;
    stopping = true;
    thread.join();
    CloseSocket(static_cast<SocketHandle>(listener));
    listener = -1;
    running = false;
    boundPort = 0;
}

void SmartHomePresenceHook::Serve() {
    const SocketHandle server = static_cast<SocketHandle>(listener);
    while (!stopping) {
        fd_set ready;
        FD_ZERO(&ready);
        FD_SET(server, &ready);
        timeval wait{};
        wait.tv_usec = 250 * 1000;   // a quarter second: Stop is not kept waiting
        if (::select(static_cast<int>(server) + 1, &ready, nullptr, nullptr, &wait) <= 0) continue;
        const SocketHandle client = ::accept(server, nullptr, nullptr);
        if (client == kNoSocket) continue;

        // The request, within five seconds and 16 KB: the head, then as much
        // body as Content-Length says.
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(kConnectionSeconds);
        std::string raw;
        std::string answer;
        char buffer[2048];
        while (!stopping) {
            size_t separator = 0;
            const size_t end = HeadEnd(raw, separator);
            if (end != std::string::npos) {
                Request head;
                Parse(raw.substr(0, end + separator), head);
                if (Lower(head.headers["transfer-encoding"]).find("chunked") != std::string::npos) {
                    answer = Error(411, "send a Content-Length, not chunks");
                    Note(answer, "a request in chunks");
                    break;
                }
                double length = 0;
                if (head.headers.count("content-length") && !TryParseFloat(head.headers["content-length"], length)) length = -1;
                if (length < 0 || length > static_cast<double>(kMaxRequest)) {
                    answer = Error(413, "too big");
                    Note(answer, "a request over 16 KB");
                    break;
                }
                if (raw.size() >= end + separator + static_cast<size_t>(length)) {
                    raw.resize(end + separator + static_cast<size_t>(length));
                    std::string note;
                    answer = Handle(raw, token, sink, &note);
                    Note(answer, note);
                    break;
                }
            }
            if (raw.size() > kMaxRequest) {
                answer = Error(413, "too big");
                Note(answer, "a request over 16 KB");
                break;
            }
            const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now()).count();
            if (left <= 0) { Note("HTTP/1.1 408", "a request that did not finish in five seconds"); break; }
            fd_set in;
            FD_ZERO(&in);
            FD_SET(client, &in);
            timeval slice{};
            slice.tv_usec = static_cast<decltype(slice.tv_usec)>(std::min<long long>(left, 250) * 1000);
            const int r = ::select(static_cast<int>(client) + 1, &in, nullptr, nullptr, &slice);
            if (r < 0) break;
            if (r == 0) continue;
            const auto got = ::recv(client, buffer, sizeof buffer, 0);
            if (got <= 0) break;
            raw.append(buffer, static_cast<size_t>(got));
        }
        size_t sent = 0;
        while (sent < answer.size()) {
#ifdef MSG_NOSIGNAL
            const auto n = ::send(client, answer.data() + sent, static_cast<int>(answer.size() - sent), MSG_NOSIGNAL);
#else
            const auto n = ::send(client, answer.data() + sent, static_cast<int>(answer.size() - sent), 0);
#endif
            if (n <= 0) break;
            sent += static_cast<size_t>(n);
        }
        CloseSocket(client);
    }
}

void SmartHomePresenceHook::Note(const std::string& answer, const std::string& text) {
    int status = 0;
    if (answer.size() >= 12) status = std::atoi(answer.substr(9, 3).c_str());
    std::lock_guard<std::mutex> lock(lastMutex);
    last.When = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    last.HttpStatus = status;
    last.Text = text;
    ++last.Count;
}

SmartHomePresenceHook::LastRequest SmartHomePresenceHook::Last() const {
    std::lock_guard<std::mutex> lock(lastMutex);
    return last;
}

std::vector<std::string> SmartHomePresenceHook::LocalAddresses() {
    std::vector<std::string> out;
#ifdef _WIN32
    static WinsockUser winsock;
    char host[256] = {};
    if (gethostname(host, sizeof host) != 0) return out;
    addrinfo hints{};
    hints.ai_family = AF_INET;
    addrinfo* list = nullptr;
    if (getaddrinfo(host, nullptr, &hints, &list) != 0) return out;
    for (addrinfo* a = list; a; a = a->ai_next) {
        char text[INET_ADDRSTRLEN] = {};
        const auto* in = reinterpret_cast<const sockaddr_in*>(a->ai_addr);
        if (inet_ntop(AF_INET, &in->sin_addr, text, sizeof text) && std::strncmp(text, "127.", 4) != 0 &&
            std::find(out.begin(), out.end(), text) == out.end()) {
            out.push_back(text);
        }
    }
    freeaddrinfo(list);
#else
    ifaddrs* list = nullptr;
    if (getifaddrs(&list) != 0) return out;
    for (ifaddrs* a = list; a; a = a->ifa_next) {
        if (!a->ifa_addr || a->ifa_addr->sa_family != AF_INET) continue;
        if ((a->ifa_flags & IFF_LOOPBACK) || !(a->ifa_flags & IFF_UP)) continue;
        char text[INET_ADDRSTRLEN] = {};
        const auto* in = reinterpret_cast<const sockaddr_in*>(a->ifa_addr);
        if (inet_ntop(AF_INET, &in->sin_addr, text, sizeof text) && std::find(out.begin(), out.end(), text) == out.end())
            out.push_back(text);
    }
    freeifaddrs(list);
#endif
    return out;
}

}  // namespace SmartHome
}  // namespace UltraCanvas
