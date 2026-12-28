// Apps/UltraFiler/UltraFilerConnectionLog.h
// The connection log of UltraFiler's remote drives: every job the drive
// worker runs - opening a folder, an upload, a download, a delete - as a
// session with its lines and its outcome, so a failure can be read
// afterwards with its codes rather than as one line in the status bar. On an
// FTP / SFTP drive the lines are what UltraNet logged: status steps, the
// commands sent, the server's replies, the error. On a cloud drive (Dropbox,
// OneDrive, Google Drive, Nextcloud, WebDAV) they are what UltraCloud logged
// (UltraCloudLog.h): each request, the service's answer with its HTTP status
// and its own reason for a refusal, a renewed sign-in, the pages of a long
// listing, a request to wait.
//
// Two renderings of it, both for the log window's text areas:
//
//   RenderRemoteLogText       the message log, one line per step, the way an
//                             FTP client shows it ("12:03:04  Response:  227
//                             Entering Passive Mode (...)"), oldest first.
//   RenderRemoteErrorsMarkdown the failed sessions as a Markdown report,
//                             newest first: the message, the error class, the
//                             codes (the server's reply, libcurl's error), a
//                             hint at the likely cause, the last steps and
//                             the diagnostics chain.
//
// Everything the log says itself - the labels, the outcomes, the hints, the
// report's headings - is in the user's language (UltraLocalisation, UI-free).
// What a server or a service sent, the commands and libcurl's words stay as
// they came: they are what a support request quotes.
//
// Header-only and free of UltraCloud and of any UI, so
// Tests/FilerConnectionLogTest.cpp checks it on any build. The log itself is
// thread-safe: the worker writes into it while the UI thread reads.
//
// Kept in memory only, and bounded (kMaxSessions, kMaxLinesPerSession): it is
// for the session at hand, not an audit trail, and it never holds a password
// - UltraNet writes PASS as "PASS ********" before a line gets here, and
// UltraCloud logs no header, no body and no query value that carries a token.
// Version: 1.4.0 - the message log and the error report in the user's language
// Version: 1.3.0 - StatusStepText: libcurl's own notes in plain words on the
//                  status line
// Version: 1.2.0 - ShortHttpRequestText for the status line
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework
#pragma once

#include "UltraFilerTextColumns.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <deque>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace UltraCanvas {

// One line of a drive session.
struct RemoteLogLine {
    // Step is an FTP client's "Status:" line; not named so because Xlib
    // #defines Status, and this header is read beside it.
    enum class Kind { Step, Command, Response, Error };
    Kind kind = Kind::Step;
    std::string text;
    int replyCode = 0;       // Response lines: the server's three-digit code
    int transportCode = 0;   // Error lines: libcurl's error number, 0 if none
    int64_t timeMs = 0;      // wall clock, milliseconds since the epoch
};

// One job of the drive worker, from the moment it was taken off the queue.
struct RemoteLogSession {
    uint64_t id = 0;
    std::string drive;        // the drive as the folder tree names it
    std::string server;       // its address; empty for a drive that has none
    std::string operation;    // "Open folder", "Upload", "Download", ...
    std::string target;       // the folder or file, as the server sees it
    // Work nobody was waiting on: a folder fetched ahead, a preview copy.
    // Logged like the rest, but it does not count as an error the user saw.
    bool background = false;
    // A cloud drive's session: its Command lines are HTTP requests, the codes
    // of its Response lines HTTP statuses - which share numbers with FTP's
    // replies (421, 425, 426) and mean something else.
    bool http = false;
    int64_t startedMs = 0;
    int64_t finishedMs = 0;   // 0 while it is still running
    bool failed = false;
    std::string error;        // the message the window showed
    std::string category;     // the error class, in words ("Network", ...)
    std::string diagnostics;  // the transport's "Name: value" lines
    std::vector<RemoteLogLine> lines;
    // Lines left out because the session outgrew kMaxLinesPerSession.
    std::size_t droppedLines = 0;

    bool Running() const { return finishedMs == 0; }

