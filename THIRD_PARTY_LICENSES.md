# Third-Party Licenses

UltraCanvas itself is distributed under the MIT License (see `LICENSE`).
It additionally bundles the third-party components listed below. Each retains
its own license; the full license texts are alongside the respective files.
This file comes with the finished packages too: the paths and links in it are
those of the source repository, https://github.com/ULTRA-OS-Project/UltraCanvas.
Every library the project uses - the ones it links from the system too - is in
[`Docs/Dependencies.md`](Docs/Dependencies.md), with its homepage, source and
licence; what the finished packages carry of those is under *Libraries the
packages carry* below.

---

## libsodium (cryptographic backend)

- **Used by:** UltraCrypt (`UltraCanvas/core/UltraCrypt/`), and through it the
  UCD document encryption envelope and every other consumer of framework
  cryptography.
- **Upstream:** https://github.com/jedisct1/libsodium
- **Linked, not vendored:** the system package is used
  (`libsodium-dev` / `brew install libsodium` /
  `mingw-w64-x86_64-libsodium`). No libsodium source is carried in this
  repository, and no libsodium type appears in any UltraCanvas public header.
- **License:** ISC License — Copyright (c) 2013-2025 Frank Denis.

---

## EFF Large Wordlist for Passphrases (the words of a spare key)

- **Used by:** ChatCube Direct
  (`UltraCanvas/Plugins/UltraIM/direct/DirectWordList.cpp`): the 7776 words
  the passphrase of a spare key is drawn from (`DirectSpareKey.h`).
- **Upstream:** https://www.eff.org/dice - "EFF's New Wordlists for Random
  Passphrases", Electronic Frontier Foundation, 2016 (the long list,
  `eff_large_wordlist.txt`).
- **Vendored:** the words alone, in the list's order, as a table in that
  source file; the dice numbers beside them are left out.
- **License:** Creative Commons Attribution 3.0 United States (CC BY 3.0 US)
  - https://creativecommons.org/licenses/by/3.0/us/ - Copyright Electronic
  Frontier Foundation.

---

## FineWeb and FineWeb-2 (the most common words of 27 languages)

- **Used by:** the spell checker (`UltraCanvas/core/SpellCheckCommonWords.cpp`),
  which weighs a misplaced space with them: "mor eintelligent".
- **Upstream:** https://huggingface.co/datasets/HuggingFaceFW/fineweb-2 and,
  for English, https://huggingface.co/datasets/HuggingFaceFW/fineweb - text of
  public web pages collected by Hugging Face from Common Crawl.
- **Vendored:** none of the text. The 3000 words that stand most often in some
  8000 pages of each language, in that order, as
  `scripts/generate_common_words.py` counted them.
- **License:** Open Data Commons Attribution License (ODC-BY) v1.0 -
  https://opendatacommons.org/licenses/by/1-0/ ; the use of Common Crawl's data
  is also subject to its terms of use, https://commoncrawl.org/terms-of-use .

---

## Brotli (the .br copies of a site's files)

- **Used by:** UltraSite (`UltraSite/core/UltraSiteAssets.cpp`), for the
  `.br` copies `BuildOptions::precompress` writes beside a site's pages,
  stylesheet and scripts. Optional: without it those copies are left out.
- **Upstream:** https://github.com/google/brotli
- **Linked, not vendored:** the system package is used (`libbrotli-dev` /
  `brew install brotli` / `mingw-w64-x86_64-brotli`), found through
  pkg-config (`libbrotlienc`). No Brotli source is carried in this
  repository, and no Brotli type appears in any UltraCanvas public header.
- **License:** MIT License — Copyright (c) 2009, 2010, 2013-2016 by the
  Brotli Authors.

---

## OpenSSL 3 libcrypto (UltraCrypt's X.509, CMS, RSA and ECDSA)

- **Used by:** UltraCrypt's X.509 and CMS (`UltraCanvas/core/UltraCrypt/UltraCryptX509.cpp`,
  `UltraCryptX509.h`) and its RSA / ECDSA checks (`UltraCryptPublicKey.h`),
  and through them UltraMail's S/MIME and the UltraDBAdmin relay's ID-token
  signature. Optional: without
  OpenSSL 3 those calls answer `BackendUnavailable`. (UltraNet links OpenSSL
  for TLS on Linux and Android, UltraRTC for DTLS; those are listed with them.)
- **Upstream:** https://github.com/openssl/openssl
- **Linked, not vendored:** the system package (`libssl-dev`; MSYS2's
  `openssl`), on macOS vcpkg's build for macOS 14 (`MacOS/deps/vcpkg.json`),
  bundled as a dylib in the suite's shared `Frameworks/`. No OpenSSL source is
  carried in this repository, and no OpenSSL type appears in any UltraCanvas
  public header.
- **License:** Apache License 2.0 (OpenSSL 3.0 and later). A binary
  distribution that carries the library carries its licence text.

---

## mlkem-native (UltraCrypt's ML-KEM)

- **Used by:** UltraCrypt's key encapsulation
  (`UltraCanvas/core/UltraCrypt/UltraCryptKem.cpp`), which wraps it
  completely, and through it ChatCube Direct's messages.
- **Upstream:** https://github.com/pq-code-package/mlkem-native (version
  2.1.0), a fork of the public domain Kyber reference implementation.
- **Vendored at:** `UltraCanvas/third_party/mlkem-native`: the portable C of
  its `mlkem/` folder, unmodified, without the assembler backends.
- **License:** Apache-2.0 OR ISC OR MIT, used under the MIT License -
  Copyright (c) The mlkem-native project authors.
- **Full text:** `UltraCanvas/third_party/mlkem-native/LICENSE`

---

## ANGLE (OpenGL ES and EGL on Metal, iOS)

- **Used by:** GL surfaces on iOS (`UltraCanvasGLSurface`, the GL charts and
  model views), through the EGL context manager
  (`UltraCanvas/OS/Android/GLContextManagerEGL_Android.cpp`). Optional: an iOS
  build without it has no GL surfaces.
- **Upstream:** https://chromium.googlesource.com/angle/angle
- **Linked, not vendored:** built from source by vcpkg into the iOS sysroot,
  statically (`scripts/ios-bootstrap-sysroot.sh --with-gl`), from an overlay of
  vcpkg's port (`UltraCanvas/OS/iOS/packaging/ports/angle`) whose only changes
  are an iOS build. No ANGLE source is carried in this repository, and no
  ANGLE type appears in any UltraCanvas public header.
- **License:** BSD 3-Clause License - Copyright 2018 The ANGLE Project
  Authors. An app that carries it carries its licence text.

---

## wasmtime (WebAssembly engine)

- **Used by:** the WasmHost module (`UltraCanvas/core/WasmHost/`), and through
  it UltraWeb, which runs WebAssembly apps.
- **Upstream:** https://github.com/bytecodealliance/wasmtime
- **Downloaded, not vendored:** `cmake/UltraCanvasWasmtime.cmake` fetches the
  v49.0.2 prebuilt C API for the build platform and checks its SHA-256 (or
  uses `ULTRACANVAS_WASMTIME_DIR`), and links `libwasmtime` statically into
  the applications that use WasmHost. No wasmtime source is carried in this
  repository, and no wasmtime type appears in any UltraCanvas public header.
  Binary distributions carry wasmtime's `LICENSE`, which the archive ships.
