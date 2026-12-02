// OS/iOS/UltraNetAppleTrust.h
// The trust store of UltraNet's OpenSSL TLS on iOS (OS/Linux/UltraNetTlsImpl.cpp,
// which iOS builds as Android does): the system's, through the Security
// framework's SecTrust. iOS has no CA file an app could hand OpenSSL - its
// roots live in the system, kept current by software updates, with the ones
// a user or an MDM profile installed beside them - so a peer that OpenSSL's
// own store does not vouch for is asked of SecTrust instead.
//
// Part of the UltraNet library, not of the core: the platform glob leaves
// OS/<Platform>/UltraNet* files to ULTRANET_SOURCES (UltraCanvas/CMakeLists.txt).
// Version: 0.1.0
// Last Modified: 2026-12-01
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

typedef struct ssl_ctx_st SSL_CTX;

namespace ultranet_apple_trust {

    // Verify the peers of connections made from `ctx` against OpenSSL's store
    // first (a CA bundle, certificates added with UltraNet_TlsAddTrustedCert),
    // and against the system's through SecTrust when that store does not
    // vouch for the chain. The host name SSL_set1_host gave the connection is
    // checked by both. Nothing changes for a connection that verifies no peer.
    void UseSystemTrust(SSL_CTX* ctx);

} // namespace ultranet_apple_trust
