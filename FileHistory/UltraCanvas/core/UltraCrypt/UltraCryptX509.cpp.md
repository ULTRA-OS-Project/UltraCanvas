# UltraCanvas/core/UltraCrypt/UltraCryptX509.cpp

- **0.3.0** iOS: a chain OpenSSL finds no root for is judged by the system (SecTrust)
- **0.2.1** a signature that does not hold names its signer on every OpenSSL build: looked up by the signer info when CMS_verify attached none
- **0.2.0** the system's roots include Windows' ROOT store and macOS's anchors and trust settings
- **0.1.0**