- **License:** Apache License 2.0 with the LLVM exception
  (`Apache-2.0 WITH LLVM-exception`) — Copyright the Bytecode Alliance
  contributors.

---

## TDLib (Telegram Database Library)

- **Used by:** the UltraIM Telegram provider
  (`UltraCanvas/Plugins/UltraIM/telegram/`), and through it ChatCube's
  Telegram account.
- **Upstream:** https://github.com/tdlib/td
- **Downloaded, not vendored, and loaded at run time, not linked:**
  `cmake/UltraCanvasTdlib.cmake` fetches the prebuilt libtdjson 1.8.69 for
  the build platform from the `tdjson` wheel on PyPI
  (https://pypi.org/project/tdjson/), checks its SHA-256, and puts it in
  `Plugins/UltraIM/tdlib/`, which the packages ship next to the provider
  modules; the provider dlopens it through its JSON interface. No TDLib
  source is carried in this repository, and no TDLib type appears in any
  UltraCanvas public header. On macOS and Windows the wheel's OpenSSL 1.1
  (Apache License 2.0 / OpenSSL License) and zlib (zlib License) libraries
  ship beside it; the Windows wheel also carries the MSVC runtime
  `msvcp140.dll` (Microsoft's redistribution terms).
- **License:** Boost Software License 1.0 (`BSL-1.0`) — Copyright Aliaksei
  Levin and Arseny Smirnov.

---

## Hunspell (portable spell checking engine)

- **Used by:** the spell check service
  (`UltraCanvas/core/SpellCheckBackendHunspell.cpp`) as the portable backend,
  and the only one on Android and WebAssembly.
- **Upstream:** https://github.com/hunspell/hunspell
- **Linked, not vendored:** the system package is used (`libhunspell-dev` /
  `brew install hunspell` / `vcpkg install hunspell`). No Hunspell source is
  carried in this repository, and no Hunspell type appears in any UltraCanvas
  public header - `ISpellCheckBackend` wraps it entirely. Optional: without it
  the backend compiles to a stub that reports zero dictionaries.
- **License:** tri-license GPL 2.0 / LGPL 2.1 / MPL 1.1 - Copyright (c)
  2002-2025 Kevin Hendricks, Laszlo Nemeth and contributors. UltraCanvas links
  it under the LGPL 2.1 option.

---

## Enchant (Linux spell checking broker)

- **Used by:** the native Linux spell backend
  (`UltraCanvas/OS/Linux/UltraCanvasSpellCheckSupport.cpp`).
- **Upstream:** https://github.com/AbiWord/enchant
- **Linked, not vendored:** the system package is used (`libenchant-2-dev`).
  Optional: without it `CreateNativeSpellCheckBackend()` returns `nullptr` and
  the service falls back to Hunspell.
- **License:** LGPL 2.1 or later, with a linking exception for the bundled
  provider plugins - Copyright (c) 2003-2024 Dom Lachowicz and contributors.

---

## Manrope and Inter (the UltraStore shop design's fonts)

- **Used by:** every application through `media/fonts` (registered at start
  with the Ubuntu family); UltraStore's window names them - Manrope for the
  display text, Inter for the body text - after the UltraStore shop design.
- **Upstream:** Manrope by Mikhail Sharanda — https://github.com/sharanda/manrope;
  Inter by Rasmus Andersson — https://github.com/rsms/inter. Both taken from
  Google Fonts (https://github.com/google/fonts, `ofl/manrope`, `ofl/inter`)
  as the variable fonts.
- **Vendored at:** `media/fonts/Manrope-Variable.ttf`, `media/fonts/Inter-Variable.ttf`
- **License:** SIL Open Font License 1.1 — freely usable, embeddable and
  redistributable, commercial use permitted; the fonts may not be sold by
  themselves. Copyright 2018 The Manrope Project Authors; copyright 2016 The
  Inter Project Authors.
- **Full text:** `media/fonts/Manrope-OFL.txt`, `media/fonts/Inter-OFL.txt`

## Ubuntu font family (the framework's default fonts)

- **Used by:** every application: the Ubuntu and Ubuntu Mono fonts are
  registered at start and are the default text and code fonts.
- **Upstream:** https://design.ubuntu.com/font,
  https://launchpad.net/ubuntu-font-family (0.83; Ubuntu Thin is the 2015
  version, Ubuntu Mono 0.80).
- **Vendored at:** `media/fonts/Ubuntu*.ttf`, `media/fonts/UbuntuMono*.ttf`,
  unmodified.
- **License:** Ubuntu Font Licence 1.0 — free to use, embed, bundle and
  redistribute with any software, as long as the copyright and the licence come
  along; a changed version must not keep the name "Ubuntu". Copyright 2010,
  2011, 2015 Canonical Ltd. Ubuntu and Canonical are registered trademarks of
  Canonical Ltd.
- **Full text:** `media/fonts/Ubuntu-LICENCE.txt`

---

## MicroTeX (LaTeX math engine)

- **Used by:** the LaTeX math plugin (`ULTRACANVAS_PLUGIN_LATEX`).
- **Upstream:** https://github.com/NanoMichael/MicroTeX (the `openmath` /
  Uni-math branch).
- **Vendored at:** `UltraCanvas/third_party/microtex/lib`
- **License:** MIT License — Copyright (c) 2020 Nano Michael.
- **Full text:** `UltraCanvas/third_party/microtex/LICENSE-MicroTeX.txt`

Local modifications to the vendored copy are limited and clearly marked in the
source with an `[UltraCanvas local patch]` comment:

- `lib/utils/utils.cpp` — `defaultLocale()` now probes a list of locale names
  and falls back to the classic "C" locale instead of hard-failing when
  `en_US.UTF-8` is not installed on the host.
- `lib/microtexconfig.h` — provided directly (instead of being generated by the
  upstream CMake `configure_file`) for the minimal, path-render build.

The engine is built in **Uni-math** mode with glyphs rendered as vector paths
(`GLYPH_RENDER_TYPE=1`). The legacy Computer Modern / AMS bitmap-era font tree
(`cm*`, `ms*`, `special.ttf`, `res/fonts`, …) is **not** vendored or used.

---

## nlohmann/json (JSON for Modern C++)

- **Used by:** the UltraNet JMAP plug-in (`ULTRACANVAS_PLUGIN_JMAP`), the
  Documents plug-in's JSON handling and VideoFX project files
  (`VideoFX/core/VideoFXProject.cpp`).
- **Website:** https://json.nlohmann.me/
- **Upstream:** https://github.com/nlohmann/json (v3.12.0, single-header
  release).
- **Vendored at:** `UltraCanvas/third_party/nlohmann/json.hpp`
- **License:** MIT License — Copyright (c) 2013–2025 Niels Lohmann.
- **Full text:** embedded in the vendored header
  (`SPDX-License-Identifier: MIT`).

The header is vendored verbatim from the upstream v3.12.0 release with no
local modifications.

---

## Moonshine Voice (+ ONNX Runtime)

- **Used by:** the UltraAI local text-to-speech adapter
  (`ULTRAAI_ADAPTER_MOONSHINE`, off by default).
