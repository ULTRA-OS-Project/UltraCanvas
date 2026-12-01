- **iOS: UltraNet.** Phase 4 of the iOS port (`Docs/UltraCanvas/iOSPortInvestigation.md`)
  begins with networking.
  - `-DULTRACANVAS_ENABLE_NET=ON` builds UltraNet for iOS. It needs the
    sysroot's net feature (`scripts/ios-bootstrap-sysroot.sh --with-net`), and
    is off unless asked for, as on Android. UltraNet's protocol plug-ins stay
    off: each is a module loaded at run time, which an iOS app may not do.
  - TLS is OpenSSL, the file Linux and Android build. iOS has no CA file to
    give it, so `OS/iOS/UltraNetAppleTrust.cpp` asks the system's trust store
    (SecTrust) about a chain OpenSSL's own store does not vouch for. libcurl
    does the same by itself, because UltraNet hands it no CA file on iOS - not
    even the Mac's, which the simulator could otherwise read.
  - The proxy comes from CFNetwork through the macOS file, and DNS from
    c-ares.
  - `ios-build.yml` builds the sysroots with the net feature and runs
    `UltraNetIosCheck` in the simulator: a lookup, an HTTPS fetch through
    libcurl and a handshake on UltraNet's own socket, each also refused for a
    server's wrong name.
  - UltraCrypt builds against the same OpenSSL. iOS cannot list the roots
    it trusts, so its certificate check finds no system roots there yet.