    // The last complete reply the server sent, and its code; 0 / "" if none.
    int LastReplyCode() const {
        for (auto it = lines.rbegin(); it != lines.rend(); ++it)
            if (it->kind == RemoteLogLine::Kind::Response && it->replyCode > 0)
                return it->replyCode;
        return 0;
    }
    std::string LastReply() const {
        for (auto it = lines.rbegin(); it != lines.rend(); ++it)
            if (it->kind == RemoteLogLine::Kind::Response && it->replyCode > 0)
                return it->text;
        return {};
    }
    // Whether the server agreed to passive mode at some point (227 / 229):
    // a timeout after that is a data connection that never carried anything.
    bool EnteredPassiveMode() const {
        for (const RemoteLogLine& l : lines)
            if (l.kind == RemoteLogLine::Kind::Response &&
                (l.replyCode == 227 || l.replyCode == 229))
                return true;
        return false;
    }
    // libcurl's error number from the session's error line; 0 if none.
    int TransportCode() const {
        for (auto it = lines.rbegin(); it != lines.rend(); ++it)
            if (it->kind == RemoteLogLine::Kind::Error && it->transportCode != 0)
                return it->transportCode;
        return 0;
    }
    // The last command sent, without its argument ("MLSD", "STOR"); "" if none.
    std::string LastCommand() const {
        for (auto it = lines.rbegin(); it != lines.rend(); ++it)
            if (it->kind == RemoteLogLine::Kind::Command)
                return it->text.substr(0, it->text.find(' '));
        return {};
    }
};

inline int64_t RemoteLogNowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
}

class RemoteConnectionLog {
public:
    static constexpr std::size_t kMaxSessions = 200;
    static constexpr std::size_t kMaxLinesPerSession = 400;

    // Starts a session from `header` (its id, times and outcome are filled in
    // here) and answers its id.
    uint64_t Begin(RemoteLogSession header) {
        std::lock_guard<std::mutex> lk(mutex_);
        header.id = nextId_++;
        header.startedMs = RemoteLogNowMs();
        header.finishedMs = 0;
        header.failed = false;
        header.lines.clear();
        header.droppedLines = 0;
        sessions_.push_back(std::move(header));
        // The oldest go first. A failure dropped this way stops being
        // counted, so the count always matches what the log can show.
        while (sessions_.size() > kMaxSessions) sessions_.pop_front();
        ++revision_;
        return sessions_.back().id;
    }

    // A line of session `id`; ignored when the session has been dropped.
    void Append(uint64_t id, RemoteLogLine line) {
        std::lock_guard<std::mutex> lk(mutex_);
        RemoteLogSession* s = FindLocked(id);
        if (!s) return;
        if (line.timeMs == 0) line.timeMs = RemoteLogNowMs();
        // A long session keeps its beginning (how it connected) and its end
        // (the error is always the last line): the middle is what goes.
        if (s->lines.size() >= kMaxLinesPerSession &&
            line.kind != RemoteLogLine::Kind::Error) {
            ++s->droppedLines;
        } else {
            s->lines.push_back(std::move(line));
        }
        ++revision_;
    }

    void Finish(uint64_t id, bool failed, const std::string& error,
                const std::string& category, const std::string& diagnostics) {
        std::lock_guard<std::mutex> lk(mutex_);
        RemoteLogSession* s = FindLocked(id);
        if (!s) return;
        s->finishedMs = RemoteLogNowMs();
        if (s->finishedMs <= 0) s->finishedMs = 1;
        s->failed = failed;
        s->error = error;
        s->category = category;
        s->diagnostics = diagnostics;
        ++revision_;
    }

    std::vector<RemoteLogSession> Snapshot() const {
        std::lock_guard<std::mutex> lk(mutex_);
        return {sessions_.begin(), sessions_.end()};
    }

    // The failures somebody was waiting on: background work does not count.
    std::size_t ErrorCount() const {
        std::lock_guard<std::mutex> lk(mutex_);
        std::size_t n = 0;
        for (const RemoteLogSession& s : sessions_)
            if (s.failed && !s.background) ++n;
        return n;
    }

    std::size_t SessionCount() const {
        std::lock_guard<std::mutex> lk(mutex_);
        return sessions_.size();
    }