- **Website:** https://github.com/moonshine-ai/moonshine
- **Upstream:** the prebuilt library archive of release v0.1.6, fetched at
  configure time and checked against the SHA-256 recorded in
  `UltraAI/adapters/moonshine/CMakeLists.txt`; not vendored in this
  repository.
- **License:** MIT License - Copyright (c) 2025 Useful Sensors, Inc. (dba
  Moonshine AI) - for the code. The archive carries ONNX Runtime (MIT
  License - Copyright (c) Microsoft Corporation).
- **Full text:** `LICENSE` in the Moonshine repository.

Linked into `UltraAI_AdapterMoonshine` only when the adapter option is
enabled. Moonshine's speech-to-text models for some languages are under its
own Community License; the adapter uses none of them. The voices it speaks
with are not in the archive: they are fetched by the user's machine and
have their own terms - Kokoro-82M's weights are Apache-2.0, and a Piper
voice carries the licence of its training data, which is why the adapter
speaks only the reviewed ones (`Docs/Modules/UltraAI/Adapters.md`,
"Which voices").

---

## Firefox Translations models

- **Used by:** the UltraAI offline translator
  (`ULTRAAI_ADAPTER_MARIAN`, off by default), as data it reads; and by
  ChatCube and the demo app, which are built with it and download a language
  when their user asks for that.
- **Website:** https://github.com/mozilla/translations
- **Upstream:** Mozilla's published model files, fetched by the application
  or by `scripts/fetch_translation_models.py` and checked against the SHA-256
  in `UltraAI/adapters/marian/src/MarianModels.cpp`; not vendored in this
  repository and not in any package. A release of this repository
  (`translation-models-r3`) carries them unchanged, with the licence and the
  address of their sources.
- **License:** Mozilla Public License 2.0.

The engine that reads them (`UltraAI/adapters/marian/`) is this project's own
code. An application that ships or mirrors the models passes the licence on
with them.

---

## llama.cpp (+ ggml)

- **Used by:** the UltraAI local inference adapter
  (`ULTRAAI_ADAPTER_LLAMACPP`, off by default).
- **Website:** https://github.com/ggml-org/llama.cpp
- **Upstream:** fetched at configure time via CMake FetchContent, pinned to
  the commit recorded in `ULTRAAI_LLAMACPP_GIT_TAG`
  (`UltraAI/adapters/llamacpp/CMakeLists.txt`); not vendored in this
  repository.
- **License:** MIT License — Copyright (c) 2023-2026 The ggml authors.
- **Full text:** `LICENSE` in the fetched source tree.

Built as static libraries and linked into `UltraAI_AdapterLlama` only when
the adapter option is enabled; no sources are modified.

The UltraAI local runtime (`UltraAI/runtime/`, `ULTRAAI_LOCAL_RUNTIME`)
also uses llama.cpp, in another way: it downloads the project's own
prebuilt `llama-server` release archive (build b13171, pinned by SHA-256 in
`UltraAI/runtime/src/LocalRuntimeBuiltinData.cpp`) onto the user's machine
when a model is first asked for, unpacks it with its `LICENSE` file beside
the executable, and runs it as a child process. Nothing of it is linked or
redistributed with the suite.

---

## Latin Modern Math (math font)

- **Used by:** the LaTeX math plugin as the default OpenType math font, together
  with its pre-generated `.clm2` metrics.
