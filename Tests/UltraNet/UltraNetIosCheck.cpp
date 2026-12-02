// Tests/UltraNet/UltraNetIosCheck.cpp
// UltraNet on iOS, checked against real servers from inside the simulator:
// .github/workflows/ios-build.yml runs it there with `xcrun simctl spawn`,
// which returns its exit status. A command-line program, not an app, and
// linked against UltraNet alone - the core's static archive carries the iOS
// backend's main() (OS/iOS/UltraCanvasiOSMain.mm).
//
// What phase 4 of Docs/UltraCanvas/iOSPortInvestigation.md asks: a TLS fetch
// succeeds. Both TLS paths UltraNet has on iOS are tried, each once where the
// certificate must be accepted and once where it must not - a check that
// accepted everything would pass the first alone:
//   - libcurl's (UltraNet_Http*), whose OpenSSL verifies through Apple's
//     SecTrust when it is given no CA file (UltraNetHttpEasy.cpp);
//   - UltraNet's own on a raw socket (UltraNet_TlsWrap), OpenSSL with the
//     system's trust store through OS/iOS/UltraNetAppleTrust.cpp.
// And the name lookup (c-ares in the iOS sysroot), which both depend on.
//
// The refusals ask a server for a name it has no certificate for: by its
// address (no name to send, so curl checks the address against the
// certificate), or under a name that does not exist. Either way the server
// answers with a certificate for some other name - a default one, or a
// self-signed one - which must be refused as untrusted or not matching.
//
// Usage: UltraNetIosCheck [host]   (default example.com)
// Exit status: 0 when every check passed, 1 otherwise.
// Version: 0.1.0
// Last Modified: 2026-12-01
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraNet/UltraNetCore.h"
#include "UltraNet/UltraNetDns.h"
#include "UltraNet/UltraNetHttp.h"
#include "UltraNet/UltraNetSocket.h"
#include "UltraNet/UltraNetTls.h"

#include <cstdio>
#include <string>
#include <vector>

namespace {

    int g_failures = 0;

    void Report(bool ok, const std::string& what, const std::string& detail) {
        std::printf("%s %s%s%s\n", ok ? "PASS" : "FAIL", what.c_str(),
                    detail.empty() ? "" : ": ", detail.c_str());
        std::fflush(stdout);
        if (!ok) ++g_failures;
    }

    std::string Describe(const UltraNetResult& r) {
        std::string out = "code " + std::to_string(static_cast<int>(r.code));
        if (!r.message.empty()) out += ", " + r.message;
        return out;
    }

    bool IsCertificateRefusal(UltraNetResultCode code) {
        return code == UltraNetResultCode::TlsCertificateInvalid ||
               code == UltraNetResultCode::TlsCertificateExpired;
    }

    // The first IPv4 address of `host`, "" when it has none.
    std::string FirstAddress(const std::string& host) {
        std::vector<std::string> addresses;
        if (!UltraNet_DnsResolve(host, addresses, UltraNetDnsType::A) || addresses.empty()) return {};
        return addresses.front();
    }

    // A TLS handshake on a raw socket to host:443, verifying the certificate
    // for `name`. The handshake's result; `info` when it succeeded.
    UltraNetResult RawHandshake(const std::string& host, const std::string& name,
                                UltraNetTlsInfo& info) {
        const UltraNetHandle tcp = UltraNet_TcpConnect(host, 443);
        if (tcp == UltraNetInvalidHandle) {
            return UltraNetResult::Error(UltraNetResultCode::ConnectionRefused,
                                         "no TCP connection to " + host + ":443");
        }
        UltraNetResult result;
        if (UltraNet_TlsWrap(tcp, name) != tcp) {
            result = UltraNetResult::Error(UltraNetResultCode::TlsHandshakeFailed,
                                           "UltraNet_TlsWrap failed");
        } else {
            result = UltraNet_TlsHandshake(tcp);
            if (result) info = UltraNet_TlsGetInfo(tcp);
        }
        UltraNet_SocketClose(tcp);
        return result;
    }

} // namespace

int main(int argc, char** argv) {
    const std::string host = argc > 1 ? argv[1] : "example.com";
    // A server that answers any name with a certificate - a default one, or
    // its self-signed "no SNI" one - rather than closing the connection.
    const std::string otherHost = "www.google.com";

    const UltraNetResult init = UltraNet_Initialize();
    Report(static_cast<bool>(init), "UltraNet_Initialize", init ? "" : Describe(init));
    if (!init) return 1;
    std::printf("platform: %s\ntrust roots: %s\n",
                UltraNet_DescribePlatform().c_str(), UltraNet_DescribeTrustRoots().c_str());

    // Name lookup.
    const std::string address = FirstAddress(host);
    Report(!address.empty(), "DNS " + host, address);
    const std::string otherAddress = FirstAddress(otherHost);
    Report(!otherAddress.empty(), "DNS " + otherHost, otherAddress);

    // libcurl: accepted ...
    {
        UltraNetResponse response;
        const std::string url = "https://" + host + "/";
        const UltraNetResult r = UltraNet_HttpGet(url, response);
        Report(r && response.statusCode == 200 && !response.body.empty(),
               "HTTPS GET " + url,
               r ? "HTTP " + std::to_string(response.statusCode) + ", " +
                       std::to_string(response.body.size()) + " bytes"
                 : Describe(r));
    }
    // ... and refused: the certificate names no address.
    if (!otherAddress.empty()) {
        UltraNetResponse response;
        const std::string url = "https://" + otherAddress + "/";
        const UltraNetResult r = UltraNet_HttpGet(url, response);
        Report(!r && IsCertificateRefusal(r.code), "HTTPS GET " + url + " is refused",
               r ? "accepted (HTTP " + std::to_string(response.statusCode) + ")" : Describe(r));
    }

    // UltraNet's own TLS: accepted ...
    {
        UltraNetTlsInfo info;
        const UltraNetResult r = RawHandshake(host, host, info);
        Report(static_cast<bool>(r), "TLS handshake with " + host + " (UltraNet_TlsWrap)",
               r ? info.peerCertificateSubject + ", " + info.cipherSuite : Describe(r));
    }
    // ... and refused: a name the server has no certificate for.
    {
        UltraNetTlsInfo info;
        const std::string name = "ultracanvas-check.invalid";
        const UltraNetResult r = RawHandshake(otherHost, name, info);
        Report(!r && IsCertificateRefusal(r.code),
               "TLS handshake with " + otherHost + " as " + name + " is refused",
               r ? "accepted (" + info.peerCertificateSubject + ")" : Describe(r));
    }

    UltraNet_Shutdown();
    std::printf("UltraNetIosCheck: %s (%d failed)\n", g_failures == 0 ? "passed" : "FAILED", g_failures);
    return g_failures == 0 ? 0 : 1;
}