    // Changes on every write, so a reader can tell whether to render again.
    uint64_t Revision() const {
        std::lock_guard<std::mutex> lk(mutex_);
        return revision_;
    }

    void Clear() {
        std::lock_guard<std::mutex> lk(mutex_);
        sessions_.clear();
        ++revision_;
    }

private:
    RemoteLogSession* FindLocked(uint64_t id) {
        // Nearly always the newest one.
        for (auto it = sessions_.rbegin(); it != sessions_.rend(); ++it)
            if (it->id == id) return &*it;
        return nullptr;
    }

    mutable std::mutex mutex_;
    std::deque<RemoteLogSession> sessions_;
    uint64_t nextId_ = 1;
    uint64_t revision_ = 0;
};

// ===== RENDERING =====

// "12:03:04", in local time.
inline std::string FormatRemoteLogClock(int64_t ms) {
    const std::time_t t = static_cast<std::time_t>(ms / 1000);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    char buf[16];
    std::snprintf(buf, sizeof buf, "%02d:%02d:%02d", tm.tm_hour, tm.tm_min, tm.tm_sec);
    return buf;
}

// "850 ms", "31.2 s", "4 min 05 s", with the units and the decimal mark of
// the user's language. The tenths are cut off, not rounded.
inline std::string FormatRemoteLogDuration(int64_t ms) {
    if (ms < 0) ms = 0;
    if (ms < 1000) return TrF("{0} ms", ms);
    if (ms < 60000)
        return TrF("{0} s", std::to_string(ms / 1000) + UltraLocalisation::DecimalSeparator() +
                            std::to_string((ms % 1000) / 100));
    const int64_t seconds = ms / 1000;
    const int64_t rest = seconds % 60;
    return TrF("{0} min {1} s", seconds / 60, (rest < 10 ? "0" : "") + std::to_string(rest));
}

// "Status:", "Response:" ... - what kind of line it is, as an FTP client says
// it. A cloud drive's commands are requests (`http`).
inline std::string RemoteLogKindName(RemoteLogLine::Kind kind, bool http = false) {
    switch (kind) {
        case RemoteLogLine::Kind::Step:     return Tr("Status:");
        case RemoteLogLine::Kind::Command:  return http ? Tr("Request:") : Tr("Command:");
        case RemoteLogLine::Kind::Response: return Tr("Response:");
        case RemoteLogLine::Kind::Error:    return Tr("Error:");
    }
    return {};
}

// Those names padded to the widest of them, so the texts behind them line up
// the way they do in an FTP client: "Status:   ". Made once for a log of
// thousands of lines, in the language on show when it is written.
struct RemoteLogLabels {
    std::string step, command, request, response, error;

    RemoteLogLabels()
        : step(RemoteLogKindName(RemoteLogLine::Kind::Step)),
          command(RemoteLogKindName(RemoteLogLine::Kind::Command)),
          request(RemoteLogKindName(RemoteLogLine::Kind::Command, /*http=*/true)),
          response(RemoteLogKindName(RemoteLogLine::Kind::Response)),
          error(RemoteLogKindName(RemoteLogLine::Kind::Error)) {
        std::size_t width = 0;
        for (const std::string* label : {&step, &command, &request, &response, &error})
            width = std::max(width, TextColumns(*label));
        for (std::string* label : {&step, &command, &request, &response, &error})
            *label = PadColumnsRight(ColumnText(*label), width + 1);
    }

    const std::string& Of(RemoteLogLine::Kind kind, bool http) const {
        switch (kind) {
            case RemoteLogLine::Kind::Step:     return step;
            case RemoteLogLine::Kind::Command:  return http ? request : command;
            case RemoteLogLine::Kind::Response: return response;
            case RemoteLogLine::Kind::Error:    break;
        }
        return error;
    }
};

// A step of the connection as the status line shows it. Most are the
// client's own words ("Retrieving directory listing...", "Logged in"), but
// libcurl adds notes of its own that read as its internals, not as what is
// happening - "We are completely uploaded and fine" while the server takes
// the last of an upload: those are said in plain words. The connection log
// keeps libcurl's note as it was.
inline std::string StatusStepText(const std::string& step) {
    static const std::string kUploaded = "We are completely uploaded and fine";
    if (step.compare(0, kUploaded.size(), kUploaded) == 0) return Tr("Finishing the upload...");
    return step;
}