- **Upstream:** GUST e-foundry — https://www.gust.org.pl/projects/e-foundry/lm-math
  (also on CTAN: https://ctan.org/pkg/lm-math).
- **Vendored at:** `media/microtex/latinmodern-math.otf` and
  `media/microtex/latinmodern-math.clm2`
- **License:** GUST Font License (GFL), an instance of the LaTeX Project Public
  License (LPPL) — freely usable and redistributable, commercial use permitted.
  Copyright 2012–2014 B. Jackowski, P. Strzelczyk and P. Pianowski (on behalf of
  TeX Users Groups).
- **Full text:** `media/microtex/LICENSE-LatinModernMath.txt`

The `.clm2` file is a binary metrics + glyph-path table derived from the OTF by
MicroTeX's `prebuilt/otf2clm.py` tool; it is a transformed representation of the
same font and is covered by the same license.

---

## Noto Sans Myanmar (demo font)

- **Used by:** the DemoApp's *WYSIWYG — Chinese, Arabic & Myanmar* page, which
  registers it for its own process with `RegisterFontFile()` so the Myanmar
  sample renders on systems without a Myanmar font. The framework does not
  load it.
- **Upstream:** The Noto Project — https://github.com/notofonts/myanmar
  (version 2.107, the static Regular and Bold instances).
- **Vendored at:** `media/textsamples/fonts/NotoSansMyanmar-Regular.ttf` and
  `media/textsamples/fonts/NotoSansMyanmar-Bold.ttf`
- **License:** SIL Open Font License 1.1 — Copyright 2022 The Noto Project
  Authors.
- **Full text:** `media/textsamples/fonts/OFL.txt`

---

## Noto Color Emoji and Noto Emoji (emoji fonts)

- **Used by:** every application on Linux, Windows and Android, for emoji in
  any text: the emoji setting (UOS-Settings, Appearance > Emoji;
  `UltraCanvasEmojiSettings.h`) loads one of them at start - the colour font
  by default, the black-and-white one when chosen, the colour one behind the
  system's emoji font under *System*. macOS bundles leave them out.
- **Upstream:** Google — https://github.com/googlefonts/noto-emoji
  (Noto Color Emoji 2.047, the CBDT build of 2024-08-27; Noto Emoji 3.006,
  the static Regular instance as served by Google Fonts).
- **Vendored at:** `media/emoji/NotoColorEmoji.ttf` and
  `media/emoji/NotoEmoji-Regular.ttf`
- **License:** SIL Open Font License 1.1 — Copyright 2013-2024 Google Inc.
  and the Noto Emoji authors.
- **Full text:** `media/emoji/OFL.txt`

---

## yyjson (JSON engine)

- **Used by:** the DataFormats section's `UltraCanvasJSON` module
  (`UltraCanvas/{include,core}/DataFormats/`), which wraps it completely —
  yyjson types never appear in public UltraCanvas headers.
- **Upstream:** https://github.com/ibireme/yyjson (version 0.12.0).
- **Vendored at:** `UltraCanvas/third_party/yyjson`
- **License:** MIT License — Copyright (c) 2020 YaoYuan.
- **Full text:** `UltraCanvas/third_party/yyjson/LICENSE-yyjson.txt`

The vendored copy is unmodified upstream source (`yyjson.h` / `yyjson.c`).

---

## miniz (ZIP and Deflate)

- **Used by:** the core's ZIP reader and writer (ODS, XLSX, DOCX, EPUB, UCD).
- **Upstream:** https://github.com/richgel999/miniz (3.0.2).
- **Vendored at:** `UltraCanvas/third_party/miniz`
- **License:** MIT License — Copyright 2013-2014 RAD Game Tools and Valve
  Software; copyright 2010-2014 Rich Geldreich and Tenacious Software LLC.
- **Full text:** `UltraCanvas/third_party/miniz/LICENSE`

---

## qrcodegen (QR code generator)

- **Used by:** the QR code element and everything that shows a QR code.
- **Upstream:** https://github.com/nayuki/QR-Code-generator
  (https://www.nayuki.io/page/qr-code-generator-library).
- **Vendored at:** `UltraCanvas/Plugins/QRCode/third_party`
- **License:** MIT License — Copyright (c) Project Nayuki.
- **Full text:** `UltraCanvas/Plugins/QRCode/third_party/LICENSE`

---

## KissFFT (fast Fourier transform)

- **Used by:** the waveform and spectrogram elements, and AudioFX for its noise
  reduction and time stretch.
- **Upstream:** https://github.com/mborgerding/kissfft
- **Vendored at:** `UltraCanvas/libspecific/FFT`
- **License:** BSD 3-Clause — Copyright (c) 2003-2010 Mark Borgerding.
- **Full text:** `UltraCanvas/libspecific/FFT/COPYING`

---

## miniaudio (audio playback and capture)

- **Used by:** the core's audio backend on every platform; it also reads WAV,
  MP3 and FLAC and writes WAV.
- **Upstream:** https://miniaud.io, https://github.com/mackron/miniaudio
  (0.11.25).
- **Vendored at:** `UltraCanvas/libspecific/Audio/miniaudio.h`
- **License:** a choice of public domain (Unlicense) or MIT No Attribution
  (MIT-0) — Copyright 2026 David Reid. Used under MIT-0.
- **Full text:** at the end of `miniaudio.h`

---

## QOI (the "Quite OK Image" format)

- **Used by:** the core's QOI reader and writer
  (`UltraCanvas/libspecific/Cairo/qoi.cpp`, `VipsQOILoader.cpp`).
- **Upstream:** https://qoiformat.org, https://github.com/phoboslab/qoi
- **Vendored at:** `UltraCanvas/libspecific/Cairo/qoi.h`
- **License:** MIT License — Copyright (c) 2021 Dominic Szablewski.
- **Full text:** at the start of `qoi.h`

---

## stb_image (picture decoder)

- **Used by:** the core's BMP loader (`VipsBmpPlugin.cpp`) on every platform,
  and JPEG, BMP and GIF in the browser build that has no libvips
  (`StbRasterDecode.cpp`).
- **Upstream:** https://github.com/nothings/stb (stb_image 2.30).
- **Vendored at:** `UltraCanvas/third_party/stb`
- **License:** a choice of MIT License — Copyright (c) 2017 Sean Barrett — or
  public domain (Unlicense). Used under MIT.
- **Full text:** at the end of `stb_image.h`

---

## curl (libcurl, for systems whose own has no WebSocket support)

- **Used by:** UltraNet, where the system's libcurl was built without
  WebSockets (Ubuntu 22.04's, for one); everywhere else the system's is linked.
- **Upstream:** https://curl.se, https://github.com/curl/curl (8.21.0).
- **Vendored at:** `UltraCanvas/third_party/curl`
- **License:** the curl license (MIT style) — Copyright (c) 1996 - 2026, Daniel
  Stenberg and many contributors.
- **Full text:** `UltraCanvas/third_party/curl/COPYING`

---

## Rust crates: vodozemac, VTracer and visioncortex

- **Used by:** the Matrix provider's end-to-end encryption (vodozemac 0.11.1,
  `UltraCanvas/Plugins/UltraIM/matrix/olm-c`) and the Vectorizer plugin
  (VTracer 0.6.5 and visioncortex 0.8.10,
  `UltraCanvas/Plugins/Vectorizer/vtracer-c`).
- **Upstream:** https://github.com/matrix-org/vodozemac,
  https://github.com/visioncortex/vtracer,
  https://github.com/visioncortex/visioncortex. Built with Cargo through
  Corrosion (https://github.com/corrosion-rs/corrosion, MIT; a build tool, in
  no package).
- **Not vendored:** Cargo downloads them from crates.io at build time, at the
  versions the `Cargo.lock` next to each names; the lock files also name the
  crates these bring along. All are linked statically into the plug-in.
- **License:** vodozemac — Apache License 2.0; VTracer and visioncortex — a
  choice of MIT License or Apache License 2.0, Copyright (c) 2023-2026 TSANG,
  Hao Fung. Used under MIT.

---

## libdatachannel (WebRTC engine) with libjuice, usrsctp, libsrtp and plog

- **Used by:** the UltraRTC module (`UltraCanvas/core/UltraRTC/`), which wraps
  it completely — no libdatachannel type appears in a public UltraCanvas
  header — and through it ChatCube's peer-to-peer chat and calls.
- **Upstream:** https://github.com/paullouisageneau/libdatachannel (v0.24.6),
  https://github.com/paullouisageneau/libjuice, https://github.com/sctplab/usrsctp,
  https://github.com/cisco/libsrtp, https://github.com/SergiusTheBest/plog.
- **Vendored at:** `UltraCanvas/third_party/libdatachannel` (submodules under
  `deps/`); versions and the directories removed are in `VENDORED.md` there.
  Sources are unmodified.
- **Licenses:**
  - libdatachannel — Mozilla Public License 2.0, Copyright (c) 2019 Paul-Louis
    Ageneau and contributors. Full text: `UltraCanvas/third_party/libdatachannel/LICENSE`.
  - libjuice — Mozilla Public License 2.0, Copyright (c) 2020 Paul-Louis
    Ageneau. Full text: `.../deps/libjuice/LICENSE`.
  - usrsctp — BSD 3-Clause. Full text: `.../deps/usrsctp/LICENSE.md`.
  - libsrtp — BSD 3-Clause, Copyright (c) 2001-2017 Cisco Systems, Inc.
    Full text: `.../deps/libsrtp/LICENSE`.
  - plog — MIT License, Copyright (c) 2022 Sergey Podobry. Full text:
    `.../deps/plog/LICENSE`.

MPL-2.0 is file-level copyleft: the vendored files stay under MPL-2.0 and
their source is published here; UltraCanvas's own files are unaffected.

---

## rlottie (Lottie animation renderer)

- **Used by:** ChatCube (`Apps/ChatCube/ui/ChatCubeLottie.cpp`), to play
  Telegram's animated stickers and animated emoji; no rlottie type appears in
  a header of its own. Built from the vendored copy only where the system has
  no rlottie package (Windows / MSYS2, macOS).
- **Upstream:** https://github.com/Samsung/rlottie (commit `e3026b1`).
- **Vendored at:** `UltraCanvas/third_party/rlottie`; what was removed and the
  two build files added are in `VENDORED.md` there. Sources are unmodified.
- **Licenses:**
  - rlottie — MIT License, Copyright 2020 (see `AUTHORS`). Full text:
    `UltraCanvas/third_party/rlottie/licenses/COPYING.MIT`.
  - `src/vector` (parts from Skia) — BSD 3-Clause, Copyright (c) 2011 Google
    Inc. Full text: `.../licenses/COPYING.SKIA`.
  - `src/vector/freetype` — The FreeType Project License (FTL). Full text:
    `.../licenses/COPYING.FTL`.
  - `src/vector/stb` (stb_image) — MIT License, Copyright (c) 2017 Sean
    Barrett. Full text: `.../licenses/COPYING.STB`.
  - `src/lottie/rapidjson` — MIT License, Copyright (C) 2015 THL A29 Limited,
    a Tencent company, and Milo Yip. Full text: `.../licenses/COPYING.RPD`.
  - `src/vector/vinterpolator.cpp` — Mozilla Public License 2.0. Full text:
    `.../licenses/COPYING.MPL`.

The FTL asks that documentation of a product built with it credit The
FreeType Project; this entry does that. MPL-2.0 is file-level copyleft: the
one MPL file stays under it and its source is published here.

---

## OpenCV frontal-face Haar cascade (face model data)

- **Used by:** VideoFX's built-in face detector (`VideoFX/core/VideoFXFaces.*`,
  `VideoFX_DetectFaces`), which slideshows use to keep faces in shot.
- **Upstream:** https://github.com/opencv/opencv/tree/4.x/data/haarcascades —
  `haarcascade_frontalface_alt.xml`, stump-based 20x20 gentle AdaBoost
  frontal face detector created by Rainer Lienhart; taken unmodified from the
  `opencv-python-headless` 4.10.0.84 wheel.
- **Vendored at:** `UltraCanvas/third_party/opencv_haarcascade` (the XML,
  unmodified). VideoFX compiles a table generated from it
  (`VideoFX/core/VideoFXFaceCascade.inc`, by `scripts/generate_face_cascade.py`)
  and evaluates it with its own code: **only the trained data is used — no
  OpenCV code is carried or linked.**
- **License:** Intel License Agreement For Open Source Computer Vision Library
  — Copyright (C) 2000, Intel Corporation, all rights reserved. A 3-clause
  BSD-style licence: source redistributions keep the notice; binary
  redistributions reproduce it in their documentation.
- **Full text:** `UltraCanvas/third_party/opencv_haarcascade/LICENSE` (it is
  also the XML's own header, and is cited in the generated table).

---

## dingbat-to-unicode (symbol-font character tables)

- **Used by:** the Word document readers' symbol-font mapping
  (`UltraCanvas/Plugins/Documents/Word/UltraCanvasSymbolFonts.cpp`), which
  turns text set in Symbol, Wingdings 1–3 and Webdings into Unicode.
- **Upstream:** https://github.com/mwilliamson/dingbat-to-unicode (npm
  package version 1.0.2).
- **What is included:** only its character tables, converted to C arrays in
  `UltraCanvas/Plugins/Documents/Word/UltraCanvasSymbolFontTable.inc` by
  `scripts/generate_symbol_font_map.py`. No code.
- **License:** BSD 2-Clause — Copyright (c) 2021, Michael Williamson. The
  notice is reproduced at the top of the generated table.

---

## wlr-protocols and ext-workspace (Wayland protocol definitions for the desktop shell)

- **Used by:** the Wayland desktop shell backend
  (`UltraCanvas/OS/Linux/Wayland/`): `wlr-layer-shell-unstable-v1` places
  the desktop window and its bars' reserved edges,
  `wlr-foreign-toplevel-management-unstable-v1` lists and drives the other
  clients' windows, `wlr-screencopy-unstable-v1` copies the screen with the
  mouse pointer for a recording, `ext-workspace-v1` reads and switches the
  virtual desktops. Only in a build with `ULTRACANVAS_WAYLAND=ON`.
- **Upstream:** https://gitlab.freedesktop.org/wlroots/wlr-protocols (the
  three wlr files; the screencopy one from grim 1.4.0, which carries its
  version 1), https://gitlab.freedesktop.org/wayland/wayland-protocols
  (ext-workspace, from its 1.39).
