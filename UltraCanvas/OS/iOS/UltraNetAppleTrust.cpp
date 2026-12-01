// OS/iOS/UltraNetAppleTrust.cpp
// SecTrust as the trust store of UltraNet's OpenSSL TLS on iOS: see
// UltraNetAppleTrust.h. The same arrangement libcurl's OpenSSL backend makes
// on Apple systems (USE_APPLE_SECTRUST), so a connection UltraNet opens on a
// raw socket and one libcurl opens trust the same certificates.
// Version: 0.1.0
// Last Modified: 2026-12-01
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraNetAppleTrust.h"

#if defined(ULTRACANVAS_IOS)

#include <openssl/ssl.h>
#include <openssl/x509.h>
#include <openssl/x509_vfy.h>

#include <CoreFoundation/CoreFoundation.h>
#include <Security/Security.h>

namespace {

    // `x` as a SecCertificate appended to `chain`; false when it does not
    // convert.
    bool AppendCertificate(CFMutableArrayRef chain, X509* x) {
        unsigned char* der = nullptr;
        const int length = i2d_X509(x, &der);
        if (length <= 0 || !der) return false;
        CFDataRef data = CFDataCreate(kCFAllocatorDefault, der, length);
        OPENSSL_free(der);
        if (!data) return false;
        SecCertificateRef certificate = SecCertificateCreateWithData(kCFAllocatorDefault, data);
        CFRelease(data);
        if (!certificate) return false;
        CFArrayAppendValue(chain, certificate);
        CFRelease(certificate);
        return true;
    }

    // Whether the system trusts the chain the peer sent - its certificate
    // first, then the ones it sent with it, which SecTrust may complete from
    // its own store - for a TLS server, and for the host name the connection
    // checks, if it checks one.
    bool SystemTrusts(X509_STORE_CTX* storeCtx) {
        X509* leaf = X509_STORE_CTX_get0_cert(storeCtx);
        if (!leaf) return false;
        CFMutableArrayRef chain = CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
        if (!chain) return false;
        if (!AppendCertificate(chain, leaf)) {
            CFRelease(chain);
            return false;
        }
        if (STACK_OF(X509)* sent = X509_STORE_CTX_get0_untrusted(storeCtx)) {
            for (int i = 0; i < sk_X509_num(sent); ++i) {
                X509* x = sk_X509_value(sent, i);
                if (x == leaf || X509_cmp(x, leaf) == 0) continue;
                // One that does not convert is left out: SecTrust can still
                // find that issuer itself, and fails the chain if it cannot.
                AppendCertificate(chain, x);
            }
        }

        // SSL_set1_host's name, the one OpenSSL's own check uses; none when
        // the connection does not check the host name.
        CFStringRef hostName = nullptr;
        if (X509_VERIFY_PARAM* param = X509_STORE_CTX_get0_param(storeCtx)) {
            if (const char* host = X509_VERIFY_PARAM_get0_host(param, 0)) {
                hostName = CFStringCreateWithCString(kCFAllocatorDefault, host, kCFStringEncodingUTF8);
            }
        }
        SecPolicyRef policy = SecPolicyCreateSSL(true, hostName);
        if (hostName) CFRelease(hostName);

        bool trusted = false;
        SecTrustRef trust = nullptr;
        if (policy && SecTrustCreateWithCertificates(chain, policy, &trust) == errSecSuccess && trust) {
            CFErrorRef error = nullptr;
            trusted = SecTrustEvaluateWithError(trust, &error);
            if (error) CFRelease(error);
        }
        if (trust) CFRelease(trust);
        if (policy) CFRelease(policy);
        CFRelease(chain);
        return trusted;
    }

    // OpenSSL's verification of the peer's chain, replaced: its own store
    // first, the system's second.
    int VerifyChain(X509_STORE_CTX* storeCtx, void* /*arg*/) {
        if (X509_verify_cert(storeCtx) == 1) return 1;

        // A connection that verifies no peer ignores the answer; SecTrust,
        // which may go to the network for a missing issuer, is not asked.
        SSL* ssl = static_cast<SSL*>(
                X509_STORE_CTX_get_ex_data(storeCtx, SSL_get_ex_data_X509_STORE_CTX_idx()));
        if (ssl && SSL_get_verify_mode(ssl) == SSL_VERIFY_NONE) return 0;

        const int opensslError = X509_STORE_CTX_get_error(storeCtx);
        if (SystemTrusts(storeCtx)) {
            X509_STORE_CTX_set_error(storeCtx, X509_V_OK);
            return 1;
        }
        // OpenSSL's reason (an unknown issuer, the wrong host name) is the
        // one SSL_get_verify_result reports, and UltraNet_TlsHandshake with it.
        X509_STORE_CTX_set_error(storeCtx,
                                 opensslError != X509_V_OK ? opensslError : X509_V_ERR_CERT_UNTRUSTED);
        return 0;
    }

} // namespace

void ultranet_apple_trust::UseSystemTrust(SSL_CTX* ctx) {
    if (ctx) SSL_CTX_set_cert_verify_callback(ctx, VerifyChain, nullptr);
}

#endif // ULTRACANVAS_IOS