// A cloud drive's request as the status line shows it: the method, the host
// and the end of the path, without the scheme and the query -
//   "POST https://api.dropboxapi.com/2/files/list_folder"
//       -> "POST api.dropboxapi.com/2/files/list_folder"
//   "PROPFIND https://cloud.example.org/remote.php/dav/files/erika/Fotos%20Mai/"
//       -> "PROPFIND cloud.example.org/.../erika/Fotos Mai/"
// A path of more than three parts keeps its last two, percent-decoded, so the
// folder or file the request is about stays readable. The connection log
// keeps the whole URL.
inline std::string ShortHttpRequestText(const std::string& request) {
    const std::size_t space = request.find(' ');
    if (space == std::string::npos) return request;
    std::string url = request.substr(space + 1);
    if (const std::size_t scheme = url.find("://"); scheme != std::string::npos)
        url.erase(0, scheme + 3);
    if (const std::size_t query = url.find_first_of("?#"); query != std::string::npos)
        url.erase(query);
    const std::size_t slash = url.find('/');
    if (slash == std::string::npos) return request.substr(0, space + 1) + url;
    const std::string host = url.substr(0, slash);
    std::string path = url.substr(slash);
    const bool folder = path.size() > 1 && path.back() == '/';

    std::vector<std::string> parts;
    for (std::size_t at = 0; at < path.size();) {
        std::size_t next = path.find('/', at);
        if (next == std::string::npos) next = path.size();
        if (next > at) parts.push_back(path.substr(at, next - at));
        at = next + 1;
    }
    auto hex = [](char c) {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    auto decode = [&hex](const std::string& part) {
        std::string out;
        for (std::size_t i = 0; i < part.size(); ++i) {
            if (part[i] == '%' && i + 2 < part.size() && hex(part[i + 1]) >= 0 &&
                hex(part[i + 2]) >= 0) {
                out.push_back(static_cast<char>(hex(part[i + 1]) * 16 + hex(part[i + 2])));
                i += 2;
            } else {
                out.push_back(part[i]);
            }
        }
        return out;
    };
    std::string shown;
    if (parts.size() <= 3) {
        for (const std::string& part : parts) shown += "/" + decode(part);
    } else {
        shown = "/.../" + decode(parts[parts.size() - 2]) + "/" + decode(parts.back());
    }
    if (folder || shown.empty()) shown += "/";
    return request.substr(0, space + 1) + host + shown;
}

// One line as the message log shows it.
inline std::string FormatRemoteLogLine(const RemoteLogLine& line, const RemoteLogLabels& labels,
                                       bool http = false) {
    std::string out = FormatRemoteLogClock(line.timeMs) + "  " + labels.Of(line.kind, http) +
                      line.text;
    if (line.kind == RemoteLogLine::Kind::Error && line.transportCode != 0)
        out += "  [" + ColumnText(TrF("libcurl error {0}", line.transportCode)) + "]";
    return ColumnLine(out);
}

// "Open folder /pub on Backup NAS (ftp://files.example.org)".
inline std::string DescribeRemoteSession(const RemoteLogSession& s) {
    std::string out = s.operation;
    if (!s.target.empty()) out += " " + LeftToRightBeside(s.target, s.operation);
    if (!s.drive.empty())
        out = LocalisationDetail::Substitute(TrC("connection log", "{0} on {1}"), {out, s.drive});
    if (!s.server.empty() && s.server != s.drive) out += " (" + s.server + ")";
    if (s.background) out += " - " + Tr("in the background");
    return out;
}

// The message log: each session as a header line, its lines, and how it
// ended. Oldest first, like any log.
inline std::string RenderRemoteLogText(const std::vector<RemoteLogSession>& sessions) {
    if (sessions.empty())
        return Tr("No connections yet. Open a folder on an FTP, SFTP or cloud drive and "
                  "every step of the connection is listed here.") + "\n";
    const RemoteLogLabels labels;
    // Where the middle of an overlong session was left out.
    auto leftOut = [](std::size_t lines) {
        return ColumnLine("          ... " +
                          ColumnText(TrN("{n} line left out", "{n} lines left out",
                                         static_cast<long long>(lines)))) + "\n";
    };
    std::string out;
    for (const RemoteLogSession& s : sessions) {
        out += ColumnLine("--- " + FormatRemoteLogClock(s.startedMs) + "  " +
                          ColumnText(DescribeRemoteSession(s)) + " ---") + "\n";
        for (std::size_t i = 0; i < s.lines.size(); ++i) {
            if (s.droppedLines > 0 && i + 1 == s.lines.size() &&
                s.lines[i].kind == RemoteLogLine::Kind::Error)
                out += leftOut(s.droppedLines);
            out += FormatRemoteLogLine(s.lines[i], labels, s.http) + "\n";
        }
        if (s.droppedLines > 0 && (s.lines.empty() ||
                                   s.lines.back().kind != RemoteLogLine::Kind::Error))
            out += leftOut(s.droppedLines);
        // A session still running is the last one, and its lines are still
        // coming: nothing closes it yet, so the text only ever grows at the
        // end and a view can follow it.
        if (s.Running()) continue;
        const std::string took = FormatRemoteLogDuration(s.finishedMs - s.startedMs);
        out += ColumnLine(FormatRemoteLogClock(s.finishedMs) + "  " +
                          ColumnText(s.failed ? TrF("Failed after {0}: {1}", took, s.error)
                                              : TrF("Done in {0}", took))) + "\n\n";
    }
    return out;
}

// Text that goes into Markdown prose or a table cell as it is: the characters
// that would start emphasis, code, a link, a formula or a cell break are
// escaped, and a line break becomes a space.
inline std::string EscapeRemoteLogMarkdown(const std::string& text) {
    std::string out;
    out.reserve(text.size() + 8);
    for (char c : text) {
        switch (c) {
            case '\\': case '*': case '_': case '`': case '[': case ']':
            case '$': case '|': case '<': case '>': case '#':
                out.push_back('\\');
                out.push_back(c);
                break;
            case '\r': break;
            case '\n': out.push_back(' '); break;
            default: out.push_back(c);
        }
    }
    return out;
}

// Text for a fenced code block: a run of three backticks would end the block.
inline std::string FenceSafe(const std::string& text) {
    std::string out = text;
    for (std::size_t at = out.find("```"); at != std::string::npos; at = out.find("```", at))
        out.replace(at, 3, "'''");
    return out;
}

// The likely cause of a failed cloud drive session, from the HTTP status of
// the service's last answer; "" when nothing more specific than the message
// itself can be said.
inline std::string RemoteHttpFailureHint(const RemoteLogSession& s) {
    // Google Drive says it is throttling with a 403; the message says so - in
    // UltraCloud's own words, which stand in every language beside the
    // translated sentence (CloudFailureText).
    if (s.error.find("limiting requests") != std::string::npos)
        return Tr("The service is limiting how many requests this account may make. Wait the "
                  "time it asks for and try again; opening fewer folders at once helps.");
    switch (s.LastReplyCode()) {
        case 0:
            if (s.failed && !s.lines.empty() &&
                s.lines.back().kind == RemoteLogLine::Kind::Error)
                return Tr("The service could not be reached. Check that this computer is "
                          "online, and that no proxy or firewall is in the way.");
            return {};
        case 400:
            return Tr("The service did not accept the request - often a file or folder name "
                      "it does not allow.");
        case 401:
            return Tr("The service no longer accepts the drive's sign-in: the access was "
                      "revoked, the password or app password changed, or the sign-in expired. "
                      "Sign in to the drive again.");
        case 403:
            return Tr("The service refused: this account may not use that file or folder, or "
                      "UltraFiler was not given access to it when the drive was signed in.");
        case 404:
            return Tr("The file or folder is not there any more - moved, renamed or deleted "
                      "elsewhere. Refresh the folder.");
        case 409:
            return Tr("The service refused because of a conflict: an item of that name already "
                      "exists, or a folder on the way is missing.");
        case 412: case 423:
            return Tr("The file is locked, or someone changed it meanwhile. Try again in a "
                      "moment.");
        case 413:
            return Tr("The file is larger than the service accepts.");
        case 429:
            return Tr("The service is limiting how many requests this account may make. Wait the "
                      "time it asks for and try again; opening fewer folders at once helps.");
        case 500: case 502: case 503: case 504:
            return Tr("The service itself had a problem, or is overloaded. Try again in a while; "
                      "if it lasts, the service's status page may say why.");
        case 507:
            return Tr("The drive is full: the account's storage is used up.");
        default: break;
    }
    return {};
}

// A sentence on the likely cause of a failed session, from the server's last
// reply and libcurl's error; "" when nothing more specific than the message
// itself can be said.
inline std::string RemoteFailureHint(const RemoteLogSession& s) {
    if (s.http) return RemoteHttpFailureHint(s);
    const int reply = s.LastReplyCode();
    const int curl = s.TransportCode();
    const std::string command = s.LastCommand();
    const bool dataCommand = command == "MLSD" || command == "LIST" || command == "NLST" ||
                             command == "RETR" || command == "STOR" || command == "APPE";
    switch (curl) {
        case 6:
            return Tr("The server's name could not be found. Check the address in the "
                      "drive's settings, and that this computer is online.");
        case 7:
            return Tr("Nothing answered at that address and port. Check the port, and "
                      "that the server is running and can be reached from this network.");
        case 9:
            return Tr("The server would not let this account into that folder.");
        case 28:
            // libcurl sends TYPE between PASV and the listing, so the last
            // reply is usually "200 Type set" - what matters is that passive
            // mode was granted and a listing or transfer was asked for.
            if (s.EnteredPassiveMode() && dataCommand)
                return Tr("The server accepted passive mode, but no data arrived on the "
                          "data connection. That is usually a firewall or NAT between this "
                          "computer and the server blocking the data connection (the server "
                          "needs its passive port range open), or an overloaded server.");
            if (reply == 0)
                return Tr("The server did not answer. Check the address and port, and "
                          "that no firewall is dropping the connection.");
            return Tr("The server stopped answering part way through.");
        case 35: case 60: case 77:
            return Tr("The secure (TLS) connection could not be set up: the server's "
                      "certificate is not trusted here, or it does not offer TLS on this port.");
        case 64:
            return Tr("The server does not offer FTP over TLS. Use an ftp:// address if an "
                      "unencrypted connection is acceptable.");
        case 67:
            return Tr("The server refused the user name or password. Check them in the "
                      "drive's settings.");
        case 79:
            return Tr("The SSH session failed: check the user name and password, and the "
                      "port (SFTP is usually 22).");
        default: break;
    }
    switch (reply) {
        case 421: return Tr("The server closed the connection - it may allow only so many "
                            "connections at once, or be shutting down.");
        case 425: case 426:
            return Tr("The data connection could not be opened or was cut - often a "
                      "firewall or NAT in the way of passive mode.");
        case 450: case 550:
            return Tr("The server refused that file or folder: it is missing, or this "
                      "account may not use it.");
        case 452: case 552:
            return Tr("The server is out of space, or the account's quota is used up.");
        case 530:
            return Tr("The server refused the sign-in. Check the user name and password in "
                      "the drive's settings.");
        case 553:
            return Tr("The server does not allow that file name.");
        default: break;
    }
    return {};
}

// The failed sessions as a Markdown report, newest first.
inline std::string RenderRemoteErrorsMarkdown(const std::vector<RemoteLogSession>& sessions) {
    std::size_t failures = 0, finished = 0;
    for (const RemoteLogSession& s : sessions) {
        if (!s.Running()) ++finished;
        if (s.failed) ++failures;
    }
    std::string out = "# " + Tr("Remote drive errors") + "\n\n";
    if (sessions.empty()) {
        out += Tr("No connections yet.") + "\n";
        return out;
    }
    const std::string since = FormatRemoteLogClock(sessions.front().startedMs);
    if (failures == 0 && finished == 0) {
        // The first one is still under way: neither worked nor failed.
        out += Tr("No connections yet.") + "\n";
        return out;
    }
    if (failures == 0) {
        out += LocalisationDetail::Substitute(
                       TrN("No errors - {n} connection since {0} worked.",
                           "No errors - all {n} connections since {0} worked.",
                           static_cast<long long>(finished)), {since}) + "\n";
        return out;
    }
    out += LocalisationDetail::Substitute(
                   TrN("{0} of {n} connection since {1} failed, newest first.",
                       "{0} of {n} connections since {1} failed, newest first.",
                       static_cast<long long>(sessions.size())),
                   {std::to_string(failures), since}) + " " +
           TrF("Every step of every connection is on the {0} tab.",
               "*" + EscapeRemoteLogMarkdown(Tr("Message log")) + "*") + "\n\n";

    const RemoteLogLabels labels;
    // One row of a failure's table.
    auto row = [](const std::string& name, const std::string& value) {
        return "| " + EscapeRemoteLogMarkdown(name) + " | " + EscapeRemoteLogMarkdown(value) +
               " |\n";
    };

    for (auto it = sessions.rbegin(); it != sessions.rend(); ++it) {
        const RemoteLogSession& s = *it;
        if (!s.failed) continue;
        // "Open folder /pub"
        const std::string what =
                s.operation +
                (s.target.empty() ? "" : " " + LeftToRightBeside(s.target, s.operation));
        out += "## " + EscapeRemoteLogMarkdown(FormatRemoteLogClock(s.finishedMs) + " - " + what +
                                               (s.drive.empty() ? "" : " - " + s.drive)) +
               "\n\n";
        out += "**" + EscapeRemoteLogMarkdown(s.error.empty() ? Tr("Failed") : s.error) + "**\n\n";

        out += row(Tr("Field"), Tr("Value")) + "|---|---|\n";
        std::string drive = s.drive;
        if (!s.server.empty() && s.server != s.drive)
            drive += drive.empty() ? s.server : " - " + s.server;
        if (!drive.empty()) out += row(Tr("Drive"), drive);
        out += row(Tr("Operation"),
                   what + (s.background ? " (" + Tr("in the background") + ")" : ""));
        if (!s.category.empty()) out += row(Tr("Error class"), s.category);
        std::string codes;
        if (const int curl = s.TransportCode(); curl != 0)
            codes += TrF("libcurl error {0}", curl);
        if (const int reply = s.LastReplyCode(); reply != 0)
            codes += (codes.empty() ? "" : ", ") +
                     (s.http ? TrF("HTTP status {0}", reply)
                             : TrF("last server reply {0}", reply));
        if (!codes.empty()) out += row(Tr("Error codes"), codes);
        if (const std::string reply = s.LastReply(); !reply.empty())
            out += row(s.http ? Tr("Last answer") : Tr("Last server reply"), reply);
        out += row(Tr("When"), TrF("{0}, failed after {1}", FormatRemoteLogClock(s.startedMs),
                                   FormatRemoteLogDuration(s.finishedMs - s.startedMs))) + "\n";

        if (const std::string hint = RemoteFailureHint(s); !hint.empty())
            out += "**" + EscapeRemoteLogMarkdown(Tr("Likely cause:")) + "** " +
                   EscapeRemoteLogMarkdown(hint) + "\n\n";

        if (!s.lines.empty()) {
            out += "**" + EscapeRemoteLogMarkdown(Tr("Last steps")) + "**\n\n```text\n";
            const std::size_t kShown = 12;
            const std::size_t from = s.lines.size() > kShown ? s.lines.size() - kShown : 0;
            for (std::size_t i = from; i < s.lines.size(); ++i)
                out += FenceSafe(FormatRemoteLogLine(s.lines[i], labels, s.http)) + "\n";
            out += "```\n\n";
        }
        if (!s.diagnostics.empty()) {
            out += "**" + EscapeRemoteLogMarkdown(Tr("Diagnostics")) + "**\n\n```text\n" +
                   FenceSafe(s.diagnostics);
            if (s.diagnostics.back() != '\n') out += "\n";
            out += "```\n\n";
        }
    }
    return out;
}

} // namespace UltraCanvas
