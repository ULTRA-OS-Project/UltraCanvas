<!-- Generated from UltraNet/README.md by scripts/generate_llms_txt.py; edit that file, then rerun the script. -->
# UltraNet

**Unified network communication layer for ULTRA OS.**
Sibling of `UltraCanvas` (UI) and `UltraAI` (AI capabilities).

UltraNet gives every ULTRA OS app a single, secure, high-performance
surface for network protocols — HTTP/HTTPS, WebSocket, FTP/SFTP,
TCP/UDP sockets, TLS, DNS — with a plugin architecture for everything
else (SMTP, IMAP, MQTT, SSH, LDAP, RTSP, gRPC, …).

> Status: Public API specified in the master registry. Implementation
> tracked separately; this overview reflects what apps and other ULTRA
> OS modules can rely on.

---

## Contents

- [Why it exists](#why-it-exists)
- [Protocols at a glance](#protocols-at-a-glance)
  - [Core (Tier 1, in module)](#core-tier-1-in-module)
  - [Plugin-supplied (Tier 2/3)](#plugin-supplied-tier-23)
- [Architecture](#architecture)
- [Quick examples](#quick-examples)
- [Module layout](#module-layout)
- [Proxies](#proxies)
- [SSH tunnels](#ssh-tunnels)
- [Debugging a mail connection](#debugging-a-mail-connection)
- [The FTP session log](#the-ftp-session-log)
- [Integration with sibling modules](#integration-with-sibling-modules)
- [Conventions](#conventions)
- [Status](#status)
- [Reference](#reference)

## Why it exists

Networking is exactly the kind of concern an OS owns once: TLS
verification, proxy detection, retries, connection pooling, DNS
caching, certificate handling, HTTP/2, streaming, cancellation.
Without a shared module, every UltraCanvas app and every UltraAI
adapter would re-implement the same plumbing — and inevitably get
the security parts wrong.

UltraNet centralises that plumbing behind a stable C-style API
(`UltraNet_*` free functions + opaque `UltraNetHandle`s) backed by
**libcurl** for the core, with platform glue for Linux, macOS,
Windows, and ULTRA OS native.

To minimise impact on the host system, the TLS backend follows whatever
libcurl was built against on each platform:

| Platform | TLS backend     | Extra dependency? |
|---|---|---|
| Linux    | OpenSSL         | `libcurl4-openssl-dev` |
| Windows  | Schannel        | None — Win32 native crypto |
| macOS    | SecureTransport | None — Apple's system libcurl |
| ULTRA OS | OpenSSL         | The Linux build: the desktop tier is Linux-based and ships libcurl built against OpenSSL in its image; the Android (mobile) tier builds UltraNet from the same Linux TLS sources with curl, OpenSSL and c-ares in the sysroot |

UltraNet never calls TLS-library APIs directly, so swapping the backend
is purely a libcurl build option. There is no separate ULTRA OS platform
backend (`UltraCanvas/OS/` holds Linux, Android, iOS, Windows, macOS and
WASM), so ULTRA OS inherits the Linux row above; a native backend remains
planned (see the status table below).

**Trust roots.** Every libcurl handle UltraNet opens for HTTP or a WebSocket
gets its trust anchors from one place (`ApplyCaTrust`,
`core/UltraNet/UltraNetHttpEasy.cpp`): `UltraNetConfig::caBundlePath` when set,
otherwise what the system has. That is the distribution's CA file or
directory on Linux, the Windows certificate store under Schannel (with
best-effort revocation), and SecTrust on iOS. On Android it is the platform's
own roots from `/apex/com.android.conscrypt/cacerts` or
`/system/etc/security/cacerts`, handed to libcurl in memory. libcurl for
Android is cross-compiled with no CA bundle, so without them its store is
empty and every `https://` / `wss://` fails with "SSL peer certificate or SSH
remote key was not OK". `UltraNet_DescribeTrustRoots()` names which one is in
use, and a failed transfer reports libcurl's own reason (for example "SSL
certificate problem: unable to get local issuer certificate", or "schannel:
... untrusted root"), not only its error class.

---

## Protocols at a glance

### Core (Tier 1, in module)

| Category | Protocols | Header |
|---|---|---|
| Web | HTTP, HTTPS | `UltraNet/UltraNetHttp.h` |
| Real-time | WebSocket (ws / wss) | `UltraNet/UltraNetWebSocket.h` |
| File transfer | FTP, FTPS, SFTP | `UltraNet/UltraNetFtp.h` |
| Transport | TCP, UDP | `UltraNet/UltraNetSocket.h` |
| Security | TLS 1.2 / 1.3, custom CA bundles | `UltraNet/UltraNetTls.h` |
| Resolution | DNS (A, AAAA, MX, TXT, SRV, PTR, …); per-call name servers and deadline (`UltraNetDnsOptions`) | `UltraNet/UltraNetDns.h` |
| Sessions | Cookies, connection reuse - safe from several threads at once (the cookies are shared; each connection is used by one request at a time) | `UltraNet/UltraNetCookies.h` |
| Cookies | A browser's cookie jar with the rules in the open (RFC 6265bis): what `Set-Cookie` stores and the `Cookie` header a request carries, `Domain` / `Path` / `Secure` / `SameSite` / prefixes, expiry, no third-party cookies, kept in a text file - for a client that follows redirects itself and must apply each hop's cookies (UltraWeb) | `UltraNet/UltraNetCookieJar.h` |
| Auth | OAuth 2.0 authorization-code + PKCE, loopback redirect, token refresh | `UltraNet/UltraNetOAuth2.h` |
| Auth | The process-wide OAuth2 *app registry*: the client id / secret / redirect URI per provider, from code, the environment, an INI file or a baked-in default, with aliases — and the sign-in service's address through the same tiers, built in as `ULTRANET_OAUTH_SERVICE_URL`; shared by UltraMail and UltraCloud | `UltraNet/UltraNetOAuth2Apps.h` |
| Auth | The client of an OAuth2 *sign-in service* (Server/OAuthCallback): a web service that holds the client registrations and receives the providers' redirects, so the application ships no secret and a provider that refuses loopback redirects (Yahoo) redirects like any other; PKCE end to end | `UltraNet/UltraNetOAuth2Service.h` |
| Proxy | The operating system's proxy by default (the environment, GNOME / KDE, Windows' WPAD and PAC, macOS' PAC), or HTTP / HTTPS / SOCKS4 / SOCKS5 with exceptions and a sign-in; decided per URL and applied to every libcurl transfer - HTTP, WebSocket, FTP / SFTP and the mail plug-ins (see [Proxies](#proxies)) | `UltraNet/UltraNetCore.h`, `UltraNet/UltraNetCurlProxy.h` |
| URL | Parse, build, encode, query strings | `UltraNet/UltraNetUrl.h` |
| Website icons | The picture a website shows for itself: the best `<link rel="icon">` its page names, else `/favicon.ico`; HTTPS, a time limit and a size limit, and nothing that is not a picture. UltraMail's sender badges and UltraDesktop's news cards use it | `UltraNet/UltraNetSiteIcon.h` |
| MIME | base64 / quoted-printable, RFC 2047 headers, multipart parse + build; text in any charset iconv knows (ISO-2022-JP - also raw in headers -, Shift_JIS, GB18030, KOI8-R, windows-125x, ...) converted to UTF-8, UTF-8 and Latin-1 without iconv; unlabelled 8-bit header text read in the body's charset or the best-scoring guess | `UltraNet/UltraNetMime.h` |

### Plugin-supplied (Tier 2/3)

`SMTP`, `IMAP`, `POP3`, `MQTT`, `gRPC`, `WebDAV`, `mDNS`, `SSH`,
`Telnet`, `LDAP`, `RTSP`, `RTMP`, `RTP`, `SIP`, `CoAP`, `MQTT-SN`,
`SNMP`. Each is added through the
`I<Category>ProtocolPlugin` interface in
`UltraNet/UltraNetPlugins.h`.

A plug-in is a DSO (`Plugins/UltraNet/*.so|.dll`) loaded by
`UltraNet_RefreshPlugins()` from `UltraNet_GetPluginDirectory()`. Until an
application sets another with `UltraNet_SetPluginDirectory()`, that is, the
first that holds a plug-in: inside a macOS bundle `Contents/PlugIns/UltraNet`
(where `package-macos.sh` puts them); `Plugins/UltraNet` beside the
executable, or one or two folders above it; then the runtime's, when the
application runs on one (`ULTRACANVAS_RUNTIME_DIR`, which UltraStore sets:
its `bin/Plugins/UltraNet` on Linux, `Plugins/UltraNet` on Windows); else the
folder beside the executable. It is never the working directory, unless the
executable's own path is unknown: a packaged Windows application starts in
System32. A plug-in reaches the core **only through the host
table** (`UltraNetPluginHost`, ABI 3) handed to its `UltraNet_PluginInit`:
registering itself, and the few core functions it calls — `UltraNet_ParseUrl`,
`UltraNet_UrlEncode` / `UrlDecode`, `UltraNet_ResolveCaBundlePath`,
`UltraNet_MimeBuild` and `UltraNet_MimeBuildMailMessage` (the one wire
format of every mail plug-in that sends; a message whose `rawMessage` is set -
one already signed or encrypted - is sent as those bytes, unchanged), `UltraNet_HttpGet` / `HttpRequest`,
`UltraNet_SseStreamAsync` / `CancelRequest` / `IsRequestActive` (the JMAP
plug-in's push), ... Plug-in sources
call those functions as usual;
`Plugins/UltraNet/common/UltraNetPluginHostShim.cpp`, compiled into every
plug-in, defines them inside the DSO and forwards each call to the table. So a
plug-in has no undefined core symbol: it loads into an app on a **static**
core (which carries only the objects the app itself uses), and a Windows DLL
links without the core's import library, static core or shared. A plug-in that
needs another core function appends it to `UltraNetPluginHost` (bumping the
ABI), to the host's table in `core/UltraNet/UltraNetPlugins.cpp` and to the
shim, and uses only header-only UltraCanvas helpers. The macOS and Windows
linkers reject a plug-in that calls the core directly; on Linux the
`UltraNetPluginHostImports` test (`scripts/check_ultranet_plugin_imports.py`)
does, reading every built plug-in's undefined symbols. `UltraNet_PluginInit(host)`
is the only entry point the loader accepts: the old POSIX-only v1 entry,
`UltraNet_PluginRegister()`, which reached into the host's symbol table, is
refused (`plugin_loader_refuses_a_v1_only_plugin`).

---

## Architecture

```
App / Module (UltraCanvas, UltraAI, IODeviceManager, ...)
  │
  ├─► UltraNet_Http* / WebSocket* / Ftp* / Tcp* / Udp* / Tls* / Dns*
  │     │
  │     ├─► libcurl + OpenSSL                  (core protocols)
  │     ├─► Platform glue                      (Linux / Win / Mac / UltraOS)
  │     └─► Plugin manager
  │            └─► IUltraNetPlugin             (smtp, mqtt, ssh, ...)
  │
  └─► UltraVault                                (named credentials)  [opt-in]
```

* Single C-style entrypoint surface (`UltraNet_*`).
* Opaque `UltraNetHandle` (`uint64_t`) for sockets / sessions /
  WebSockets / async requests.
* `UltraNetResult` for every blocking operation — explicit error
  code, message, HTTP status, processing time.
  `UltraNet_ResultText(result)` (`UltraNet/UltraNetResultText.h`,
  header-only) is the failure in the person's language beside the English
  one, with the server's own refusal word for word.
  `UltraNet_FailureText(result)` is the text for the person alone, never
  empty - for an async request `UltraNet_FailureText(response)`, by its
  `transferCode` -, and `UltraNet_SignInText(result)` the one for a sign-in
  in the browser.
* Sync **and** async variants for HTTP requests; cancellation via
  `UltraNet_CancelRequest(handle)`.
* Protocol additions are **plugin-only** — the core binary doesn't
  change to add SMTP / MQTT / SSH.

---

## Quick examples

<!-- doc-check: std::string accessToken; -->
```cpp
#include <UltraNet/UltraNetCore.h>
#include <UltraNet/UltraNetHttp.h>

// HTTPS GET
UltraNetResponse r;
if (UltraNet_HttpGet("https://api.example.com/v1/health", r)) {
    std::cout << r.GetBodyAsString() << '\n';
}

// Async POST with body and headers
UltraNetHttpRequest req;
req.url    = "https://api.example.com/v1/items";
req.method = UltraNetHttpMethod::Post;
req.headers.Set("authorization", "Bearer " + accessToken);
req.headers.Set("content-type", "application/json");
const std::string json = R"({"name":"example"})";
req.body.assign(json.begin(), json.end());      // the body is bytes

UltraNetHandle h = UltraNet_HttpRequestAsync(req,
    [](const UltraNetResponse& resp) {
        // runs on libcurl multi worker thread — marshal to UI thread if needed
        // A transfer cut off mid-body (timeout, lost connection, over
        // maxReceiveSize, cancelled) keeps the server's status line:
        // check IsComplete() / transferError before trusting resp.body.
        if (!resp.IsComplete()) { /* resp.transferError says why */ }
    });

// A relative reference against a base URL (RFC 3986 section 5)
std::string url;
UltraNet_ResolveUrl("https://x.org/app/main.wasm", "../data/a.json", url);
// url == "https://x.org/data/a.json"; a URL with a control character in it
// (a CR or LF that would end the request line) is refused

// File download streamed straight to disk. No whole-transfer timeout (a
// download is as long as the file is large), a 30 s stall timeout instead.
UltraNet_HttpDownloadFile("https://cdn.example.com/big.zip",
                          "/tmp/big.zip");

// A download that can be resumed, paused and checked before its body: any
// request writes to a file through outputFilePath, on the async path too.
UltraNetHttpRequest dl;
dl.url = "https://cdn.example.com/big.zip";
dl.options.outputFilePath     = "/tmp/big.zip.part";
dl.options.resumeOutputFile   = true;   // the file's size is the Range start
dl.options.httpsOnlyRedirects = true;   // never bounced onto http://
dl.options.stallTimeoutMs     = 60000;  // Timeout when nothing moves for 60 s
dl.onHeaders = [](const UltraNetResponse& head) {
    // The final response's headers, before any body: 206 means the rest of
    // the file is coming, 200 that the server sent it all and the partial
    // file was replaced. Return false to end the transfer (Cancelled) -
    // here for anything over 512 MB.
    return head.contentLength <= 512LL * 1024 * 1024;
};
dl.onDownloadProgress = [](int64_t now, int64_t total) {
    // Figures of the whole file, the resumed bytes included.
};
UltraNetHandle dlHandle = UltraNet_HttpRequestAsync(dl, [](const UltraNetResponse& resp) {
    // The file is closed and complete here when resp.IsComplete().
});
UltraNet_PauseRequest(dlHandle);    // nothing moves, the connection stays
UltraNet_ResumeRequest(dlHandle);   // picks up where it stopped

// An upload streamed from a file: the body is read as it is sent, never held
// in memory whole. bodyFileOffset / bodyFileLength send one range of the
// file - an upload session's chunk. A file that cannot be opened, or a range
// past its end, fails before anything is sent. The async path streams it
// the same way, from the multi worker.
UltraNetHttpRequest up;
up.url = "https://dav.example.com/files/movie.mp4";
up.method = UltraNetHttpMethod::Put;
up.bodyFilePath = "/home/me/movie.mp4";
up.options.timeoutMs = -1;            // as long as the file is large
up.options.stallTimeoutMs = 30000;
UltraNetResponse upResp;
UltraNet_HttpRequest(up, upResp);
```

A PUT, POST or PATCH without a body goes out with `Content-Length: 0`, on
every path (synchronous, asynchronous, in a session): Amazon S3, Cloudflare
R2 and others refuse one that names no length (411). A request that names its
own `Content-Length` or `Transfer-Encoding` keeps it.

```cpp
#include <UltraNet/UltraNetWebSocket.h>

UltraNetWebSocketOptions options;
options.pingIntervalMs = 25000;     // ping, and notice a peer that went silent
UltraNetHandle ws = UltraNet_WebSocketConnect("wss://stream.example.com", options);
UltraNet_WebSocketSendText(ws, R"({"subscribe":"BTCUSD"})");
// inbound messages arrive whole via the onText / onBinary callbacks
UltraNet_WebSocketClose(ws);
```

A connection is kept alive by itself: the server's PINGs are answered with
PONGs (a server that pings and closes an unanswered connection - uvicorn
does, every 20 s - no longer drops an idle one), and with `pingIntervalMs`
the client pings too and takes a peer that sends nothing at all for two
intervals as gone - `onError` once, so the owner can reconnect rather than
wait on a dead connection. A message reaches `onText` / `onBinary` whole,
however many reads it took, up to `maxMessageBytes` (64 MB unless set, 0 for
no limit): a larger one ends the connection with close 1009 before it is
assembled. Reconnecting is the owner's - a handle is one connection - on
`onClose` / `onError`. Sends from any thread are safe while the
receiver reads: one mutex covers every read and write of the connection.

**Two clients behind the one API.** Where the libcurl in use has WebSockets,
`UltraNet_WebSocket*` is libcurl's `curl_ws_*`. Where it has none, it is
UltraNet's own client (`core/UltraNet/UltraNetWebSocketOwn.h`): RFC 6455 on
`UltraNet_TcpOpen` - through the proxy setting, a SOCKS proxy or an HTTP
proxy as a `CONNECT` tunnel - and on `UltraNet_TlsWrap` for `wss://`. A
libcurl without WebSockets is not rare: **Apple's own libcurl, which the
macOS build links, lists neither `ws` nor `wss` through macOS 15**, and
several distributions build theirs without (Ubuntu 24.04's). Until 2026-11
`UltraNet_WebSocketConnect` refused there, and with it everything on a
WebSocket had no connection on such a system - ChatCube Direct's relay,
Mattermost's events, XMPP over WebSocket. What a caller sees is the same on
both: handles, callbacks, PINGs answered, the message limit. Two things
differ, both for `wss://` - the certificate is verified by libcurl against
libcurl's roots, and by the own client as `UltraNet_TlsWrap` verifies
(the system's roots, `UltraNet_TlsSetCABundle`,
`UltraNet_TlsAddTrustedCert`); and a proxy reached over TLS (`Https`) is one
only libcurl's client goes through. The own client offers no extension (no
`permessage-deflate`) and follows no redirect in the upgrade's answer.
`ULTRANET_WEBSOCKET_CLIENT=own` in the environment takes the own client
where libcurl would do too - the tests run their whole WebSocket suite on it
that way (`ctest -R UltraNetOwnWebSocket`), on every platform.

```cpp
#include <UltraNet/UltraNetDns.h>

std::vector<std::string> mx;
UltraNet_DnsResolve("example.com", mx, UltraNetDnsType::MX);

// Ask a particular server, for this call only - a resolver you are testing,
// a split-horizon server, or an unroutable one to prove a deadline. Every
// backend honours it: c-ares on a channel of its own per list (any address,
// any port), libresolv and dnsapi with the resolver pointed at IPv4 servers
// on port 53. Such a lookup never touches the UltraNet cache.
UltraNetDnsOptions options;
options.servers   = {"9.9.9.9", "[2620:fe::fe]:53"};
options.timeoutMs = 2000;
std::vector<std::string> a;
UltraNet_DnsResolve("example.com", a, UltraNetDnsType::A, options);

// The reverse lookup takes the same options. Without servers it is the
// system resolver (hosts file included) under the deadline; with servers it
// is a PTR query for the address's reverse name at those servers.
std::string host;
UltraNet_DnsReverseLookup("9.9.9.9", host, options);
```

<!-- doc-check: std::string clientId; std::atomic<bool> dialogClosed; -->
```cpp
#include <UltraNet/UltraNetOAuth2.h>

// OAuth2 sign-in for a desktop app (public client + PKCE). Blocking —
// run on a worker thread; the browser opens via the callback.
UltraNetOAuth2Config cfg;
cfg.authorizationEndpoint = "https://mastodon.social/oauth/authorize";
cfg.tokenEndpoint         = "https://mastodon.social/oauth/token";
cfg.clientId              = clientId;
cfg.scopes                = {"read", "write"};
cfg.redirectUri           = "http://127.0.0.1:0/callback";  // 0 = ephemeral port

UltraNetOAuth2Token token;
auto r = UltraNet_OAuth2AuthorizeInteractive(
    cfg, [](const std::string& url) { UltraCanvas::OpenURL(url); }, token,
    300000,                                  // how long the browser may take
    [&] { return dialogClosed.load(); });    // optional: ends the wait early
// A wait called off ends as UltraNetResultCode::Cancelled within a fraction
// of a second, rather than holding its thread until the timeout.
if (r) {
    // token.accessToken -> "authorization: Bearer ..." on API calls
    // token.refreshToken -> store in the credential vault;
    //   renew later with UltraNet_OAuth2Refresh(cfg, refreshToken, token)
}
```

```cpp
#include <UltraNet/UltraNetOAuth2Service.h>

// The same sign-in through a sign-in service: the service holds the client
// id and secret and is the https address the provider redirects to, so the
// application carries only the service's address. Blocking - a worker thread.
UltraNetOAuth2ServiceConfig svc;
svc.serviceUrl = UltraNet_OAuth2SignInServiceUrl();   // the registry's: built in, or configured
svc.providerId = "google";                        // "microsoft", "yahoo"
svc.loginHint  = "erika@gmail.com";               // preselects the account
svc.clientName = "UltraMail";                     // for the service's log

UltraNetOAuth2Token token;
auto r = UltraNet_OAuth2AuthorizeViaService(
    svc, [](const std::string& url) { UltraCanvas::OpenURL(url); }, token,
    300000, [&] { return dialogClosed.load(); });
// Later: UltraNet_OAuth2ServiceRefresh(svc, token.refreshToken, token).
// The steps are exposed too (ServiceBegin, ServiceWaitForCode,
// ServiceExchangeCode) and so are the answer parsers, for tests.
```

---

## Module layout

```
UltraCanvas/                      (or wherever the build places it)
├── include/UltraNet/
│   ├── UltraNetCore.h
│   ├── UltraNetHttp.h
│   ├── UltraNetWebSocket.h
│   ├── UltraNetFtp.h
│   ├── UltraNetSocket.h
│   ├── UltraNetTls.h
│   ├── UltraNetDns.h
│   ├── UltraNetCookies.h
│   ├── UltraNetCookieJar.h
│   ├── UltraNetOAuth2.h
│   ├── UltraNetOAuth2Apps.h
│   ├── UltraNetOAuth2Service.h
│   ├── UltraNetCurlProxy.h       (header-only, the proxy on a libcurl handle)
│   ├── UltraNetUrl.h
│   ├── UltraNetSiteIcon.h        (a website's icon)
│   ├── UltraNetSsh.h             (SSH tunnels, through the ssh plug-in)
│   ├── UltraNetMailAddr.h        (header-only, shared by the mail plug-ins)
│   ├── UltraNetCurlDebug.h       (header-only, opt-in protocol trace)
│   └── UltraNetPlugins.h
├── core/UltraNet/                (.cpp implementations of the headers above)
├── OS/<Platform>/UltraNetSupport.cpp
└── Plugins/UltraNet/
    ├── smtp/
    ├── mqtt/
    ├── ssh/
    └── ...
```

CMake target: `UltraNet`. Header include style: `<UltraNet/UltraNet*.h>`.

---

## Proxies

Every connection UltraNet makes through libcurl - the HTTP verbs (sync,
async, SSE), WebSocket, FTP / FTPS / SFTP, and the IMAP, SMTP, POP3,
WebDAV, LDAP, Telnet, RTSP and gRPC plug-ins - asks
`UltraNet_ResolveProxy(url, requested)` which proxy to use and hands the
answer to libcurl (`UltraNet/UltraNetCurlProxy.h`; a plug-in reaches the
resolver through its host table, ABI 4).

A raw TCP connection (`UltraNetSocket.h`) goes through a proxy only when
asked - `UltraNetSocketOptions::proxy`, or `useProxySetting` for the
module-wide setting - because a raw socket is mostly a device or a peer on
the local network (ChatCube's LAN peers stay direct). UltraNet then speaks
the proxy's handshake itself: SOCKS 5 (with its user name and password, the
name sent for the proxy to look up unless `remoteDns` is off), SOCKS 4 / 4a,
or an HTTP `CONNECT` tunnel with Basic sign-in; `UltraNet_TcpOpen` says why
one failed (`AuthenticationRequired` for a proxy that asks for a sign-in).
The SSH plug-in follows the setting that way: libssh cannot talk to a proxy,
so the connection is made by UltraNet and handed over
(`UltraNet_SocketDetach`, libssh's `SSH_OPTIONS_FD`); known_hosts is still
looked up by the server's name. The RTMP plug-in plays `rtmp://` with a
client of its own over such a connection (libcurl, which dropped librtmp,
serves only `rtmps` / `rtmpt` where the libcurl loaded still has it); the UDP
protocols (CoAP, SNMP, SIP, RTP, mDNS) never go through a proxy.

The setting is `UltraNetConfig::proxy` (`UltraNet_SetGlobalProxy`), or a
request's own `UltraNetHttpOptions::proxy`:

| `UltraNetProxyType` | Meaning |
|---|---|
| `System` (the default) | The operating system's proxy for that address - see below; direct when it names none |
| `NoProxy` | Module-wide: every connection direct, the `*_proxy` environment ignored as well. On a request: the module-wide setting applies |
| `Direct` | On a request: direct, whatever the module-wide setting says |
| `Http`, `Https`, `Socks4`, `Socks5` | That proxy (`Https` = TLS to the proxy itself). SOCKS lets the proxy look the name up (`remoteDns`, socks5h / socks4a) unless told otherwise |

The machine itself (`localhost`, `127.0.0.0/8`, `::1`) is always reached
directly - a local model server or a test server never goes through a
proxy - and so is every host `noProxyHosts` names: a name and its
subdomains (`example.com`), a pattern (`*.example.com`, `192.168.*`), a
leading-dot suffix, an IPv4 range (`10.0.0.0/8`), `*`, or `<local>` (a
name without a dot). `UltraNet_HostMatchesNoProxy` and
`UltraNet_ParseNoProxyList` are the same rules for a caller.

**The operating system's proxy** (`UltraNet_DetectSystemProxyFor`, asked at
most once a minute per scheme and host; `UltraNet_ForgetSystemProxy` asks
again):

| Platform | Read from |
|---|---|
| Linux | `http_proxy` / `https_proxy` / `ftp_proxy` / `all_proxy` / `no_proxy` when any is set (as libcurl and the command line read them); else GNOME's settings (GSettings, through GIO opened at run time; "automatic" asks GIO's resolver, which runs a PAC script where glib-networking can) or KDE's (`kioslaverc`, manual) |
| Windows | The user's Internet settings through WinHTTP: automatic detection (WPAD) and a setup script (PAC) evaluated per address, else the manual proxy and its bypass list; a company proxy that asks who connects is answered as the signed-in user (Negotiate / NTLM) |
| macOS | System Settings > Network > Proxies through CFNetwork, the exceptions applied by it; a PAC script fetched (directly) and run per address |

The web's proxy (HTTP, HTTPS - and WebSocket, as the page address it
upgrades) is used only for those; mail and other protocols use the system's
SOCKS proxy (or `all_proxy`) - a proxy that lets CONNECT through to port 443
only would otherwise cut off a mail server that was reached directly. A
proxy set explicitly (`Http`, `Socks5`, ...) carries everything, the HTTP
kind as a CONNECT tunnel.

A program that is to follow the proxy setting in everything it does asks
`UltraNet_ResolveTunnelProxy(host, port)` for its connections that are not
the web's: the proxy `tcp://host:port` resolves to (the one chosen, the
system's SOCKS proxy), and where that is none the one `https://host:port`
resolves to - the web's proxy, as a tunnel. With nothing but a web proxy set
in the system such a connection then goes through it and not past it, and a
proxy that will not tunnel to that port fails it by name
(`UltraNet_TcpOpen`'s error) - the caller's choice of "through the proxy or
not at all" over "directly where the proxy is the web's". ChatCube's
networks do: IRC and XMPP over TCP hand the answer to
`UltraNetSocketOptions::proxy`, Telegram tells it to TDLib.

```cpp
UltraNetSocketOptions options;
options.proxy = UltraNet_ResolveTunnelProxy("irc.libera.chat", 6697);   // NoProxy: directly
UltraNetHandle connection = UltraNetInvalidHandle;
UltraNetResult opened = UltraNet_TcpOpen("irc.libera.chat", 6697, options, connection);
```

`UltraNetProxyConfig::autoConfigUrl` names a PAC script to run instead of
the system's settings, where this build can (`UltraNet_CanEvaluateProxyScript`:
Windows and macOS).

```cpp
UltraNetProxyConfig socks;
socks.type = UltraNetProxyType::Socks5;
socks.host = "localhost";
socks.port = 10808;
socks.noProxyHosts = UltraNet_ParseNoProxyList("*.example.com, 192.168.*");
UltraNet_SetGlobalProxy(socks);              // every connection from now on

UltraNetProxyConfig used = UltraNet_ResolveProxy("imaps://mail.example.org/INBOX");
// used.type == Socks5; UltraNet_DescribeProxy(used) == "socks5h://localhost:10808"
```

An application built on UltraCanvas does not set this itself: the
framework's shared proxy settings (`UltraCanvasProxySettings.h`, the dialog
in `UltraCanvasProxySettingsDialog.h`) keep the choice in `Proxy.conf` and
hand it to UltraNet through `UltraNet_SetGlobalProxySource`, so every
application follows one setting, and a change saved in one is used by the
others from their next connection.

---

## SSH tunnels

`UltraNet_OpenSshTunnel` (`UltraNet/UltraNetSsh.h`) forwards a local port:
it signs in at an SSH server, listens on a free port of 127.0.0.1, and
carries every connection made to that port, each on a channel of its own, to
a host and port the SSH server reaches - a database behind a bastion, the
case UltraDatabase uses it for (`UltraDatabaseSshTunnel.h`). The `ssh`
plug-in (libssh) does the work and is loaded on first use; without it the
call fails with `PluginNotFound`.

<!-- doc-check: std::vector<uint8_t> key; std::string trusted; -->
```cpp
#include <UltraNet/UltraNetSsh.h>

UltraNetSshTunnelOptions tunnel;
tunnel.url = "ssh://deploy@bastion.example.com";
tunnel.remote.privateKeyPem = key;     // the key file's bytes - or remote.credentials.password; neither: the agent, the default keys
tunnel.remote.hostKeyFingerprint = trusted;   // "SHA256:..."
tunnel.targetHost = "db.internal";
tunnel.targetPort = 5432;
UltraNetHandle handle = UltraNetInvalidHandle;
UltraNetSshTunnelInfo info;
if (UltraNet_OpenSshTunnel(tunnel, handle, info)) {
    // connect to 127.0.0.1:info.localPort
    UltraNet_CloseSshTunnel(handle);
}
```

**The host key is checked before anything is sent**, by the shell
(`OpenShell`) and the tunnel alike: it must be the fingerprint the caller
trusted, or - when none is given - the key `known_hosts` holds for the host.
A key nobody knows fails with `SshHostKeyUnknown`, its fingerprint in
`UltraNetSshTunnelInfo`, for the application to show and, once the user
agrees, to pass back as `hostKeyFingerprint`; one that differs from the key
known fails with `SshHostKeyChanged` and is never accepted. Until 0.2.0 the
plug-in checked no host key at all.

The tunnel's SSH session belongs to one thread, which accepts, opens the
channels and copies bytes both ways; a channel the SSH server cannot open
(the far end refuses, forwarding is not allowed) ends that one connection,
and the tunnel stays up for the next. Closing the tunnel ends every
connection through it.

Tested against a real sshd (`Tests/UltraNet/test_extra_plugins.cpp`,
`ULTRANET_TEST_SSH_URL` / `_KEY`, required in CI): an unknown key, a changed
one and a failed sign-in refused, three connections of half a megabyte each
way at once, a far end that is not there, and a closed tunnel.

## Debugging a mail connection

An account that will not send or fetch is rarely diagnosable from the
`UltraNetResultCode` alone — the server says why in its reply text, and
libcurl discards that once it has mapped the exchange to a `CURLcode`. Set
`ULTRANET_CURL_VERBOSE` to anything but empty or `0` to put the conversation
on stderr:

```
ULTRANET_CURL_VERBOSE=1 ./UltraMail
```

| Line | Meaning |
|---|---|
| `[ultranet] * …` | libcurl's own notes (connection, TLS, auth mechanism chosen) |
| `[ultranet] > …` | what we sent |
| `[ultranet] < …` | what the server answered — `535 5.7.8 Username and Password not accepted`, `555 5.5.2 Syntax error`, `-ERR invalid password` |

It is off unless asked for, and message bodies are never printed. Every line
we send that can carry a secret is printed as `<redacted auth line>`: the
SASL exchange — including the bare base64 continuation lines of `AUTH LOGIN`,
which carry the password with no keyword on them — POP3's `PASS`, and IMAP's
`LOGIN`, which libcurl sends when a server offers no SASL. So a trace can be
pasted into a bug report as it stands. The server's side is kept whole, its
list of mechanisms and its answer to the sign-in included, because which step
failed is the useful part.

Applies to every mail plug-in that goes through libcurl (SMTP, IMAP, POP3);
`ultranet_curldebug::EnableIfRequested()` is one call in the handle setup.
On Windows a GUI build has no stderr to print to: run it from a console, or
read `UltraNetResult::diagnostics`, which carries the connection chain of a
failure either way. FTP calls have their own log, below.

---

## The FTP session log

Every FTP / FTPS / SFTP call (`UltraNetFtp.h`) can report its session as it
runs — the lines an FTP client shows in its message log:

```
Step:     Resolving address of ftp.example.com
Step:     Connecting to 203.0.113.7:21...
Step:     Connection established, waiting for welcome message...
Response: 220 Welcome                          (replyCode 220)
Command:  USER erika
Command:  PASS ********                        (the password is never logged)
Response: 230 Logged in
Step:     Logged in
Command:  PASV
Response: 227 Entering Passive Mode (203,0,113,7,246,253)
Step:     Retrieving directory listing...
Command:  MLSD
Error:    Connection timed out after 30 seconds of inactivity   (transportCode 28)
```

<!-- doc-check: std::string secret; void Show(UltraNetFtpLogKind kind, const std::string& text, int replyCode, int transportCode); -->
```cpp
UltraNetFtpOptions opt;
opt.credentials.username = "erika";
opt.credentials.password = secret;
opt.onLog = [](const UltraNetFtpLogLine& line) {   // on the calling thread, while it runs
    Show(line.kind, line.text, line.replyCode, line.transportCode);
};
std::vector<UltraNetFtpEntry> entries;
UltraNetResult r = UltraNet_FtpListDirectory("ftp://ftp.example.com/pub/", entries, opt);
// r.message:     "RETR response: 550 - the server said \"550 Permission denied\""
// r.diagnostics: "Error: ... (libcurl error 19: ...)\nConnected to: 203.0.113.7:21\n..."
```

| Kind | Holds |
|---|---|
| `Step` | what the client is doing: libcurl's own notes, plus the steps an FTP client names — *Logged in*, *Retrieving directory listing...*, *Directory listing successful*, *Insecure server, it does not support FTP over TLS* (an `ftpes://` server that refused AUTH TLS) |
| `Command` | a command sent, `PASS` / `ACCT` masked as `********` |
| `Response` | a reply line, with its three-digit `replyCode` (0 inside a multi-line reply) |
| `Error` | the call's last line on a failure: the message, `resultCode`, and libcurl's error number in `transportCode` |

(The kind is `Step`, not `Status`: Xlib `#define`s `Status`.)

A caller that reaches these functions through a layer that builds the options
itself — UltraFiler's drive worker calls UltraCloud's FTP provider — sets a
sink for its thread instead: `UltraNet_SetThreadFtpLog(fn)` returns the
previous sink to put back afterwards, and only calls without an `onLog` of
their own go to it.

A call can be called off. `UltraNetFtpOptions::isCancelled` is asked while
the call runs - as bytes move, and about once a second while none do, so a
stalled transfer is called off as promptly as a busy one; once it answers
true the call ends as `UltraNetResultCode::Cancelled` with the message
*called off*, and a listing is not tried again in another format. It runs on
the calling thread inside libcurl and must answer at once (an atomic flag).
Beside it every FTP call - listings and `DELE` as well as transfers - asks its
thread's abort check, `UltraNet_SetThreadAbortCheck(fn)` (`UltraNetCore.h`,
which returns the previous one), the same check the synchronous HTTP requests
ask: a caller behind a layer that builds the options, and a thread that wants
every call it makes stopped at once, set that one check. UltraFiler's drive
worker uses it to stop a preview download the user is no longer waiting for,
on an FTP drive or a cloud drive, and every transfer when the window closes.

A transfer can keep the file's date. On an upload,
`UltraNetFtpOptions::setRemoteModificationTime` (Unix seconds, UTC) is given
to the file once it is written - `MFMT YYYYMMDDHHMMSS name` on FTP, libcurl's
`mtime` quote command on SFTP - so the server's copy shows the date the file
was made, not the moment it arrived. The command is sent with libcurl's `*`
prefix: a server without `MFMT`, or one that refuses it, still has the file
and the upload still succeeds. On a download, `onRemoteModificationTime` is
told the server's date of the file (`MDTM` on FTP, the stat on SFTP,
through `CURLOPT_FILETIME`) once it has arrived, for the caller to give the
local copy - UltraNet writes the bytes and leaves the local file's dates to
the caller (UltraCloud's FTP provider sets them with
`UltraCanvas::SetFileTimes`). A server that does not say is not a failure.

What a failure says, whether or not anyone reads the log:

- `message` is libcurl's specific reason (its error buffer, not just the error
  class), with the server's refusal added when the last reply was a 4xx / 5xx.
- `diagnostics` is the connection chain (`UltraNetCurlError.h`) plus the last
  server reply.
- `UltraNetFtpOptions::inactivityTimeoutMs` (default 30 s) ends a call whose
  server has gone quiet — no reply to a command, no bytes of a listing or file
  — as *Connection timed out after N seconds of inactivity*. Before it, a data
  connection that opened and sent nothing held the call indefinitely.
- A listing tries MLSD, then LIST, then NLST only when the server refused the
  command; a failure to connect, sign in, set up TLS or the data connection, or
  a timeout, is reported once rather than three times, and an empty folder is
  listed with one request - also when the server lists nothing but the
  folder's own `.` / `..` (MLSD `cdir` / `pdir`, or `ls -la` style LIST),
  which is never taken for an entry, whatever name a `cdir` carries. A server
  that does not know MLSD (500 / 502 / 504) is remembered for the life of the
  process and listed with LIST from then on; a 550 refuses the folder, not
  the command, and is not taken as that.

Connections are kept open between calls. Each thread's calls share a libcurl
connection pool, so the next call on the same thread to the same server, as
the same user with the same TLS settings, takes up the connection the last one
left open - no connect, no login; the second pass of a listing that fell back
from MLSD runs on it too. The log says *Using the open connection to host -
already logged in*. A worker listing folder after folder therefore logs in
once. libcurl drops a connection idle for two minutes and one the server has
closed; `UltraNet_FtpCloseIdleConnections()` closes the calling thread's open
connections now (each is sent QUIT), and a thread's are closed when it ends,
every thread's by `UltraNet_Shutdown`. A caller whose work comes in bursts
closes them when it falls idle: before libcurl 8.10 the QUIT of a connection
whose network has since gone away waits up to two minutes for its reply.
(One pool per thread: libcurl does not support sharing connections between
threads that transfer at the same time.) A change - delete, rename, create or
remove a folder - takes up the kept connection too. Its commands (`DELE`,
`RNFR` / `RNTO`, `MKD`, `RMD`) go once libcurl has changed into the entry's
folder (`CURLOPT_POSTQUOTE`) and name the entry within it; libcurl goes back
to the folder that connection's login landed in first, so it does not matter
where the last listing left it. (Sent before the change of folder, as they
once were, they ran wherever the connection was, and a change needed a
connection of its own: a second login each time.)

A server that takes one connection per address (vsftpd's `max_per_ip`,
ProFTPD's `MaxClientsPerHost`) still turns away a call that needs a new one
while the thread keeps another open - one as another account on that server,
which libcurl does not take up for this one: *421 There are too many
connections from your internet address.*, or a 530 saying the maximum number
of clients is reached. Turned away so at the greeting or the login, before
anything was asked and with no byte moved, any FTP call closes the thread's
kept connection and is made again: at once, and after 0.3 s and 1 s more if
the server is still counting the closed one (the waits end early when the
call is called off). The log says *The server takes one connection at a
time: closing the one kept open and trying again*.

`Tests/UltraNet/test_ftp_log.cpp` drives all of it against a scripted FTP
server on loopback.

---

## Integration with sibling modules

| Caller | Uses UltraNet for |
|---|---|
| **UltraAI** adapters (Anthropic, OpenAI, ElevenLabs, …) | HTTPS REST + SSE-streamed responses + WebSocket live STT. See `UltraAI/Docs/UltraNetIntegration.md`. |
| **UltraCanvas apps** | Loading remote images / data, REST APIs, media downloads. |
| **IODeviceManager** | HTTP control of network cameras (ONVIF), printers, etc. |
| **Package / update tooling** | TLS-pinned downloads from ULTRA Store CDN. |
| **Future plugins** | Anything needing a transport — mail clients, MQTT brokers, SSH terminals. |

UltraNet itself depends on **UltraVault** (when present) for credential
lookup — keys, certs, tokens — instead of carrying secrets in caller
code. See `UltraAI/Docs/UltraVault.md` for the credential-storage
architecture.

---

## Conventions

* **Naming:** `UltraNet_<Action><Target>()` (e.g. `UltraNet_HttpGet`,
  `UltraNet_WebSocketSendText`). Types use `UltraNet<Type>`. Plugin
  interfaces use `I<Category>ProtocolPlugin`. Callbacks use
  `on<Event>` (base verb form).
* **Errors:** every blocking call returns `UltraNetResult`. Operator
  `bool` for quick success checks; structured fields for diagnostics. An
  HTTP request that failed in transit (no answer, TLS refused, timed out)
  carries the connection chain in `diagnostics`, as an FTP or mail failure
  does (`UltraNetCurlError.h`).
* **Handles:** zero (`0`) is invalid. Always check before use.
* **Security defaults:** TLS verification ON, minimum TLS 1.2,
  hostname check ON, `acceptInvalidCert` requires explicit opt-in.
* **Public-key pinning:** `UltraNetHttpOptions::pinnedPublicKey`
  (`"sha256//<base64>"`, from `UltraNet_PublicKeyPinOf`) is checked on every
  handshake, with `acceptInvalidCert` too - so a self-signed server can be
  trusted by its key and nothing else. A mismatch is `TlsPublicKeyMismatch`;
  a TLS backend that cannot pin gets verification switched back on rather
  than the pin dropped. `capturePeerCertificate` fills
  `UltraNetResponse::tlsInfo`, the pin included. IODeviceManager's trust on
  first use for scanners and printers is built on these.
* **Threading:** async callbacks run on the libcurl multi worker
  thread — callers must marshal to their own loop and not block.
* **Calling a transfer off:** a thread that runs synchronous HTTP requests
  or FTP uploads and downloads sets `UltraNet_SetThreadAbortCheck(fn)`; the
  transfers it makes ask `fn` as they run (libcurl's progress callback, so
  about once a second even while the server is silent) and end as
  `UltraNetResultCode::Cancelled` once it says true. UltraFiler's drive
  worker uses it so that quitting does not wait for a large upload to
  finish. Asynchronous requests are cancelled with `UltraNet_CancelRequest`.
* **Reserved:** never write `HttpClient`, `Connect`, `Download`,
  `ResolveHost` etc. at module level — always go through the
  `UltraNet_*` API. (Full reserved-pattern list lives in the master
  registry.)

---

## Status

| Component | State |
|---|---|
| Public API (master registry) | Locked at v1.0.0 |
| Core implementation | Stage 2/3 on libcurl: sync + async HTTP, chunked streaming, SSE, WebSocket, sessions, TLS, DNS |
| Linux / macOS / Windows backends | Working (system or vendored libcurl; WebSocket on libcurl >= 7.86 with ws, and on UltraNet's own client where the libcurl has none - macOS through 15) |
| ULTRA OS native backend | Planned |
| Plugins (SMTP, MQTT, SSH, ...) | Tracked separately |

Per-function status is not a table anyone has to maintain by hand: build and
run **`UltraNetApiStatus`**, which probes every public entry point on the
machine in front of you and reports it as WORKING, IMPLEMENTED (present but
unverifiable here), NOT IMPLEMENTED, or BROKEN.

```bash
cmake -S . -B build -DULTRACANVAS_BUILD_NET_TESTS=ON
cmake --build build --target UltraNetApiStatus
./build/bin/UltraNetApiStatus                     # or --format=markdown / --format=json
```

It brings its own HTTP, WebSocket, TCP/UDP and TLS peers, so it needs no
internet access. See [`ApiStatus.md`](ApiStatus.md).

---

## Reference

* **API status report** — [`ApiStatus.md`](ApiStatus.md) (the
  `UltraNetApiStatus` tool: statuses, options, how each area is verified,
  how to add a probe).
* **Master registry** — full function list, types, callbacks, plugin
  interfaces, reserved patterns, and security/performance rules.
* **UltraAI integration** — `UltraAI/Docs/UltraNetIntegration.md`
  (capability ↔ primitive map, SSE handling, threading model, adapter
  checklist, end-to-end examples).
* **Credential storage** — `UltraAI/Docs/UltraVault.md`.

---

*Part of ULTRA OS · MIT license · ULTRA OS Development GmbH*
