// UltraCloud/providers/UltraCloudFtp.cpp
// Version: 0.9.1 - a failure's reason in the person's language too (Result::localMessage)
// Version: 0.9.0 - an upload past the account's allocation (552) is StorageFull
// Version: 0.8.0 - FtpServerOf / FtpServerUrl / FtpDefaultPort for a form that
//                  asks for the protocol, the host and the port; Verify
//                  refuses a scheme the provider does not speak
// Version: 0.8.0 - a transfer keeps the file's date: the upload dates the file it
//                  wrote (MFMT / SFTP mtime), the download gives the copy the server's
// Version: 0.7.0 - a download continues a partial copy (SetThreadDownloadContinues)
// Version: 0.6.0 - partialUploadsRemain; an upload reports when the server
//                  created the file, or refused to (internal::UploadReport)
// Version: 0.5.0 - a transfer called off is Cancelled, not a server refusal
// Version: 0.4.0 - SFTP with a private key (Credentials::privateKeyFile)
// Version: 0.2.0 - a failure carries UltraNet's diagnostics
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework / ULTRA OS
#include <UltraCloud/UltraCloudFtp.h>

// NormalizePath / EncodePath / JoinUrl are generic path helpers that happen to
// be declared with the WebDAV provider, which is where they were first needed.
// Reused rather than written again: they are tested on their own, and two
// copies of percent-encoding is how the two drift apart.
#include <UltraCloud/UltraCloudWebDav.h>
#include <UltraCloud/UltraCloudProvider.h>   // DownloadContinues

#include <UltraCanvasPathUtf8.h>

