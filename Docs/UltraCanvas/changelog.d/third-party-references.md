- **The lists of third-party sources match what the project uses.** The Demo's
  *Dependencies & Third Party* page, `Docs/Dependencies.md`,
  `THIRD_PARTY_LICENSES.md`, `master_dependencies.yaml` and the module overview
  were compared with the build files, the vendored folders, the packages' library
  lists and the hosts the applications ask.
  - Added: the Firefox Translations models, llama.cpp and Moonshine Voice
    (UltraAI), TDLib, signal-cli and vodozemac (UltraIM), libdatachannel and its
    parts, Opus and FFmpeg (UltraRTC), the ODBC and MongoDB drivers, mlkem-native,
    UltraNet's plug-in libraries, the audio codecs, spell checking, the fonts, the
    servers' Python packages, and the online sources (OpenStreetMap, Open-Meteo,
    NASA, EUMETSAT, Hugging Face, ...) with their terms.
  - Corrected: AudioFX names no library, because none of it is built yet; QOI is
    Dominic Szablewski's code, not the framework's own; the CorelDRAW reader is
    built on Windows; UltraNet's TLS is the system's on Windows and macOS; OCR
    downloads its language data and has no ONNX engine.
  - `THIRD_PARTY_LICENSES.md` has entries for what was bundled without one -
    the Ubuntu fonts, miniaudio, miniz, qrcodegen, KissFFT, stb_image, QOI, curl,
    the Rust crates, the UltraStore portal's Bootstrap and Dropzone - and a section
    on the libraries the packages carry. `media/fonts/Ubuntu-LICENCE.txt` is the
    Ubuntu Font Licence, which has to accompany the fonts.
  - On the Demo page a purpose longer than its column wraps instead of ending in
    "...", and the platform columns are wide enough for their longest line.