- **What is included:** the four protocol XML files under
  `UltraCanvas/OS/Linux/Wayland/protocols/`; `wayland-scanner` generates
  the C bindings from them at build time. They are vendored because
  `wayland-protocols` does not carry the wlr ones and carries ext-workspace
  only from 1.39 (Ubuntu 22.04 packages 1.25). One change: the layer
  shell's `get_layer_surface` argument named `namespace` is named `scope`
  here, since the generated header is included from C++ and `namespace`
  is a keyword there (the wire protocol is the same; argument names are
  not on the wire).
- **License:** MIT-style (the X11 / HPND wording the Wayland protocols
  use) — Copyright © 2017 Drew DeVault (layer shell), Copyright © 2018 Ilia
  Bozhinov (foreign toplevel management), Copyright © 2018 Simon Ser
  (screencopy), Copyright © 2019 Christopher
  Billington, 2020 Ilia Bozhinov, 2022 Victoria Brekenfeld (ext-workspace).
  Each file carries its notice.

---

## libcdr (CorelDRAW reader) — vendored and patched

- **Used by:** the CDR plugin (`UltraCanvas/Plugins/Vector/CDR/`) and, through
  it, `CDRConverter` in the Vector plugin — CorelDRAW files open as editable
  drawings through `UltraCanvasFileLoader::LoadVectorDocument`.
- **Upstream:** https://git.libreoffice.org/libcdr (The Document Liberation
  Project; the engine LibreOffice uses)
- **Vendored, modified:** `UltraCanvas/third_party/libcdr/`, based on commit
  `4401de4` (newer than release 0.1.7), with two fixes — bitmap transparency
  masks and PowerClip contents — listed in its `README.md` and carried as
  `ultracanvas.patch`. Built as the static library `ultracanvas_libcdr` when
  librevenge, lcms2, ICU, zlib and the Boost headers are present; otherwise
  the system libcdr is linked instead.
- **License:** Mozilla Public License 2.0 (`third_party/libcdr/COPYING.MPL`),
  contributors listed in `third_party/libcdr/AUTHORS`. The modified files are
  available in source form in this repository, as the MPL requires; the
  rest of UltraCanvas is not affected by it (file-level copyleft).
- **Dependencies (linked, not vendored):** librevenge (MPL 2.0 / LGPL 2.1+),
  lcms2 (MIT), ICU (Unicode License), zlib (zlib License), Boost headers
  (Boost Software License 1.0).

---

## AAC decoders (optional, and copyleft — read before enabling)

- **Used by:** `UltraCanvas/libspecific/Audio/AudioCodecsAAC.cpp`, to decode
  the AAC bitstream inside `.m4a` / `.m4b` files and raw `.aac` streams. The
  MPEG-4 container itself is parsed in-tree by `Mp4AudioDemux`, so only the
  bitstream decode comes from outside.
- **Neither is vendored, and neither is required.** CMake looks for them on
  the build host and compiles the binding only when one is present:
  FAAD2 via `find_library(faad)`, fdk-aac via `pkg_check_modules(fdk-aac)`.
  A build with neither - every UltraCanvas package - still plays M4A through
  a decoder of the operating system's: Media Foundation on Windows, AudioToolbox
  on macOS and iOS, MediaCodec on Android, none of them shipped with
  UltraCanvas; and on Linux GStreamer's gst-libav plugin.