#include "core/UltraCloudInternal.h"   // UploadReport

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace UltraCloud {

using internal::Failed;

namespace {

std::string Lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

// The scheme of `url` in lower case, "" when it carries none.
std::string SchemeOf(const std::string& url) {
    const std::string::size_type sep = url.find("://");
    if (sep == std::string::npos) return "";
    return Lower(url.substr(0, sep));
}

} // namespace

// ---- Pure helpers -----------------------------------------------------------

FtpTransport FtpTransportFor(const std::string& serverUrl) {
    FtpTransport t;
    const std::string scheme = SchemeOf(serverUrl);
    if (scheme == "ftps") {
        // TLS before anything else is said.
        t.scheme = "ftps";
        t.useTls = true;
        t.implicitTls = true;
    } else if (scheme == "ftpes") {
        // Explicit FTPS travels as an ordinary ftp:// URL; the TLS is asked
        // for with AUTH TLS once the control channel is open.
        t.scheme = "ftp";
        t.useTls = true;
        t.implicitTls = false;
    } else if (scheme == "sftp") {
        t.scheme = "sftp";
    } else {
        t.scheme = "ftp";   // "ftp", and anything unrecognised or absent
    }
    return t;
}

std::string FtpHostAndBase(const std::string& serverUrl) {
    std::string s = serverUrl;
    const std::string::size_type sep = s.find("://");
    if (sep != std::string::npos) s.erase(0, sep + 3);
    while (!s.empty() && s.back() == '/') s.pop_back();
    return s;
}

int FtpDefaultPort(const std::string& scheme) {
    const std::string s = Lower(scheme);
    if (s == "sftp") return 22;
    if (s == "ftps") return 990;
    return 21;   // "ftp", "ftpes", and anything else
}

namespace {

bool IsFtpScheme(const std::string& scheme) {
    return scheme == "ftp" || scheme == "ftps" || scheme == "ftpes" || scheme == "sftp";
}

} // namespace

bool FtpSchemeKnown(const std::string& serverUrl) {
    const std::string scheme = SchemeOf(serverUrl);
    return scheme.empty() || IsFtpScheme(scheme);
}

FtpServer FtpServerOf(const std::string& serverUrl) {
    FtpServer server;
    const std::string scheme = SchemeOf(serverUrl);
    server.scheme = IsFtpScheme(scheme) ? scheme : "ftp";

    std::string rest = serverUrl;
    if (const std::string::size_type sep = rest.find("://"); sep != std::string::npos)
        rest.erase(0, sep + 3);
    // The authority up to the first '/', the base folder after it.
    std::string authority = rest;
    if (const std::string::size_type slash = rest.find('/'); slash != std::string::npos) {
        authority = rest.substr(0, slash);
        server.base = rest.substr(slash + 1);
        while (!server.base.empty() && server.base.back() == '/') server.base.pop_back();
    }
    // The port after the last ':' - unless that ':' sits inside an IPv6
    // address's brackets, where every ':' is the address's own.
    const std::string::size_type colon = authority.rfind(':');
    const std::string::size_type bracket = authority.rfind(']');
    if (colon != std::string::npos && (bracket == std::string::npos || colon > bracket)) {
        const std::string digits = authority.substr(colon + 1);
        bool numeric = !digits.empty() && digits.size() <= 5;
        int port = 0;
        for (const char c : digits) {
            if (c < '0' || c > '9') { numeric = false; break; }
            port = port * 10 + (c - '0');
        }
        if (numeric && port >= 1 && port <= 65535) {
            server.port = port;
            authority.erase(colon);
        }
    }
    server.host = authority;
    return server;
}

std::string FtpServerUrl(const FtpServer& server) {
    const std::string lowered = Lower(server.scheme);
    const std::string scheme = IsFtpScheme(lowered) ? lowered : "ftp";
    std::string url = scheme + "://" + server.host;
    if (server.port > 0 && server.port != FtpDefaultPort(scheme))
        url += ":" + std::to_string(server.port);
    std::string base = server.base;
    while (!base.empty() && base.front() == '/') base.erase(0, 1);
    while (!base.empty() && base.back() == '/') base.pop_back();
    if (!base.empty()) url += "/" + base;
    return url;
}

std::string FtpUrl(const Account& account, const std::string& path, bool directory) {
    const FtpTransport transport = FtpTransportFor(account.serverUrl);
    const std::string hostAndBase = FtpHostAndBase(account.serverUrl);
    if (hostAndBase.empty()) return "";

    std::string url = transport.scheme + "://" +
                      JoinUrl(hostAndBase, EncodePath(NormalizePath(path)));
    // JoinUrl already ends the root in '/'; anything deeper needs one added.
    if (directory && !url.empty() && url.back() != '/') url.push_back('/');
    return url;
}

bool FtpEntryToEntry(const UltraNetFtpEntry& in, const std::string& folderPath,
                     Entry& out) {
    if (in.name.empty() || in.name == "." || in.name == "..") return false;

    const std::string folder = NormalizePath(folderPath);
    out.name = in.name;
    out.path = folder == "/" ? "/" + in.name : folder + "/" + in.name;
    out.isDirectory = in.type == UltraNetFtpEntryType::Directory;
    // A directory's size is whatever the server chose to report for the
    // directory entry itself, which means nothing to a caller.
    out.size = out.isDirectory ? 0 : in.size;
    out.modified = in.modificationTime;
    return true;
}

namespace {

// UltraNet's classification of a failure as UltraCloud's.
Result ClassifyFtpOutcome(const UltraNetResult& net, const LocalisedText& what) {
    if (net.success) return Result::Ok();

    const LocalisedText why = UltraNet_ResultText(net);
    const LocalisedText message = why.english.empty() ? what : Failed(what, why);
    switch (net.code) {
        case UltraNetResultCode::AuthenticationRequired:
        case UltraNetResultCode::AuthenticationFailed:
        case UltraNetResultCode::AccessDenied:
            return Result::Error(ResultCode::AuthFailed, message, net.httpStatus);
        case UltraNetResultCode::NotFound:
            return Result::Error(ResultCode::NotFound, message, net.httpStatus);
        case UltraNetResultCode::Cancelled:
            // The caller called it off (its thread's abort check,
            // UltraNet_SetThreadAbortCheck): nobody refused anything.
            return Result::Error(ResultCode::Cancelled, message, net.httpStatus);
        case UltraNetResultCode::InvalidUrl:
        case UltraNetResultCode::UnsupportedScheme:
            return Result::Error(ResultCode::InvalidArgument, message, net.httpStatus);
        case UltraNetResultCode::HostNotFound:
        case UltraNetResultCode::ConnectionRefused:
        case UltraNetResultCode::ConnectionReset:
        case UltraNetResultCode::ConnectionTimeout:
        case UltraNetResultCode::Timeout:
        case UltraNetResultCode::SendFailed:
        case UltraNetResultCode::ReceiveFailed:
        case UltraNetResultCode::TlsHandshakeFailed:
        case UltraNetResultCode::TlsCertificateInvalid:
        case UltraNetResultCode::TlsCertificateExpired:
            return Result::Error(ResultCode::Network, message, net.httpStatus);
        default:
            // An FTP reply the transport could not place (a 5xx from the
            // server, a quote command refused): the server spoke, and said no.
            return Result::Error(ResultCode::Server, message, net.httpStatus);
    }
}

} // namespace

Result FromFtp(const UltraNetResult& net, const LocalisedText& what) {
    Result r = ClassifyFtpOutcome(net, what);
    // The connection chain UltraNet put together, so whoever shows the
    // failure can show how far it got.
    r.diagnostics = net.diagnostics;
    return r;
}

// ---- The seam ---------------------------------------------------------------

FtpOps FtpOps::Default() {
    FtpOps ops;
    ops.list = [](const std::string& url, std::vector<UltraNetFtpEntry>& out,
                  const UltraNetFtpOptions& opt) {
        return UltraNet_FtpListDirectory(url, out, opt);
    };
    ops.download = [](const std::string& url, const std::string& localPath,
                      const UltraNetFtpOptions& opt) {
        return UltraNet_FtpDownload(url, localPath, opt);
    };
    ops.upload = [](const std::string& localPath, const std::string& url,
                    const UltraNetFtpOptions& opt) {
        return UltraNet_FtpUpload(localPath, url, opt);
    };
    ops.createDirectory = [](const std::string& url, const UltraNetFtpOptions& opt) {
        return UltraNet_FtpCreateDirectory(url, opt);
    };
    ops.removeDirectory = [](const std::string& url, const UltraNetFtpOptions& opt) {
        return UltraNet_FtpRemoveDirectory(url, opt);
    };
    ops.deleteFile = [](const std::string& url, const UltraNetFtpOptions& opt) {
        return UltraNet_FtpDelete(url, opt);
    };
    ops.rename = [](const std::string& url, const std::string& newName,
                    const UltraNetFtpOptions& opt) {
        return UltraNet_FtpRename(url, newName, opt);
    };
    return ops;
}

// ---- FtpProvider ------------------------------------------------------------

ProviderCapabilities FtpProvider::Capabilities() const {
    ProviderCapabilities c;
    c.browse = true;
    c.upload = true;
    c.modify = true;            // DELE / RMD / RNFR+RNTO
    c.shareLinks = false;       // nothing on an FTP server mints one
    c.needsServerUrl = true;
    c.needsOAuth = false;       // a password, typed into the account dialog
    c.partialUploadsRemain = true;   // STOR / SFTP write writes the file as it comes
    return c;
}

UltraNetFtpOptions FtpProvider::OptionsFor(const Account& account,
                                           const Credentials& credentials) const {
    const FtpTransport transport = FtpTransportFor(account.serverUrl);
    UltraNetFtpOptions options;
    options.credentials.type = UltraNetAuthType::Basic;
    options.credentials.username =
            credentials.username.empty() ? account.username : credentials.username;
    options.credentials.password = credentials.password;
    options.useTls = transport.useTls;
    options.implicitTls = transport.implicitTls;
    // SFTP with a key: the path goes down as it is; the password field is
    // the key's passphrase and, failing the key, the server's password.
    if (transport.scheme == "sftp" && !credentials.privateKeyFile.empty()) {
        options.sshPrivateKeyFile = credentials.privateKeyFile;
        options.sshKeyPassphrase = credentials.password;
    }
    return options;
}

Result FtpProvider::Verify(const Account& account, const Credentials& credentials) {
    if (account.serverUrl.empty())
        return Result::Error(ResultCode::InvalidArgument, TrBoth("no server URL configured"));
    // A scheme this provider does not speak - https://, pasted from the
    // browser's address bar - used to be tried as plain FTP on port 21, and
    // what came back was a web server's silence. Said before anything is
    // sent, in words that name the mistake.
    if (!FtpSchemeKnown(account.serverUrl))
        return Result::Error(ResultCode::InvalidArgument,
                             TrBoth("the server URL starts with {0}://, which is not FTP: it has to "
                                    "start with ftp://, ftps://, ftpes:// or sftp://",
                                    SchemeOf(account.serverUrl)));
    if (!ops_.list)
        return Result::Error(ResultCode::Unsupported, "no FTP listing function");

    // Listing the account's root is the cheapest thing that proves both the
    // connection and the credentials. What comes back is thrown away.
    std::vector<UltraNetFtpEntry> entries;
    const UltraNetResult net =
            ops_.list(FtpUrl(account, "/", true), entries, OptionsFor(account, credentials));
    return FromFtp(net, TrBoth("sign in"));
}

Result FtpProvider::List(const Account& account, const Credentials& credentials,
                         const std::string& path, std::vector<Entry>& out) {
    if (account.serverUrl.empty())
        return Result::Error(ResultCode::InvalidArgument, TrBoth("no server URL configured"));
    if (!ops_.list)
        return Result::Error(ResultCode::Unsupported, "no FTP listing function");

    std::vector<UltraNetFtpEntry> entries;
    const UltraNetResult net = ops_.list(FtpUrl(account, path, true), entries,
                                         OptionsFor(account, credentials));
    if (!net.success) return FromFtp(net, TrBoth("list {0}", NormalizePath(path)));

    out.clear();
    out.reserve(entries.size());
    for (const UltraNetFtpEntry& in : entries) {
        Entry e;
        if (FtpEntryToEntry(in, path, e)) out.push_back(std::move(e));
    }
    // Folders first, then by name - the order the WebDAV provider returns, so
    // a caller showing two accounts side by side gets one ordering.
    std::stable_sort(out.begin(), out.end(), [](const Entry& a, const Entry& b) {
        if (a.isDirectory != b.isDirectory) return a.isDirectory;
        return Lower(a.name) < Lower(b.name);
    });
    return Result::Ok();
}

Result FtpProvider::MakeDirectory(const Account& account, const Credentials& credentials,
                                  const std::string& path) {
    if (account.serverUrl.empty())
        return Result::Error(ResultCode::InvalidArgument, TrBoth("no server URL configured"));
    if (!ops_.createDirectory)
        return Result::Error(ResultCode::Unsupported, "no FTP mkdir function");

    // Named, not listed: MKD is issued at the parent, which is derived by
    // cutting the URL at its last '/'.
    const UltraNetResult net = ops_.createDirectory(FtpUrl(account, path, false),
                                                    OptionsFor(account, credentials));
    return FromFtp(net, TrBoth("create folder {0}", NormalizePath(path)));
}

Result FtpProvider::Upload(const Account& account, const Credentials& credentials,
                           const std::string& localPath, const std::string& remotePath) {
    if (account.serverUrl.empty())
        return Result::Error(ResultCode::InvalidArgument, TrBoth("no server URL configured"));
    if (localPath.empty())
        return Result::Error(ResultCode::InvalidArgument, TrBoth("no local file given"));
    if (!ops_.upload)
        return Result::Error(ResultCode::Unsupported, "no FTP upload function");

    UltraNetFtpOptions options = OptionsFor(account, credentials);
    // The folders of a path that is not there yet: uploading into a new
    // subfolder is the common case, and one request beats mkdir per level.
    options.createMissingDirs = true;

    auto full = std::make_shared<bool>(false);
    // CloudService wants to know when the server has created the file -
    // from then on what is at that name is this upload's - and whether it
    // refused to (internal::UploadReport).
    internal::UploadReport* report = internal::ThreadUploadReport();
    if (report) {
        const bool sftp = FtpTransportFor(account.serverUrl).scheme == "sftp";
        auto opened = [report]() {
            if (report->opened) return;
            report->opened = true;
            if (report->onOpened) report->onOpened();
        };
        if (sftp) {
            // An SFTP server says nothing when it creates the file, so for
            // an upload straight to the name the folder is looked at first:
            // a name that is free there is this upload's from its first
            // write. One already taken is not - the upload may never get as
            // far as opening it.
            if (report->checkFirst) {
                const std::string path = NormalizePath(remotePath);
                const std::string::size_type slash = path.find_last_of('/');
                const std::string folder = slash == 0 ? "/" : path.substr(0, slash);
                const std::string name = path.substr(slash + 1);
                std::vector<UltraNetFtpEntry> entries;
                const UltraNetResult listed =
                        ops_.list(FtpUrl(account, folder, true), entries, options);
                bool taken = false;
                for (const UltraNetFtpEntry& e : entries) taken = taken || e.name == name;
                // A folder that is not there yet is created by the upload,
                // and so is everything in it.
                if (listed.success ? !taken : listed.code == UltraNetResultCode::NotFound)
                    opened();
            }
        } else {
            // FTP: the reply to STOR (or APPE) says it - 125 / 150 and the
            // file exists, 4xx / 5xx and the name was not touched. Watched
            // in this call's log, which goes on to the thread's sink as
            // before.
            report->watched = true;
            UltraNetFtpLogCallback threadSink = UltraNet_SetThreadFtpLog({});
            UltraNet_SetThreadFtpLog(threadSink);
            auto storSent = std::make_shared<bool>(false);
            options.onLog = [report, opened, threadSink, storSent,
                             full](const UltraNetFtpLogLine& line) {
                if (line.kind == UltraNetFtpLogKind::Command) {
                    *storSent = line.text.rfind("STOR ", 0) == 0 ||
                                line.text.rfind("APPE ", 0) == 0;
                } else if (line.kind == UltraNetFtpLogKind::Response && *storSent &&
                           line.replyCode > 0) {
                    *storSent = false;
                    if (line.replyCode < 200) opened();
                    else if (line.replyCode >= 400) report->refused = true;
                }
                // 552: the account's storage allocation is used up - said to
                // the STOR itself, or once the bytes went past it.
                if (line.kind == UltraNetFtpLogKind::Response && line.replyCode == 552)
                    *full = true;
                if (threadSink) threadSink(line);
            };
        }
    }
    // The file keeps its own date: given to it once it is written (MFMT on
    // FTP, mtime on SFTP), and a server that cannot is no failure.
    int64_t modified = 0, created = 0;
    internal::LocalFileDates(localPath, modified, created);
    options.setRemoteModificationTime = modified;
    const UltraNetResult net = ops_.upload(localPath, FtpUrl(account, remotePath, false),
                                           options);
    Result r = FromFtp(net, TrBoth("upload {0}", NormalizePath(remotePath)));
    if (!r && *full) r.code = ResultCode::StorageFull;
    return r;
}

Result FtpProvider::Download(const Account& account, const Credentials& credentials,
                             const std::string& remotePath, const std::string& localPath) {
    if (account.serverUrl.empty())
        return Result::Error(ResultCode::InvalidArgument, TrBoth("no server URL configured"));
    if (localPath.empty())
        return Result::Error(ResultCode::InvalidArgument, TrBoth("no local file given"));
    if (!ops_.download)
        return Result::Error(ResultCode::Unsupported, "no FTP download function");

    UltraNetFtpOptions options = OptionsFor(account, credentials);
    // Continuing a partial copy (SetThreadDownloadContinues): REST at its
    // size, the rest appended. A server that will not continue refuses the
    // REST, and the file is fetched from the start instead.
    int64_t have = 0;
    if (DownloadContinues()) {
        std::error_code ec;
        const auto size = std::filesystem::file_size(UltraCanvas::PathFromUtf8(localPath), ec);
        if (!ec) have = static_cast<int64_t>(size);
    }
    if (have > 0) {
        options.resumeTransfer = true;
        options.resumeOffset = have;
    }
    // The server's date of the file (MDTM / the SFTP stat), for the copy.
    auto serverDate = std::make_shared<int64_t>(0);
    options.onRemoteModificationTime = [serverDate](int64_t seconds) { *serverDate = seconds; };
    const std::string url = FtpUrl(account, remotePath, false);
    UltraNetResult net = ops_.download(url, localPath, options);
    if (!net.success && have > 0 &&
        ClassifyFtpOutcome(net, "download").code == ResultCode::Server) {
        options.resumeTransfer = false;
        options.resumeOffset = 0;
        net = ops_.download(url, localPath, options);
    }
    if (net.success && *serverDate > 0) internal::GiveFileDates(localPath, *serverDate, 0);
    return FromFtp(net, TrBoth("download {0}", NormalizePath(remotePath)));
}

Result FtpProvider::Delete(const Account& account, const Credentials& credentials,
                           const std::string& path, bool isDirectory) {
    if (account.serverUrl.empty())
        return Result::Error(ResultCode::InvalidArgument, TrBoth("no server URL configured"));
    const std::string normalized = NormalizePath(path);
    if (normalized == "/")
        return Result::Error(ResultCode::InvalidArgument,
                             LocalisedText("refusing to delete the root", Tr("the top folder cannot be deleted")));

    // A file is DELE and a folder is RMD; the server rejects the wrong one,
    // so the caller's `isDirectory` is what picks.
    const FtpOps::PathFn& fn = isDirectory ? ops_.removeDirectory : ops_.deleteFile;
    if (!fn) return Result::Error(ResultCode::Unsupported, "no FTP delete function");

    const UltraNetResult net = fn(FtpUrl(account, path, false),
                                  OptionsFor(account, credentials));
    return FromFtp(net, TrBoth("delete {0}", normalized));
}

Result FtpProvider::Rename(const Account& account, const Credentials& credentials,
                           const std::string& path, const std::string& newName) {
    if (account.serverUrl.empty())
        return Result::Error(ResultCode::InvalidArgument, TrBoth("no server URL configured"));
    if (newName.empty())
        return Result::Error(ResultCode::InvalidArgument, TrBoth("no new name given"));
    // RNTO takes a name, and a caller that passes a path means a move - which
    // this does not do, and must not do by accident.
    if (newName.find('/') != std::string::npos)
        return Result::Error(ResultCode::InvalidArgument, TrBoth("a new name cannot contain '/'"));
    if (NormalizePath(path) == "/")
        return Result::Error(ResultCode::InvalidArgument,
                             LocalisedText("refusing to rename the root", Tr("the top folder cannot be renamed")));
    if (!ops_.rename)
        return Result::Error(ResultCode::Unsupported, "no FTP rename function");

    const UltraNetResult net = ops_.rename(FtpUrl(account, path, false), newName,
                                           OptionsFor(account, credentials));
    return FromFtp(net, TrBoth("rename {0}", NormalizePath(path)));
}

Result FtpProvider::CreateShareLink(const Account& account, const Credentials& credentials,
                                    const std::string& remotePath,
                                    const ShareLinkOptions& options, ShareLink& out) {
    (void)account; (void)credentials; (void)remotePath; (void)options; (void)out;
    return Result::Error(ResultCode::Unsupported,
                         LocalisedText("an FTP server cannot create share links",
                                       TrF("{0} has no links to share", "FTP")));
}

} // namespace UltraCloud