- **The Linux package and the Linux SDK carry that one:** GStreamer and its
  plugins, gst-libav among them (all LGPL-2.1-or-later,
  https://gstreamer.freedesktop.org), as separate shared objects in `lib/` and
  `lib/gstreamer-1.0/`. gst-libav is a binding to FFmpeg, which does the decoding
  and is in the package anyway (its own entry is below: Ubuntu's build is GPL).
  The SDK has an FFmpeg of its own, under the LGPL.
- **FAAD2** — https://github.com/knik0/faad2, **GPL-2.0-or-later**. Linking it
  makes the resulting binary a GPL work: a distributor who enables it must
  ship under the GPL. That is why it is opt-in-by-presence rather than a
  declared dependency.
- **fdk-aac** — https://github.com/mstorsjo/fdk-aac, **Fraunhofer FDK AAC
  license** — a permissive-style license with its own attribution and patent
  clauses, and explicitly *not* granting the AAC patent rights themselves.
  Used only when FAAD2 is absent.
- **Patents:** AAC's core patents have expired, but a distributor shipping an
  AAC decoder should still confirm the position for their jurisdiction and
  product. UltraCanvas has no AAC codec of its own; the Linux package and the
  Linux SDK have FFmpeg's, as above.

---

## MariaDB Connector/C (libmariadb — the MySQL / MariaDB driver)

- **Used by:** UltraDatabase's MySQL / MariaDB driver
  (`UltraCanvas/core/UltraDatabase/UltraDatabaseMysqlDriver.cpp`), and so by
  every program that opens a `mysql` connection (UltraDBAdmin). Optional: a
  build without it has no MySQL driver and says so.
- **Upstream:** https://github.com/mariadb-corporation/mariadb-connector-c
- **Linked, not vendored, and dynamically:** the system package is used
  (`libmariadb-dev`; Homebrew's `mariadb-connector-c`, vcpkg's `libmariadb`,
  MSYS2's `libmariadbclient`). The packages ship `libmariadb.a` beside the
  shared library, so CMake asks for the shared object by name and leaves the
  driver out when only the archive is found. No Connector/C source is carried
  in this repository, and the driver that calls it is not a modification of
  it: it stays MIT.
- **License:** **LGPL-2.1-or-later.** A distributor of a binary that links it
  ships the licence text and this notice, makes the exact Connector/C source
  shipped available (pointing to its upstream release tag does, when it is
  unmodified), keeps the library a separate file the user could replace, and
  does not forbid reverse engineering for debugging such a replacement. What
  that obliges, and what it does not, is set out in
  `Docs/Research/UltraDBAdminDesignProposal.md` §9.1. Chosen over MySQL's own
  client library, which is GPL-2.0 with Oracle's FOSS exception; Connector/C
  speaks to MySQL servers as well.

---

## The other database clients: SQLite, libpq, ODBC, libmongoc

- **Used by:** UltraDatabase's drivers (`UltraCanvas/core/UltraDatabase/`).
- **Linked, not vendored:** the system's packages. Every one but SQLite is
  optional; without it that one driver reports that it is missing.
- **Licenses:** SQLite — public domain (https://www.sqlite.org/copyright.html);
  libpq — PostgreSQL License, Copyright (c) 1996-2026 The PostgreSQL Global
  Development Group; unixODBC — LGPL 2.1 or later (Windows' ODBC is part of the
  system); libmongoc and libbson — Apache License 2.0, Copyright MongoDB, Inc.
- The ODBC driver of the database itself (Microsoft's for SQL Server, or
  FreeTDS) is installed by the user under its own terms.
- **DuckDB** — MIT License, Copyright 2018-2026 Stichting DuckDB Foundation
  (https://github.com/duckdb/duckdb). Neither linked nor distributed:
  UltraDatabase's driver loads the library at run time when the machine has
  one, and `UltraDatabaseDuckdbApi.h` declares the C functions it calls, in
  this project's own words. An application that ships `libduckdb` beside
  itself has to include DuckDB's license text.

---

## GPGME (GnuPG Made Easy — UltraMail's OpenPGP)

- **Used by:** UltraMail's OpenPGP support
  (`Apps/UltraMail/engine/UltraMailOpenPgp.cpp`): checking and making
  signatures, encrypting and decrypting, with the user's own GnuPG keyring.
  Optional: a build without it has no OpenPGP and says so.
- **Upstream:** https://dev.gnupg.org/source/gpgme/
- **Linked, not vendored, and dynamically:** the system package is used
  (`libgpgme-dev`; MSYS2's `gpgme`); on macOS vcpkg builds it
  (`MacOS/deps/vcpkg.json`) and the suite bundles it as a dylib in its shared
  `Frameworks/`, with its two libraries **libassuan** and **libgpg-error**
  (both LGPL-2.1-or-later, the same terms). GPGME runs GnuPG's own programs (`gpg`,
  `gpg-agent`, `pinentry`) as separate processes; none of GnuPG is linked.
  No GPGME source is carried in this repository, and the code that calls it is
  not a modification of it: it stays MIT.
- **License:** **LGPL-2.1-or-later** (GnuPG itself, run as a program, is
  GPL-3.0-or-later). A distributor of a binary that links GPGME ships the
  licence text and this notice, makes the exact GPGME source shipped
  available, keeps the library a separate file the user could replace, and
  does not forbid reverse engineering for debugging such a replacement - as
  for MariaDB Connector/C above.

## FFmpeg (optional — VideoFX's engine; LGPL or GPL depending on the build)

- **Used by:** the VideoFX module (`VideoFX/core/`), for probing, decoding,
  filtering, encoding and muxing, and the UltraRTC module, for the VP8 video of
  a call (libavcodec with libvpx, libswscale).
- **Linked, not vendored:** the system libraries are used (libavformat,
  libavcodec, libavfilter, libavutil, libswscale — `libav*-dev` /
  `brew install ffmpeg` / `mingw-w64-x86_64-ffmpeg`), found by pkg-config.
  No FFmpeg source is carried in this repository and no FFmpeg type appears
  in a VideoFX public header. Without it VideoFX builds from a stub.
- **License:** LGPL-2.1-or-later — https://ffmpeg.org/legal.html. **But** a
  build configured with `--enable-gpl` is GPL-2.0-or-later as a whole, and
  so is a program linking it. The Debian / Ubuntu packages are built that way
  (they include libx264 / libx265), as is Homebrew's, and MSYS2's is built
  with `--enable-gpl --enable-version3`, which makes it GPL-3.0-or-later. The
  Linux package ships Ubuntu's FFmpeg and the Windows package MSYS2's, so
  libVideoFX and UltraVideo in those packages are distributed under the GPL
  (GPL-3.0-or-later on Windows). A distributor who needs
  VideoFX under the LGPL must link an LGPL-only FFmpeg build, which then
  writes H.264 only through a platform encoder (VideoToolbox, Media
  Foundation) or OpenH264.
- **The Linux SDK carries an LGPL-only build:** FFmpeg 4.4.9, unchanged, built by
  `scripts/ffmpeg-lgpl.sh` without `--enable-gpl` and without libpostproc, as
  separate shared libraries in the SDK's `lib/` and `lib/gstreamer-1.0/`. The
  licence text, the source's address and commit, and the build options are in the
  SDK's `licenses/FFmpeg/`; whoever ships the libraries ships that folder with
  them. It links libvpx (BSD), zlib, bzip2 and lzma.
- **Patents:** H.264, H.265 and AAC encoding may need patent licences in
  some jurisdictions; VP8, VP9, AV1, Opus, Vorbis and FLAC are royalty-free.

---

## GutenPrint (optional, GPL — run as a program, never linked)

- **Used by:** `UltraCanvas/core/IODeviceManager/UltraCanvasIODevicePrinterGutenPrint.cpp`,
  the `GutenPrint` print renderer. GutenPrint drives several thousand inkjet
  and dye-sublimation printers far better than their own generic drivers do,
  which is why it is worth reaching for at all.
- **Nothing is linked, and nothing is vendored.** libgutenprint is
  **GPL-2.0-or-later** and UltraCanvas is MIT, so linking it would make every
  distributed binary a GPL work. Instead the renderer runs GutenPrint's own
  two programs as child processes and talks to them over pipes:
  `gutenprint.5.3` (lists supported models, emits a model's PPD) and
  `rastertogutenprint.5.3` (reads a page of CUPS raster, writes the printer's
  command language). Running a program is not linking against it and creates
  no licence obligation on the caller.
- **This is the same treatment QEMU and Wine already get** in this
  repository — spawned, never linked — and it is recorded in
  `master_dependencies.yaml` with no `pkg_config` or `cmake_module` entry for
  exactly that reason.
- **A distributor who wants GutenPrint available must ship or require it
  separately**, under its own licence. UltraCanvas contains no GutenPrint
  code, and a build on a machine without the tools simply does not offer the
  renderer — the platform's native driver is used instead, with no error and
  no missing symbol.
- **Upstream:** http://gutenprint.sourceforge.net/ — GPL-2.0-or-later.

---

## Matter root certificates (connectedhomeip `credentials/`)

- **Used by:** the SmartHome Matter backend's device attestation
  (`SmartHome/protocols/Matter/stack/MatterAttestation.*`), which checks a
  device's maker against the official Matter roots: 72 production and 3
  development product attestation authorities (PAAs), and 5 production and 1
  development certification-declaration signers.
- **Upstream:** https://github.com/project-chip/connectedhomeip,
  `credentials/` (its mirror of the Connectivity Standards Alliance's
  Distributed Compliance Ledger) at commit `750d4e6`. The SmartHome tests
  also carry the SDK's published `Chip-Test-*` credentials
  (`SmartHome/tests/MatterTestCredentials.h`).
- **What is included:** certificates only, as PEM text in
  `SmartHome/protocols/Matter/stack/MatterTrustStoreData.cpp`, generated by
  `scripts/generate_matter_trust_store.py`. No code of the Matter SDK.
- **License:** Apache License 2.0, with the Matter SDK's NOTICE.
- **Full text:** `UltraCanvas/third_party/connectedhomeip_credentials/LICENSE`
  and `NOTICE`.

---

## TweetNaCl (Z-Wave S2's X25519)

- **Used by:** the SmartHome Z-Wave backend's S2 key exchange
  (`SmartHome/protocols/ZWave/security/ZWaveSecurityCrypto.cpp`): its X25519
  is adapted from TweetNaCl's `crypto_scalarmult` (the sixteen-limb field
  arithmetic and the Montgomery ladder), rewritten in C++ and checked
  against RFC 7748.
- **Upstream:** https://tweetnacl.cr.yp.to/ — Daniel J. Bernstein, Bernard van
  Gastel, Wesley Janssen, Tanja Lange, Peter Schwabe and Sjaak Smetsers.
- **License:** public domain; nothing to reproduce. Listed so the source of
  the design is on the record.

---

## Sample music in the Demo application

- **File:** `media/audios/the_mountain-cinematic-489998.mp3` — "The Mountain"
  by Dmitrii Kolesnikov, from Pixabay.
- **License:** Pixabay Content License
  (https://pixabay.com/service/license-summary/). The Demo names the artist on
  the player.

---

## Bootstrap, Popper and Dropzone (the UltraStore portal's pages)

- **Used by:** the UltraStore portal (`Server/UltraStorePortal`), a web server;
  in no UltraCanvas package.
- **Upstream:** https://github.com/twbs/bootstrap (5.3.9, its bundle contains
  Popper, https://github.com/floating-ui/floating-ui),
  https://github.com/dropzone/dropzone (6.3.5).
- **Vendored at:**
  `Server/UltraStorePortal/ultrastore_portal/static/portal/vendor`, unmodified;
  versions in the `README.md` there.
- **License:** MIT License, all three — Copyright (c) 2011-2026 The Bootstrap
  Authors; Copyright (c) 2026 Matias Simon (Dropzone).
- **Full text:** the `LICENSE` in each folder.

---

## Libraries the packages carry

The Linux, Windows and macOS packages contain the libraries the applications
link, taken from Ubuntu, MSYS2 and vcpkg, so each package passes them on under
their own licences. Unlike the entries above no source of them is in this
repository; names, homepages, sources and licences are in
[`Docs/Dependencies.md`](Docs/Dependencies.md#library-links--websites--source-code).
Three groups need more than a copy of the notice:

- **LGPL** (Cairo, Pango, GLib, GTK, libvips, libheif, libde265, librsvg,
  GStreamer, LAME, GPGME, ...) — shipped as separate shared libraries, so a user
  can replace them.
- **AGPL 3: MuPDF** (with jbig2dec), the engine of the PDF plugin —
  https://mupdf.com. A program that links it is distributed under the AGPL as a
  whole, unless a commercial licence was bought from Artifex.
- **GPL, through other libraries:** Ubuntu's libvips links FFTW3 (GPL 2 or
  later), Poppler (GPL 2 or 3) and libimagequant (GPL 3 or later); the libvips
  built for the macOS packages links FFTW3. The Linux core built on Ubuntu 22.04
  links Poppler itself, for password-protected PDF files. FFmpeg has its own entry above.

---

## Maps, weather, share prices and other online data (fetched, not bundled)

Asked for over the network when the user opens the feature; nothing of it is in
the repository or a package. The full list, with who uses what, is in
[`Docs/Dependencies.md`](Docs/Dependencies.md#online-data-sources).

- **OpenStreetMap** (`UltraCanvasMapView`, ChatCube's *Location*) — map data
  under the Open Database License 1.0, credited as "© OpenStreetMap
  contributors" on the map (https://www.openstreetmap.org/copyright). The tile
  server and the Nominatim search have usage policies of their own: no bulk
  download, a named client, at most one search a second.
- **Open-Meteo** (UltraDesktop's weather and air quality) — data under
  CC BY 4.0, air quality from the Copernicus Atmosphere Monitoring Service.
  **The free service is for non-commercial use only**; a commercial product
  needs a paid plan (https://open-meteo.com/en/terms).
- **Yahoo Finance and Finnhub** (UltraDesktop's stocks widget) — Yahoo's
  address is not an official interface and comes without a licence for it;
  Finnhub is asked with the user's own key, under the user's own account.
- **BBC News** (the news widget's preset feed) — headlines and links only, under
  the BBC's terms; the user can enter any other feed.
- **Google Fonts** (FontFinder, directly or through the ULTRA OS font mirror) —
  each font under its own open licence, installed with it.
- **VIES and BZSt** (UltraFIBU's VAT number check), **Thunderbird ISPDB**
  (UltraMail's search for a provider's mail servers) — public services.

---

## Pictures of the Earth on UltraDesktop's Earth card (fetched, not bundled)

The card shows the pictures as the services give them - but for the space around
a round Earth, whose very dark gray is made black, and the map of Asia and
Australia, which is put together from the tiles of a web map - and names the service and
the time under each; the tooltip has the fuller wording. As the desktop's
background (*Live Earth*) a picture has the same line in its corner, and the
fuller wording under *About the picture...* on the wallpaper's menu.

The card keeps the pictures it has shown on the user's computer, for up to a
month, and can save them as a movie: there each picture has a line under it with
its time and the fuller wording, so the source goes wherever the file does.

- **NASA** (sea temperature, rain and snow, the whole Earth, the Americas):
  Global Imagery Browse Services (GIBS), part of NASA's Earth Science Data and
  Information System (ESDIS). Open data, with the request to name the source.
- **EUMETSAT** (Europe and Africa, also as a globe, Europe, India and the Middle East): Geo Colour
  picture of the Meteosat satellite at 0 degrees and Natural Colour Enhanced
  picture of the one over the Indian Ocean, from EUMETView, which draws the
  coastlines on two of them (Natural Earth, public domain). "Core" data under EUMETSAT's Data Policy
  (articles 4 to 6,
  https://www-cdn.eumetsat.int/files/2026-01/45173%20-%20Data_Policy.pdf):
  Creative Commons Attribution 4.0, with the attribution "EUMETSAT Meteosat
  product" and the year.
- **Japan Meteorological Agency** (Asia and Australia): True Color Reproduction
  picture of the Himawari satellite: as a globe from the Meteorological Satellite
  Center of JMA website, https://www.data.jma.go.jp/mscweb/data/himawari/, whose
  terms of use (https://www.data.jma.go.jp/mscweb/en/general/note.html) are
  compatible with Creative Commons Attribution 4.0 and allow commercial use; as a
  map from the Japan Meteorological Agency website,
  https://www.jma.go.jp/bosai/map.html#contents=himawari, whose terms of use
  (https://www.jma.go.jp/jma/en/copyright.html) are Japan's Public Data License
  1.0, compatible with it too. That one asks to say when a picture was edited:
  the tooltip does ("put together from its map tiles"). For these pictures
  JMA asks for the following to be given, and at least for the names JMA,
  NOAA/NESDIS and CSU/CIRA, which the card shows:
  - *The pictures:* True Color Reproduction (TCR) technology enables the display
    of earth images taken from space in a way that is familiar to the human eye.
    The imagery consists of data from three visible bands (Band 1, 2 and 3), one
    near-infrared band (Band 4) and one infrared band (Band 13). To reproduce
    colors as seen by the human eye, RGB signals observed by AHI are converted
    into CIE XYZ values and reconverted into RGB signals for output devices
    compliant with sRGB (an international standard for RGB color space) (Murata
    et al., 2018). In this process, as an alternative to the bi-spectral hybrid
    green method outlined by Miller et al. (2016), the green band is optimally
    adjusted using Band 2, 3 and 4. To make the imagery more vivid, atmospheric
    correction (Rayleigh correction, Miller et al., 2016) is also applied to AHI
    Bands 1-4. Software for this purpose was provided by the Cooperative
    Institute for Research in the Atmosphere (CIRA) established by NOAA/NESDIS
    and Colorado State University in United States of America.
  - *Acknowledgement:* The imagery was developed on the basis of collaboration
    between the JMA Meteorological Satellite Center and the NOAA/NESDIS/STAR
    GOES-R Algorithm Working Group imagery team. We would like to acknowledge
    them for the collaboration and their permission to use the software.
  - *Reference:* Murata, H., K. Saitoh, Y. Sumida, 2018: True color imagery
    rendering for Himawari-8 with a color reproduction approach based on the CIE
    XYZ color system. J. Meteor. Soc. Japan. doi: 10.2151/jmsj.2018-049.
    Miller, S., T. Schmit, C. Seaman, D. Lindsey, M. Gunshor, R. Kohrs, Y.
    Sumida, and D. Hillger, 2016: A Sight for Sore Eyes - The Return of True
    Color to Geostationary Satellites. Bull. Amer. Meteor. Soc. doi:
    10.1175/BAMS-D-15-00154.1

---

## Yearly CO2 levels since 1880 (data of UltraDesktop's CO2 card)

- **Used by:** UltraDesktop (`Co2History` in
  `Apps/UltraDesktop/ui/UltraDesktopWidgetFeeds.cpp`), 146 numbers.
- **1880 to 1958:** M. Meinshausen et al., *Historical greenhouse gas
  concentrations for climate modelling (CMIP6)*, Geosci. Model Dev. 10,
  2057-2116, 2017, https://doi.org/10.5194/gmd-10-2057-2017 - the worldwide
  yearly means, rounded to 0.1 ppm, as RCMIP 5.1.0 gives them.
- **1959 to 2025:** X. Lan, P. Tans and K. W. Thoning, *Trends in
  globally-averaged CO2 determined from NOAA Global Monitoring Laboratory
  measurements*, https://doi.org/10.15138/9N0H-ZH07, and *Trends in Atmospheric
  Carbon Dioxide* (Mauna Loa, 1959 to 1978; to April 1974 C. D. Keeling, Scripps
  Institution of Oceanography).
- **License:** the article Creative Commons Attribution 3.0; NOAA's data are
  made freely available to the public, with the request to name the source. The
  card names both.

---

## The world map of the Ultra AI Pool's page (Natural Earth, world-atlas)

- **Used by:** the Ultra AI Pool server (`Server/UltraAIPool/ultraai_pool/web/world.svg`),
  the land its map of offers and users draws. `tools/make_world.py` made it
  once; nothing is fetched when the server runs.
- **Upstream:** Natural Earth, 1:110m land, https://www.naturalearthdata.com/,
  as packaged by world-atlas 2.0.2, https://github.com/topojson/world-atlas -
  Copyright 2013-2019 Michael Bostock.
- **License:** Natural Earth's data is in the public domain; world-atlas is
  under the ISC license. No file of world-atlas is redistributed, only the
  outline computed from its data. Listed so the source is on the record.

---

## External services UltraAI talks to (no code bundled)

These are separate programs or hosted APIs that UltraAI adapters
*communicate with over HTTP*. No source, binary or model weight from any of
them is vendored, fetched, linked or redistributed by this repository, so
none of them imposes license obligations on UltraCanvas. They are listed
here so the boundary is on the record.

- **ComfyUI** (`ULTRAAI_ADAPTER_COMFYUI`) — https://github.com/comfyanonymous/ComfyUI,
  GPL-3.0. A program the user installs and runs; the adapter is an ordinary
  HTTP/WebSocket client of its API. The adapter's built-in workflow
  templates deliberately use core nodes only: custom nodes under
  `custom_nodes/` are GPL-3.0 derivative works and are never shipped here.
  Model checkpoints carry their own licenses and are likewise never shipped.
- **MiniMax / Hailuo API** (`ULTRAAI_ADAPTER_MINIMAX`) — https://platform.minimax.io,
  a hosted service used under the user's own account and terms.
- **ElevenLabs API** (`ULTRAAI_ADAPTER_ELEVENLABS`) — https://elevenlabs.io,
  a hosted service used under the user's own account and terms, or under
  the operator's account when a hosted relay fronts it. No ElevenLabs code
  or SDK is linked; the adapter speaks the HTTP API only.
- **Alibaba Cloud Model Studio (DashScope) API** (`ULTRAAI_ADAPTER_QWENCLOUD`) —
  https://www.alibabacloud.com/product/modelstudio, a hosted service used
  under the user's own account and terms. No DashScope code or SDK is linked;
  the adapter speaks the HTTP API only.
- **Ollama, vLLM, llama.cpp server, LM Studio** (`ULTRAAI_ADAPTER_QWEN`) —
  local OpenAI-compatible servers the user installs and runs. The adapter
  speaks the HTTP API only.
