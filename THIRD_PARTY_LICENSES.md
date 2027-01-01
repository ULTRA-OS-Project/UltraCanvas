# Third-Party Licenses

UltraCanvas itself is distributed under the MIT License (see `LICENSE`).
It additionally bundles the third-party components listed below. Each retains
its own license; the full license texts are alongside the respective files, and
those of the LGPL, the GPL 3 and the AGPL 3 at the end of this one (*Licence
texts*).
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
prebuilt `llama-server` release archive (build b11669, pinned by SHA-256 in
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
  clients' windows, `ext-workspace-v1` reads and switches the virtual
  desktops. Only in a build with `ULTRACANVAS_WAYLAND=ON`.
- **Upstream:** https://gitlab.freedesktop.org/wlroots/wlr-protocols (the
  two wlr files), https://gitlab.freedesktop.org/wayland/wayland-protocols
  (ext-workspace, from its 1.39).
- **What is included:** the three protocol XML files under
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
  Bozhinov (foreign toplevel management), Copyright © 2019 Christopher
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
- **In the packages:** the Linux packages carry `libmariadb.so.3` and the
  Windows packages `libmariadb.dll` (MSYS2's build, unmodified; its source is
  the release tag of its version below, its recipe MSYS2's
  `mingw-w64-libmariadbclient`), each with the library's own sign-in plug-ins:
  `lib/mariadb/plugin` and `parsec.dll`. The macOS packages carry
  `libmariadb.3.dylib`, built from the release tag of the version with the
  recipe and the build patches in `MacOS/deps/ports/libmariadb`, which put the
  plug-ins inside the library; they are under the same licence but for the
  Ed25519 arithmetic (ref10), which is in the public domain.
- **Upstream:** https://github.com/mariadb-corporation/mariadb-connector-c
- **Linked, not vendored, and dynamically:** the system package is used
  (`libmariadb-dev`; Homebrew's `mariadb-connector-c`, vcpkg's `libmariadb`,
  MSYS2's `libmariadbclient`). The packages ship `libmariadb.a` beside the
  shared library, so CMake asks for the shared object by name and leaves the
  driver out when only the archive is found. No Connector/C source is carried
  in this repository, and the driver that calls it is not a modification of
  it: it stays MIT.
- **License:** **LGPL-2.1-or-later.** A distributor of a binary that links it
  ships the licence text (*Licence texts* below) and this notice, makes the exact Connector/C source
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
  optional; without it that one driver reports that it is missing. The Linux,
  Windows and macOS packages carry SQLite, libpq and libmongoc with libbson;
  the macOS ones also **utf8proc**, which libmongoc uses there.
- **Licenses:** SQLite — public domain (https://www.sqlite.org/copyright.html);
  libpq — PostgreSQL License, Copyright (c) 1996-2026 The PostgreSQL Global
  Development Group; unixODBC — LGPL 2.1 or later (Windows' ODBC is part of the
  system); libmongoc and libbson — Apache License 2.0, Copyright MongoDB, Inc.;
  utf8proc — MIT, Copyright (c) 2014-2021 Steven G. Johnson, Jiahao Chen, Tony
  Kelman, Jonas Fonseca and other contributors, and (c) 2009, 2013 Public
  Software Group e. V., with data of the Unicode Character Database, Copyright
  (c) 1991-2007 Unicode, Inc. (https://github.com/JuliaStrings/utf8proc).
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
  can replace them. Most are under version 2 or 2.1 "or later", libheif and
  libde265 under version 3; both texts are under *Licence texts* below.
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
- **Ollama, vLLM, llama.cpp server, LM Studio** (`ULTRAAI_ADAPTER_QWEN`) —
  local OpenAI-compatible servers the user installs and runs. The adapter
  speaks the HTTP API only.

---

## Licence texts

The licences that ask for a copy of their text with every copy of the software,
word for word as the Free Software Foundation publishes them. Which library is
under which is said above and in
[`Docs/Dependencies.md`](Docs/Dependencies.md#library-links--websites--source-code).
A licence of "version 2 or any later version" is served by the later version
here. Version 3 of the LGPL is the GPL 3 with the additions it lists, so the two
belong together.

### GNU Lesser General Public License, version 2.1

```text
                  GNU LESSER GENERAL PUBLIC LICENSE
                       Version 2.1, February 1999

 Copyright (C) 1991, 1999 Free Software Foundation, Inc.
 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 Everyone is permitted to copy and distribute verbatim copies
 of this license document, but changing it is not allowed.

[This is the first released version of the Lesser GPL.  It also counts
 as the successor of the GNU Library Public License, version 2, hence
 the version number 2.1.]

                            Preamble

  The licenses for most software are designed to take away your
freedom to share and change it.  By contrast, the GNU General Public
Licenses are intended to guarantee your freedom to share and change
free software--to make sure the software is free for all its users.

  This license, the Lesser General Public License, applies to some
specially designated software packages--typically libraries--of the
Free Software Foundation and other authors who decide to use it.  You
can use it too, but we suggest you first think carefully about whether
this license or the ordinary General Public License is the better
strategy to use in any particular case, based on the explanations below.

  When we speak of free software, we are referring to freedom of use,
not price.  Our General Public Licenses are designed to make sure that
you have the freedom to distribute copies of free software (and charge
for this service if you wish); that you receive source code or can get
it if you want it; that you can change the software and use pieces of
it in new free programs; and that you are informed that you can do
these things.

  To protect your rights, we need to make restrictions that forbid
distributors to deny you these rights or to ask you to surrender these
rights.  These restrictions translate to certain responsibilities for
you if you distribute copies of the library or if you modify it.

  For example, if you distribute copies of the library, whether gratis
or for a fee, you must give the recipients all the rights that we gave
you.  You must make sure that they, too, receive or can get the source
code.  If you link other code with the library, you must provide
complete object files to the recipients, so that they can relink them
with the library after making changes to the library and recompiling
it.  And you must show them these terms so they know their rights.

  We protect your rights with a two-step method: (1) we copyright the
library, and (2) we offer you this license, which gives you legal
permission to copy, distribute and/or modify the library.

  To protect each distributor, we want to make it very clear that
there is no warranty for the free library.  Also, if the library is
modified by someone else and passed on, the recipients should know
that what they have is not the original version, so that the original
author's reputation will not be affected by problems that might be
introduced by others.

  Finally, software patents pose a constant threat to the existence of
any free program.  We wish to make sure that a company cannot
effectively restrict the users of a free program by obtaining a
restrictive license from a patent holder.  Therefore, we insist that
any patent license obtained for a version of the library must be
consistent with the full freedom of use specified in this license.

  Most GNU software, including some libraries, is covered by the
ordinary GNU General Public License.  This license, the GNU Lesser
General Public License, applies to certain designated libraries, and
is quite different from the ordinary General Public License.  We use
this license for certain libraries in order to permit linking those
libraries into non-free programs.

  When a program is linked with a library, whether statically or using
a shared library, the combination of the two is legally speaking a
combined work, a derivative of the original library.  The ordinary
General Public License therefore permits such linking only if the
entire combination fits its criteria of freedom.  The Lesser General
Public License permits more lax criteria for linking other code with
the library.

  We call this license the "Lesser" General Public License because it
does Less to protect the user's freedom than the ordinary General
Public License.  It also provides other free software developers Less
of an advantage over competing non-free programs.  These disadvantages
are the reason we use the ordinary General Public License for many
libraries.  However, the Lesser license provides advantages in certain
special circumstances.

  For example, on rare occasions, there may be a special need to
encourage the widest possible use of a certain library, so that it becomes
a de-facto standard.  To achieve this, non-free programs must be
allowed to use the library.  A more frequent case is that a free
library does the same job as widely used non-free libraries.  In this
case, there is little to gain by limiting the free library to free
software only, so we use the Lesser General Public License.

  In other cases, permission to use a particular library in non-free
programs enables a greater number of people to use a large body of
free software.  For example, permission to use the GNU C Library in
non-free programs enables many more people to use the whole GNU
operating system, as well as its variant, the GNU/Linux operating
system.

  Although the Lesser General Public License is Less protective of the
users' freedom, it does ensure that the user of a program that is
linked with the Library has the freedom and the wherewithal to run
that program using a modified version of the Library.

  The precise terms and conditions for copying, distribution and
modification follow.  Pay close attention to the difference between a
"work based on the library" and a "work that uses the library".  The
former contains code derived from the library, whereas the latter must
be combined with the library in order to run.

                  GNU LESSER GENERAL PUBLIC LICENSE
   TERMS AND CONDITIONS FOR COPYING, DISTRIBUTION AND MODIFICATION

  0. This License Agreement applies to any software library or other
program which contains a notice placed by the copyright holder or
other authorized party saying it may be distributed under the terms of
this Lesser General Public License (also called "this License").
Each licensee is addressed as "you".

  A "library" means a collection of software functions and/or data
prepared so as to be conveniently linked with application programs
(which use some of those functions and data) to form executables.

  The "Library", below, refers to any such software library or work
which has been distributed under these terms.  A "work based on the
Library" means either the Library or any derivative work under
copyright law: that is to say, a work containing the Library or a
portion of it, either verbatim or with modifications and/or translated
straightforwardly into another language.  (Hereinafter, translation is
included without limitation in the term "modification".)

  "Source code" for a work means the preferred form of the work for
making modifications to it.  For a library, complete source code means
all the source code for all modules it contains, plus any associated
interface definition files, plus the scripts used to control compilation
and installation of the library.

  Activities other than copying, distribution and modification are not
covered by this License; they are outside its scope.  The act of
running a program using the Library is not restricted, and output from
such a program is covered only if its contents constitute a work based
on the Library (independent of the use of the Library in a tool for
writing it).  Whether that is true depends on what the Library does
and what the program that uses the Library does.

  1. You may copy and distribute verbatim copies of the Library's
complete source code as you receive it, in any medium, provided that
you conspicuously and appropriately publish on each copy an
appropriate copyright notice and disclaimer of warranty; keep intact
all the notices that refer to this License and to the absence of any
warranty; and distribute a copy of this License along with the
Library.

  You may charge a fee for the physical act of transferring a copy,
and you may at your option offer warranty protection in exchange for a
fee.

  2. You may modify your copy or copies of the Library or any portion
of it, thus forming a work based on the Library, and copy and
distribute such modifications or work under the terms of Section 1
above, provided that you also meet all of these conditions:

    a) The modified work must itself be a software library.

    b) You must cause the files modified to carry prominent notices
    stating that you changed the files and the date of any change.

    c) You must cause the whole of the work to be licensed at no
    charge to all third parties under the terms of this License.

    d) If a facility in the modified Library refers to a function or a
    table of data to be supplied by an application program that uses
    the facility, other than as an argument passed when the facility
    is invoked, then you must make a good faith effort to ensure that,
    in the event an application does not supply such function or
    table, the facility still operates, and performs whatever part of
    its purpose remains meaningful.

    (For example, a function in a library to compute square roots has
    a purpose that is entirely well-defined independent of the
    application.  Therefore, Subsection 2d requires that any
    application-supplied function or table used by this function must
    be optional: if the application does not supply it, the square
    root function must still compute square roots.)

These requirements apply to the modified work as a whole.  If
identifiable sections of that work are not derived from the Library,
and can be reasonably considered independent and separate works in
themselves, then this License, and its terms, do not apply to those
sections when you distribute them as separate works.  But when you
distribute the same sections as part of a whole which is a work based
on the Library, the distribution of the whole must be on the terms of
this License, whose permissions for other licensees extend to the
entire whole, and thus to each and every part regardless of who wrote
it.

Thus, it is not the intent of this section to claim rights or contest
your rights to work written entirely by you; rather, the intent is to
exercise the right to control the distribution of derivative or
collective works based on the Library.

In addition, mere aggregation of another work not based on the Library
with the Library (or with a work based on the Library) on a volume of
a storage or distribution medium does not bring the other work under
the scope of this License.

  3. You may opt to apply the terms of the ordinary GNU General Public
License instead of this License to a given copy of the Library.  To do
this, you must alter all the notices that refer to this License, so
that they refer to the ordinary GNU General Public License, version 2,
instead of to this License.  (If a newer version than version 2 of the
ordinary GNU General Public License has appeared, then you can specify
that version instead if you wish.)  Do not make any other change in
these notices.

  Once this change is made in a given copy, it is irreversible for
that copy, so the ordinary GNU General Public License applies to all
subsequent copies and derivative works made from that copy.

  This option is useful when you wish to copy part of the code of
the Library into a program that is not a library.

  4. You may copy and distribute the Library (or a portion or
derivative of it, under Section 2) in object code or executable form
under the terms of Sections 1 and 2 above provided that you accompany
it with the complete corresponding machine-readable source code, which
must be distributed under the terms of Sections 1 and 2 above on a
medium customarily used for software interchange.

  If distribution of object code is made by offering access to copy
from a designated place, then offering equivalent access to copy the
source code from the same place satisfies the requirement to
distribute the source code, even though third parties are not
compelled to copy the source along with the object code.

  5. A program that contains no derivative of any portion of the
Library, but is designed to work with the Library by being compiled or
linked with it, is called a "work that uses the Library".  Such a
work, in isolation, is not a derivative work of the Library, and
therefore falls outside the scope of this License.

  However, linking a "work that uses the Library" with the Library
creates an executable that is a derivative of the Library (because it
contains portions of the Library), rather than a "work that uses the
library".  The executable is therefore covered by this License.
Section 6 states terms for distribution of such executables.

  When a "work that uses the Library" uses material from a header file
that is part of the Library, the object code for the work may be a
derivative work of the Library even though the source code is not.
Whether this is true is especially significant if the work can be
linked without the Library, or if the work is itself a library.  The
threshold for this to be true is not precisely defined by law.

  If such an object file uses only numerical parameters, data
structure layouts and accessors, and small macros and small inline
functions (ten lines or less in length), then the use of the object
file is unrestricted, regardless of whether it is legally a derivative
work.  (Executables containing this object code plus portions of the
Library will still fall under Section 6.)

  Otherwise, if the work is a derivative of the Library, you may
distribute the object code for the work under the terms of Section 6.
Any executables containing that work also fall under Section 6,
whether or not they are linked directly with the Library itself.

  6. As an exception to the Sections above, you may also combine or
link a "work that uses the Library" with the Library to produce a
work containing portions of the Library, and distribute that work
under terms of your choice, provided that the terms permit
modification of the work for the customer's own use and reverse
engineering for debugging such modifications.

  You must give prominent notice with each copy of the work that the
Library is used in it and that the Library and its use are covered by
this License.  You must supply a copy of this License.  If the work
during execution displays copyright notices, you must include the
copyright notice for the Library among them, as well as a reference
directing the user to the copy of this License.  Also, you must do one
of these things:

    a) Accompany the work with the complete corresponding
    machine-readable source code for the Library including whatever
    changes were used in the work (which must be distributed under
    Sections 1 and 2 above); and, if the work is an executable linked
    with the Library, with the complete machine-readable "work that
    uses the Library", as object code and/or source code, so that the
    user can modify the Library and then relink to produce a modified
    executable containing the modified Library.  (It is understood
    that the user who changes the contents of definitions files in the
    Library will not necessarily be able to recompile the application
    to use the modified definitions.)

    b) Use a suitable shared library mechanism for linking with the
    Library.  A suitable mechanism is one that (1) uses at run time a
    copy of the library already present on the user's computer system,
    rather than copying library functions into the executable, and (2)
    will operate properly with a modified version of the library, if
    the user installs one, as long as the modified version is
    interface-compatible with the version that the work was made with.

    c) Accompany the work with a written offer, valid for at
    least three years, to give the same user the materials
    specified in Subsection 6a, above, for a charge no more
    than the cost of performing this distribution.

    d) If distribution of the work is made by offering access to copy
    from a designated place, offer equivalent access to copy the above
    specified materials from the same place.

    e) Verify that the user has already received a copy of these
    materials or that you have already sent this user a copy.

  For an executable, the required form of the "work that uses the
Library" must include any data and utility programs needed for
reproducing the executable from it.  However, as a special exception,
the materials to be distributed need not include anything that is
normally distributed (in either source or binary form) with the major
components (compiler, kernel, and so on) of the operating system on
which the executable runs, unless that component itself accompanies
the executable.

  It may happen that this requirement contradicts the license
restrictions of other proprietary libraries that do not normally
accompany the operating system.  Such a contradiction means you cannot
use both them and the Library together in an executable that you
distribute.

  7. You may place library facilities that are a work based on the
Library side-by-side in a single library together with other library
facilities not covered by this License, and distribute such a combined
library, provided that the separate distribution of the work based on
the Library and of the other library facilities is otherwise
permitted, and provided that you do these two things:

    a) Accompany the combined library with a copy of the same work
    based on the Library, uncombined with any other library
    facilities.  This must be distributed under the terms of the
    Sections above.

    b) Give prominent notice with the combined library of the fact
    that part of it is a work based on the Library, and explaining
    where to find the accompanying uncombined form of the same work.

  8. You may not copy, modify, sublicense, link with, or distribute
the Library except as expressly provided under this License.  Any
attempt otherwise to copy, modify, sublicense, link with, or
distribute the Library is void, and will automatically terminate your
rights under this License.  However, parties who have received copies,
or rights, from you under this License will not have their licenses
terminated so long as such parties remain in full compliance.

  9. You are not required to accept this License, since you have not
signed it.  However, nothing else grants you permission to modify or
distribute the Library or its derivative works.  These actions are
prohibited by law if you do not accept this License.  Therefore, by
modifying or distributing the Library (or any work based on the
Library), you indicate your acceptance of this License to do so, and
all its terms and conditions for copying, distributing or modifying
the Library or works based on it.

  10. Each time you redistribute the Library (or any work based on the
Library), the recipient automatically receives a license from the
original licensor to copy, distribute, link with or modify the Library
subject to these terms and conditions.  You may not impose any further
restrictions on the recipients' exercise of the rights granted herein.
You are not responsible for enforcing compliance by third parties with
this License.

  11. If, as a consequence of a court judgment or allegation of patent
infringement or for any other reason (not limited to patent issues),
conditions are imposed on you (whether by court order, agreement or
otherwise) that contradict the conditions of this License, they do not
excuse you from the conditions of this License.  If you cannot
distribute so as to satisfy simultaneously your obligations under this
License and any other pertinent obligations, then as a consequence you
may not distribute the Library at all.  For example, if a patent
license would not permit royalty-free redistribution of the Library by
all those who receive copies directly or indirectly through you, then
the only way you could satisfy both it and this License would be to
refrain entirely from distribution of the Library.

If any portion of this section is held invalid or unenforceable under any
particular circumstance, the balance of the section is intended to apply,
and the section as a whole is intended to apply in other circumstances.

It is not the purpose of this section to induce you to infringe any
patents or other property right claims or to contest validity of any
such claims; this section has the sole purpose of protecting the
integrity of the free software distribution system which is
implemented by public license practices.  Many people have made
generous contributions to the wide range of software distributed
through that system in reliance on consistent application of that
system; it is up to the author/donor to decide if he or she is willing
to distribute software through any other system and a licensee cannot
impose that choice.

This section is intended to make thoroughly clear what is believed to
be a consequence of the rest of this License.

  12. If the distribution and/or use of the Library is restricted in
certain countries either by patents or by copyrighted interfaces, the
original copyright holder who places the Library under this License may add
an explicit geographical distribution limitation excluding those countries,
so that distribution is permitted only in or among countries not thus
excluded.  In such case, this License incorporates the limitation as if
written in the body of this License.

  13. The Free Software Foundation may publish revised and/or new
versions of the Lesser General Public License from time to time.
Such new versions will be similar in spirit to the present version,
but may differ in detail to address new problems or concerns.

Each version is given a distinguishing version number.  If the Library
specifies a version number of this License which applies to it and
"any later version", you have the option of following the terms and
conditions either of that version or of any later version published by
the Free Software Foundation.  If the Library does not specify a
license version number, you may choose any version ever published by
the Free Software Foundation.

  14. If you wish to incorporate parts of the Library into other free
programs whose distribution conditions are incompatible with these,
write to the author to ask for permission.  For software which is
copyrighted by the Free Software Foundation, write to the Free
Software Foundation; we sometimes make exceptions for this.  Our
decision will be guided by the two goals of preserving the free status
of all derivatives of our free software and of promoting the sharing
and reuse of software generally.

                            NO WARRANTY

  15. BECAUSE THE LIBRARY IS LICENSED FREE OF CHARGE, THERE IS NO
WARRANTY FOR THE LIBRARY, TO THE EXTENT PERMITTED BY APPLICABLE LAW.
EXCEPT WHEN OTHERWISE STATED IN WRITING THE COPYRIGHT HOLDERS AND/OR
OTHER PARTIES PROVIDE THE LIBRARY "AS IS" WITHOUT WARRANTY OF ANY
KIND, EITHER EXPRESSED OR IMPLIED, INCLUDING, BUT NOT LIMITED TO, THE
IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
PURPOSE.  THE ENTIRE RISK AS TO THE QUALITY AND PERFORMANCE OF THE
LIBRARY IS WITH YOU.  SHOULD THE LIBRARY PROVE DEFECTIVE, YOU ASSUME
THE COST OF ALL NECESSARY SERVICING, REPAIR OR CORRECTION.

  16. IN NO EVENT UNLESS REQUIRED BY APPLICABLE LAW OR AGREED TO IN
WRITING WILL ANY COPYRIGHT HOLDER, OR ANY OTHER PARTY WHO MAY MODIFY
AND/OR REDISTRIBUTE THE LIBRARY AS PERMITTED ABOVE, BE LIABLE TO YOU
FOR DAMAGES, INCLUDING ANY GENERAL, SPECIAL, INCIDENTAL OR
CONSEQUENTIAL DAMAGES ARISING OUT OF THE USE OR INABILITY TO USE THE
LIBRARY (INCLUDING BUT NOT LIMITED TO LOSS OF DATA OR DATA BEING
RENDERED INACCURATE OR LOSSES SUSTAINED BY YOU OR THIRD PARTIES OR A
FAILURE OF THE LIBRARY TO OPERATE WITH ANY OTHER SOFTWARE), EVEN IF
SUCH HOLDER OR OTHER PARTY HAS BEEN ADVISED OF THE POSSIBILITY OF SUCH
DAMAGES.

                     END OF TERMS AND CONDITIONS

           How to Apply These Terms to Your New Libraries

  If you develop a new library, and you want it to be of the greatest
possible use to the public, we recommend making it free software that
everyone can redistribute and change.  You can do so by permitting
redistribution under these terms (or, alternatively, under the terms of the
ordinary General Public License).

  To apply these terms, attach the following notices to the library.  It is
safest to attach them to the start of each source file to most effectively
convey the exclusion of warranty; and each file should have at least the
"copyright" line and a pointer to where the full notice is found.

    <one line to give the library's name and a brief idea of what it does.>
    Copyright (C) <year>  <name of author>

    This library is free software; you can redistribute it and/or
    modify it under the terms of the GNU Lesser General Public
    License as published by the Free Software Foundation; either
    version 2.1 of the License, or (at your option) any later version.

    This library is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
    Lesser General Public License for more details.

    You should have received a copy of the GNU Lesser General Public
    License along with this library; if not, write to the Free Software
    Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA

Also add information on how to contact you by electronic and paper mail.

You should also get your employer (if you work as a programmer) or your
school, if any, to sign a "copyright disclaimer" for the library, if
necessary.  Here is a sample; alter the names:

  Yoyodyne, Inc., hereby disclaims all copyright interest in the
  library `Frob' (a library for tweaking knobs) written by James Random Hacker.

  <signature of Ty Coon>, 1 April 1990
  Ty Coon, President of Vice

That's all there is to it!
```

### GNU Lesser General Public License, version 3

```text
                   GNU LESSER GENERAL PUBLIC LICENSE
                       Version 3, 29 June 2007

 Copyright (C) 2007 Free Software Foundation, Inc. <https://fsf.org/>
 Everyone is permitted to copy and distribute verbatim copies
 of this license document, but changing it is not allowed.


  This version of the GNU Lesser General Public License incorporates
the terms and conditions of version 3 of the GNU General Public
License, supplemented by the additional permissions listed below.

  0. Additional Definitions.

  As used herein, "this License" refers to version 3 of the GNU Lesser
General Public License, and the "GNU GPL" refers to version 3 of the GNU
General Public License.

  "The Library" refers to a covered work governed by this License,
other than an Application or a Combined Work as defined below.

  An "Application" is any work that makes use of an interface provided
by the Library, but which is not otherwise based on the Library.
Defining a subclass of a class defined by the Library is deemed a mode
of using an interface provided by the Library.

  A "Combined Work" is a work produced by combining or linking an
Application with the Library.  The particular version of the Library
with which the Combined Work was made is also called the "Linked
Version".

  The "Minimal Corresponding Source" for a Combined Work means the
Corresponding Source for the Combined Work, excluding any source code
for portions of the Combined Work that, considered in isolation, are
based on the Application, and not on the Linked Version.

  The "Corresponding Application Code" for a Combined Work means the
object code and/or source code for the Application, including any data
and utility programs needed for reproducing the Combined Work from the
Application, but excluding the System Libraries of the Combined Work.

  1. Exception to Section 3 of the GNU GPL.

  You may convey a covered work under sections 3 and 4 of this License
without being bound by section 3 of the GNU GPL.

  2. Conveying Modified Versions.

  If you modify a copy of the Library, and, in your modifications, a
facility refers to a function or data to be supplied by an Application
that uses the facility (other than as an argument passed when the
facility is invoked), then you may convey a copy of the modified
version:

   a) under this License, provided that you make a good faith effort to
   ensure that, in the event an Application does not supply the
   function or data, the facility still operates, and performs
   whatever part of its purpose remains meaningful, or

   b) under the GNU GPL, with none of the additional permissions of
   this License applicable to that copy.

  3. Object Code Incorporating Material from Library Header Files.

  The object code form of an Application may incorporate material from
a header file that is part of the Library.  You may convey such object
code under terms of your choice, provided that, if the incorporated
material is not limited to numerical parameters, data structure
layouts and accessors, or small macros, inline functions and templates
(ten or fewer lines in length), you do both of the following:

   a) Give prominent notice with each copy of the object code that the
   Library is used in it and that the Library and its use are
   covered by this License.

   b) Accompany the object code with a copy of the GNU GPL and this license
   document.

  4. Combined Works.

  You may convey a Combined Work under terms of your choice that,
taken together, effectively do not restrict modification of the
portions of the Library contained in the Combined Work and reverse
engineering for debugging such modifications, if you also do each of
the following:

   a) Give prominent notice with each copy of the Combined Work that
   the Library is used in it and that the Library and its use are
   covered by this License.

   b) Accompany the Combined Work with a copy of the GNU GPL and this license
   document.

   c) For a Combined Work that displays copyright notices during
   execution, include the copyright notice for the Library among
   these notices, as well as a reference directing the user to the
   copies of the GNU GPL and this license document.

   d) Do one of the following:

       0) Convey the Minimal Corresponding Source under the terms of this
       License, and the Corresponding Application Code in a form
       suitable for, and under terms that permit, the user to
       recombine or relink the Application with a modified version of
       the Linked Version to produce a modified Combined Work, in the
       manner specified by section 6 of the GNU GPL for conveying
       Corresponding Source.

       1) Use a suitable shared library mechanism for linking with the
       Library.  A suitable mechanism is one that (a) uses at run time
       a copy of the Library already present on the user's computer
       system, and (b) will operate properly with a modified version
       of the Library that is interface-compatible with the Linked
       Version.

   e) Provide Installation Information, but only if you would otherwise
   be required to provide such information under section 6 of the
   GNU GPL, and only to the extent that such information is
   necessary to install and execute a modified version of the
   Combined Work produced by recombining or relinking the
   Application with a modified version of the Linked Version. (If
   you use option 4d0, the Installation Information must accompany
   the Minimal Corresponding Source and Corresponding Application
   Code. If you use option 4d1, you must provide the Installation
   Information in the manner specified by section 6 of the GNU GPL
   for conveying Corresponding Source.)

  5. Combined Libraries.

  You may place library facilities that are a work based on the
Library side by side in a single library together with other library
facilities that are not Applications and are not covered by this
License, and convey such a combined library under terms of your
choice, if you do both of the following:

   a) Accompany the combined library with a copy of the same work based
   on the Library, uncombined with any other library facilities,
   conveyed under the terms of this License.

   b) Give prominent notice with the combined library that part of it
   is a work based on the Library, and explaining where to find the
   accompanying uncombined form of the same work.

  6. Revised Versions of the GNU Lesser General Public License.

  The Free Software Foundation may publish revised and/or new versions
of the GNU Lesser General Public License from time to time. Such new
versions will be similar in spirit to the present version, but may
differ in detail to address new problems or concerns.

  Each version is given a distinguishing version number. If the
Library as you received it specifies that a certain numbered version
of the GNU Lesser General Public License "or any later version"
applies to it, you have the option of following the terms and
conditions either of that published version or of any later version
published by the Free Software Foundation. If the Library as you
received it does not specify a version number of the GNU Lesser
General Public License, you may choose any version of the GNU Lesser
General Public License ever published by the Free Software Foundation.

  If the Library as you received it specifies that a proxy can decide
whether future versions of the GNU Lesser General Public License shall
apply, that proxy's public statement of acceptance of any version is
permanent authorization for you to choose that version for the
Library.
```

### GNU General Public License, version 3

```text
                    GNU GENERAL PUBLIC LICENSE
                       Version 3, 29 June 2007

 Copyright (C) 2007 Free Software Foundation, Inc. <https://fsf.org/>
 Everyone is permitted to copy and distribute verbatim copies
 of this license document, but changing it is not allowed.

                            Preamble

  The GNU General Public License is a free, copyleft license for
software and other kinds of works.

  The licenses for most software and other practical works are designed
to take away your freedom to share and change the works.  By contrast,
the GNU General Public License is intended to guarantee your freedom to
share and change all versions of a program--to make sure it remains free
software for all its users.  We, the Free Software Foundation, use the
GNU General Public License for most of our software; it applies also to
any other work released this way by its authors.  You can apply it to
your programs, too.

  When we speak of free software, we are referring to freedom, not
price.  Our General Public Licenses are designed to make sure that you
have the freedom to distribute copies of free software (and charge for
them if you wish), that you receive source code or can get it if you
want it, that you can change the software or use pieces of it in new
free programs, and that you know you can do these things.

  To protect your rights, we need to prevent others from denying you
these rights or asking you to surrender the rights.  Therefore, you have
certain responsibilities if you distribute copies of the software, or if
you modify it: responsibilities to respect the freedom of others.

  For example, if you distribute copies of such a program, whether
gratis or for a fee, you must pass on to the recipients the same
freedoms that you received.  You must make sure that they, too, receive
or can get the source code.  And you must show them these terms so they
know their rights.

  Developers that use the GNU GPL protect your rights with two steps:
(1) assert copyright on the software, and (2) offer you this License
giving you legal permission to copy, distribute and/or modify it.

  For the developers' and authors' protection, the GPL clearly explains
that there is no warranty for this free software.  For both users' and
authors' sake, the GPL requires that modified versions be marked as
changed, so that their problems will not be attributed erroneously to
authors of previous versions.

  Some devices are designed to deny users access to install or run
modified versions of the software inside them, although the manufacturer
can do so.  This is fundamentally incompatible with the aim of
protecting users' freedom to change the software.  The systematic
pattern of such abuse occurs in the area of products for individuals to
use, which is precisely where it is most unacceptable.  Therefore, we
have designed this version of the GPL to prohibit the practice for those
products.  If such problems arise substantially in other domains, we
stand ready to extend this provision to those domains in future versions
of the GPL, as needed to protect the freedom of users.

  Finally, every program is threatened constantly by software patents.
States should not allow patents to restrict development and use of
software on general-purpose computers, but in those that do, we wish to
avoid the special danger that patents applied to a free program could
make it effectively proprietary.  To prevent this, the GPL assures that
patents cannot be used to render the program non-free.

  The precise terms and conditions for copying, distribution and
modification follow.

                       TERMS AND CONDITIONS

  0. Definitions.

  "This License" refers to version 3 of the GNU General Public License.

  "Copyright" also means copyright-like laws that apply to other kinds of
works, such as semiconductor masks.

  "The Program" refers to any copyrightable work licensed under this
License.  Each licensee is addressed as "you".  "Licensees" and
"recipients" may be individuals or organizations.

  To "modify" a work means to copy from or adapt all or part of the work
in a fashion requiring copyright permission, other than the making of an
exact copy.  The resulting work is called a "modified version" of the
earlier work or a work "based on" the earlier work.

  A "covered work" means either the unmodified Program or a work based
on the Program.

  To "propagate" a work means to do anything with it that, without
permission, would make you directly or secondarily liable for
infringement under applicable copyright law, except executing it on a
computer or modifying a private copy.  Propagation includes copying,
distribution (with or without modification), making available to the
public, and in some countries other activities as well.

  To "convey" a work means any kind of propagation that enables other
parties to make or receive copies.  Mere interaction with a user through
a computer network, with no transfer of a copy, is not conveying.

  An interactive user interface displays "Appropriate Legal Notices"
to the extent that it includes a convenient and prominently visible
feature that (1) displays an appropriate copyright notice, and (2)
tells the user that there is no warranty for the work (except to the
extent that warranties are provided), that licensees may convey the
work under this License, and how to view a copy of this License.  If
the interface presents a list of user commands or options, such as a
menu, a prominent item in the list meets this criterion.

  1. Source Code.

  The "source code" for a work means the preferred form of the work
for making modifications to it.  "Object code" means any non-source
form of a work.

  A "Standard Interface" means an interface that either is an official
standard defined by a recognized standards body, or, in the case of
interfaces specified for a particular programming language, one that
is widely used among developers working in that language.

  The "System Libraries" of an executable work include anything, other
than the work as a whole, that (a) is included in the normal form of
packaging a Major Component, but which is not part of that Major
Component, and (b) serves only to enable use of the work with that
Major Component, or to implement a Standard Interface for which an
implementation is available to the public in source code form.  A
"Major Component", in this context, means a major essential component
(kernel, window system, and so on) of the specific operating system
(if any) on which the executable work runs, or a compiler used to
produce the work, or an object code interpreter used to run it.

  The "Corresponding Source" for a work in object code form means all
the source code needed to generate, install, and (for an executable
work) run the object code and to modify the work, including scripts to
control those activities.  However, it does not include the work's
System Libraries, or general-purpose tools or generally available free
programs which are used unmodified in performing those activities but
which are not part of the work.  For example, Corresponding Source
includes interface definition files associated with source files for
the work, and the source code for shared libraries and dynamically
linked subprograms that the work is specifically designed to require,
such as by intimate data communication or control flow between those
subprograms and other parts of the work.

  The Corresponding Source need not include anything that users
can regenerate automatically from other parts of the Corresponding
Source.

  The Corresponding Source for a work in source code form is that
same work.

  2. Basic Permissions.

  All rights granted under this License are granted for the term of
copyright on the Program, and are irrevocable provided the stated
conditions are met.  This License explicitly affirms your unlimited
permission to run the unmodified Program.  The output from running a
covered work is covered by this License only if the output, given its
content, constitutes a covered work.  This License acknowledges your
rights of fair use or other equivalent, as provided by copyright law.

  You may make, run and propagate covered works that you do not
convey, without conditions so long as your license otherwise remains
in force.  You may convey covered works to others for the sole purpose
of having them make modifications exclusively for you, or provide you
with facilities for running those works, provided that you comply with
the terms of this License in conveying all material for which you do
not control copyright.  Those thus making or running the covered works
for you must do so exclusively on your behalf, under your direction
and control, on terms that prohibit them from making any copies of
your copyrighted material outside their relationship with you.

  Conveying under any other circumstances is permitted solely under
the conditions stated below.  Sublicensing is not allowed; section 10
makes it unnecessary.

  3. Protecting Users' Legal Rights From Anti-Circumvention Law.

  No covered work shall be deemed part of an effective technological
measure under any applicable law fulfilling obligations under article
11 of the WIPO copyright treaty adopted on 20 December 1996, or
similar laws prohibiting or restricting circumvention of such
measures.

  When you convey a covered work, you waive any legal power to forbid
circumvention of technological measures to the extent such circumvention
is effected by exercising rights under this License with respect to
the covered work, and you disclaim any intention to limit operation or
modification of the work as a means of enforcing, against the work's
users, your or third parties' legal rights to forbid circumvention of
technological measures.

  4. Conveying Verbatim Copies.

  You may convey verbatim copies of the Program's source code as you
receive it, in any medium, provided that you conspicuously and
appropriately publish on each copy an appropriate copyright notice;
keep intact all notices stating that this License and any
non-permissive terms added in accord with section 7 apply to the code;
keep intact all notices of the absence of any warranty; and give all
recipients a copy of this License along with the Program.

  You may charge any price or no price for each copy that you convey,
and you may offer support or warranty protection for a fee.

  5. Conveying Modified Source Versions.

  You may convey a work based on the Program, or the modifications to
produce it from the Program, in the form of source code under the
terms of section 4, provided that you also meet all of these conditions:

    a) The work must carry prominent notices stating that you modified
    it, and giving a relevant date.

    b) The work must carry prominent notices stating that it is
    released under this License and any conditions added under section
    7.  This requirement modifies the requirement in section 4 to
    "keep intact all notices".

    c) You must license the entire work, as a whole, under this
    License to anyone who comes into possession of a copy.  This
    License will therefore apply, along with any applicable section 7
    additional terms, to the whole of the work, and all its parts,
    regardless of how they are packaged.  This License gives no
    permission to license the work in any other way, but it does not
    invalidate such permission if you have separately received it.

    d) If the work has interactive user interfaces, each must display
    Appropriate Legal Notices; however, if the Program has interactive
    interfaces that do not display Appropriate Legal Notices, your
    work need not make them do so.

  A compilation of a covered work with other separate and independent
works, which are not by their nature extensions of the covered work,
and which are not combined with it such as to form a larger program,
in or on a volume of a storage or distribution medium, is called an
"aggregate" if the compilation and its resulting copyright are not
used to limit the access or legal rights of the compilation's users
beyond what the individual works permit.  Inclusion of a covered work
in an aggregate does not cause this License to apply to the other
parts of the aggregate.

  6. Conveying Non-Source Forms.

  You may convey a covered work in object code form under the terms
of sections 4 and 5, provided that you also convey the
machine-readable Corresponding Source under the terms of this License,
in one of these ways:

    a) Convey the object code in, or embodied in, a physical product
    (including a physical distribution medium), accompanied by the
    Corresponding Source fixed on a durable physical medium
    customarily used for software interchange.

    b) Convey the object code in, or embodied in, a physical product
    (including a physical distribution medium), accompanied by a
    written offer, valid for at least three years and valid for as
    long as you offer spare parts or customer support for that product
    model, to give anyone who possesses the object code either (1) a
    copy of the Corresponding Source for all the software in the
    product that is covered by this License, on a durable physical
    medium customarily used for software interchange, for a price no
    more than your reasonable cost of physically performing this
    conveying of source, or (2) access to copy the
    Corresponding Source from a network server at no charge.

    c) Convey individual copies of the object code with a copy of the
    written offer to provide the Corresponding Source.  This
    alternative is allowed only occasionally and noncommercially, and
    only if you received the object code with such an offer, in accord
    with subsection 6b.

    d) Convey the object code by offering access from a designated
    place (gratis or for a charge), and offer equivalent access to the
    Corresponding Source in the same way through the same place at no
    further charge.  You need not require recipients to copy the
    Corresponding Source along with the object code.  If the place to
    copy the object code is a network server, the Corresponding Source
    may be on a different server (operated by you or a third party)
    that supports equivalent copying facilities, provided you maintain
    clear directions next to the object code saying where to find the
    Corresponding Source.  Regardless of what server hosts the
    Corresponding Source, you remain obligated to ensure that it is
    available for as long as needed to satisfy these requirements.

    e) Convey the object code using peer-to-peer transmission, provided
    you inform other peers where the object code and Corresponding
    Source of the work are being offered to the general public at no
    charge under subsection 6d.

  A separable portion of the object code, whose source code is excluded
from the Corresponding Source as a System Library, need not be
included in conveying the object code work.

  A "User Product" is either (1) a "consumer product", which means any
tangible personal property which is normally used for personal, family,
or household purposes, or (2) anything designed or sold for incorporation
into a dwelling.  In determining whether a product is a consumer product,
doubtful cases shall be resolved in favor of coverage.  For a particular
product received by a particular user, "normally used" refers to a
typical or common use of that class of product, regardless of the status
of the particular user or of the way in which the particular user
actually uses, or expects or is expected to use, the product.  A product
is a consumer product regardless of whether the product has substantial
commercial, industrial or non-consumer uses, unless such uses represent
the only significant mode of use of the product.

  "Installation Information" for a User Product means any methods,
procedures, authorization keys, or other information required to install
and execute modified versions of a covered work in that User Product from
a modified version of its Corresponding Source.  The information must
suffice to ensure that the continued functioning of the modified object
code is in no case prevented or interfered with solely because
modification has been made.

  If you convey an object code work under this section in, or with, or
specifically for use in, a User Product, and the conveying occurs as
part of a transaction in which the right of possession and use of the
User Product is transferred to the recipient in perpetuity or for a
fixed term (regardless of how the transaction is characterized), the
Corresponding Source conveyed under this section must be accompanied
by the Installation Information.  But this requirement does not apply
if neither you nor any third party retains the ability to install
modified object code on the User Product (for example, the work has
been installed in ROM).

  The requirement to provide Installation Information does not include a
requirement to continue to provide support service, warranty, or updates
for a work that has been modified or installed by the recipient, or for
the User Product in which it has been modified or installed.  Access to a
network may be denied when the modification itself materially and
adversely affects the operation of the network or violates the rules and
protocols for communication across the network.

  Corresponding Source conveyed, and Installation Information provided,
in accord with this section must be in a format that is publicly
documented (and with an implementation available to the public in
source code form), and must require no special password or key for
unpacking, reading or copying.

  7. Additional Terms.

  "Additional permissions" are terms that supplement the terms of this
License by making exceptions from one or more of its conditions.
Additional permissions that are applicable to the entire Program shall
be treated as though they were included in this License, to the extent
that they are valid under applicable law.  If additional permissions
apply only to part of the Program, that part may be used separately
under those permissions, but the entire Program remains governed by
this License without regard to the additional permissions.

  When you convey a copy of a covered work, you may at your option
remove any additional permissions from that copy, or from any part of
it.  (Additional permissions may be written to require their own
removal in certain cases when you modify the work.)  You may place
additional permissions on material, added by you to a covered work,
for which you have or can give appropriate copyright permission.

  Notwithstanding any other provision of this License, for material you
add to a covered work, you may (if authorized by the copyright holders of
that material) supplement the terms of this License with terms:

    a) Disclaiming warranty or limiting liability differently from the
    terms of sections 15 and 16 of this License; or

    b) Requiring preservation of specified reasonable legal notices or
    author attributions in that material or in the Appropriate Legal
    Notices displayed by works containing it; or

    c) Prohibiting misrepresentation of the origin of that material, or
    requiring that modified versions of such material be marked in
    reasonable ways as different from the original version; or

    d) Limiting the use for publicity purposes of names of licensors or
    authors of the material; or

    e) Declining to grant rights under trademark law for use of some
    trade names, trademarks, or service marks; or

    f) Requiring indemnification of licensors and authors of that
    material by anyone who conveys the material (or modified versions of
    it) with contractual assumptions of liability to the recipient, for
    any liability that these contractual assumptions directly impose on
    those licensors and authors.

  All other non-permissive additional terms are considered "further
restrictions" within the meaning of section 10.  If the Program as you
received it, or any part of it, contains a notice stating that it is
governed by this License along with a term that is a further
restriction, you may remove that term.  If a license document contains
a further restriction but permits relicensing or conveying under this
License, you may add to a covered work material governed by the terms
of that license document, provided that the further restriction does
not survive such relicensing or conveying.

  If you add terms to a covered work in accord with this section, you
must place, in the relevant source files, a statement of the
additional terms that apply to those files, or a notice indicating
where to find the applicable terms.

  Additional terms, permissive or non-permissive, may be stated in the
form of a separately written license, or stated as exceptions;
the above requirements apply either way.

  8. Termination.

  You may not propagate or modify a covered work except as expressly
provided under this License.  Any attempt otherwise to propagate or
modify it is void, and will automatically terminate your rights under
this License (including any patent licenses granted under the third
paragraph of section 11).

  However, if you cease all violation of this License, then your
license from a particular copyright holder is reinstated (a)
provisionally, unless and until the copyright holder explicitly and
finally terminates your license, and (b) permanently, if the copyright
holder fails to notify you of the violation by some reasonable means
prior to 60 days after the cessation.

  Moreover, your license from a particular copyright holder is
reinstated permanently if the copyright holder notifies you of the
violation by some reasonable means, this is the first time you have
received notice of violation of this License (for any work) from that
copyright holder, and you cure the violation prior to 30 days after
your receipt of the notice.

  Termination of your rights under this section does not terminate the
licenses of parties who have received copies or rights from you under
this License.  If your rights have been terminated and not permanently
reinstated, you do not qualify to receive new licenses for the same
material under section 10.

  9. Acceptance Not Required for Having Copies.

  You are not required to accept this License in order to receive or
run a copy of the Program.  Ancillary propagation of a covered work
occurring solely as a consequence of using peer-to-peer transmission
to receive a copy likewise does not require acceptance.  However,
nothing other than this License grants you permission to propagate or
modify any covered work.  These actions infringe copyright if you do
not accept this License.  Therefore, by modifying or propagating a
covered work, you indicate your acceptance of this License to do so.

  10. Automatic Licensing of Downstream Recipients.

  Each time you convey a covered work, the recipient automatically
receives a license from the original licensors, to run, modify and
propagate that work, subject to this License.  You are not responsible
for enforcing compliance by third parties with this License.

  An "entity transaction" is a transaction transferring control of an
organization, or substantially all assets of one, or subdividing an
organization, or merging organizations.  If propagation of a covered
work results from an entity transaction, each party to that
transaction who receives a copy of the work also receives whatever
licenses to the work the party's predecessor in interest had or could
give under the previous paragraph, plus a right to possession of the
Corresponding Source of the work from the predecessor in interest, if
the predecessor has it or can get it with reasonable efforts.

  You may not impose any further restrictions on the exercise of the
rights granted or affirmed under this License.  For example, you may
not impose a license fee, royalty, or other charge for exercise of
rights granted under this License, and you may not initiate litigation
(including a cross-claim or counterclaim in a lawsuit) alleging that
any patent claim is infringed by making, using, selling, offering for
sale, or importing the Program or any portion of it.

  11. Patents.

  A "contributor" is a copyright holder who authorizes use under this
License of the Program or a work on which the Program is based.  The
work thus licensed is called the contributor's "contributor version".

  A contributor's "essential patent claims" are all patent claims
owned or controlled by the contributor, whether already acquired or
hereafter acquired, that would be infringed by some manner, permitted
by this License, of making, using, or selling its contributor version,
but do not include claims that would be infringed only as a
consequence of further modification of the contributor version.  For
purposes of this definition, "control" includes the right to grant
patent sublicenses in a manner consistent with the requirements of
this License.

  Each contributor grants you a non-exclusive, worldwide, royalty-free
patent license under the contributor's essential patent claims, to
make, use, sell, offer for sale, import and otherwise run, modify and
propagate the contents of its contributor version.

  In the following three paragraphs, a "patent license" is any express
agreement or commitment, however denominated, not to enforce a patent
(such as an express permission to practice a patent or covenant not to
sue for patent infringement).  To "grant" such a patent license to a
party means to make such an agreement or commitment not to enforce a
patent against the party.

  If you convey a covered work, knowingly relying on a patent license,
and the Corresponding Source of the work is not available for anyone
to copy, free of charge and under the terms of this License, through a
publicly available network server or other readily accessible means,
then you must either (1) cause the Corresponding Source to be so
available, or (2) arrange to deprive yourself of the benefit of the
patent license for this particular work, or (3) arrange, in a manner
consistent with the requirements of this License, to extend the patent
license to downstream recipients.  "Knowingly relying" means you have
actual knowledge that, but for the patent license, your conveying the
covered work in a country, or your recipient's use of the covered work
in a country, would infringe one or more identifiable patents in that
country that you have reason to believe are valid.

  If, pursuant to or in connection with a single transaction or
arrangement, you convey, or propagate by procuring conveyance of, a
covered work, and grant a patent license to some of the parties
receiving the covered work authorizing them to use, propagate, modify
or convey a specific copy of the covered work, then the patent license
you grant is automatically extended to all recipients of the covered
work and works based on it.

  A patent license is "discriminatory" if it does not include within
the scope of its coverage, prohibits the exercise of, or is
conditioned on the non-exercise of one or more of the rights that are
specifically granted under this License.  You may not convey a covered
work if you are a party to an arrangement with a third party that is
in the business of distributing software, under which you make payment
to the third party based on the extent of your activity of conveying
the work, and under which the third party grants, to any of the
parties who would receive the covered work from you, a discriminatory
patent license (a) in connection with copies of the covered work
conveyed by you (or copies made from those copies), or (b) primarily
for and in connection with specific products or compilations that
contain the covered work, unless you entered into that arrangement,
or that patent license was granted, prior to 28 March 2007.

  Nothing in this License shall be construed as excluding or limiting
any implied license or other defenses to infringement that may
otherwise be available to you under applicable patent law.

  12. No Surrender of Others' Freedom.

  If conditions are imposed on you (whether by court order, agreement or
otherwise) that contradict the conditions of this License, they do not
excuse you from the conditions of this License.  If you cannot convey a
covered work so as to satisfy simultaneously your obligations under this
License and any other pertinent obligations, then as a consequence you may
not convey it at all.  For example, if you agree to terms that obligate you
to collect a royalty for further conveying from those to whom you convey
the Program, the only way you could satisfy both those terms and this
License would be to refrain entirely from conveying the Program.

  13. Use with the GNU Affero General Public License.

  Notwithstanding any other provision of this License, you have
permission to link or combine any covered work with a work licensed
under version 3 of the GNU Affero General Public License into a single
combined work, and to convey the resulting work.  The terms of this
License will continue to apply to the part which is the covered work,
but the special requirements of the GNU Affero General Public License,
section 13, concerning interaction through a network will apply to the
combination as such.

  14. Revised Versions of this License.

  The Free Software Foundation may publish revised and/or new versions of
the GNU General Public License from time to time.  Such new versions will
be similar in spirit to the present version, but may differ in detail to
address new problems or concerns.

  Each version is given a distinguishing version number.  If the
Program specifies that a certain numbered version of the GNU General
Public License "or any later version" applies to it, you have the
option of following the terms and conditions either of that numbered
version or of any later version published by the Free Software
Foundation.  If the Program does not specify a version number of the
GNU General Public License, you may choose any version ever published
by the Free Software Foundation.

  If the Program specifies that a proxy can decide which future
versions of the GNU General Public License can be used, that proxy's
public statement of acceptance of a version permanently authorizes you
to choose that version for the Program.

  Later license versions may give you additional or different
permissions.  However, no additional obligations are imposed on any
author or copyright holder as a result of your choosing to follow a
later version.

  15. Disclaimer of Warranty.

  THERE IS NO WARRANTY FOR THE PROGRAM, TO THE EXTENT PERMITTED BY
APPLICABLE LAW.  EXCEPT WHEN OTHERWISE STATED IN WRITING THE COPYRIGHT
HOLDERS AND/OR OTHER PARTIES PROVIDE THE PROGRAM "AS IS" WITHOUT WARRANTY
OF ANY KIND, EITHER EXPRESSED OR IMPLIED, INCLUDING, BUT NOT LIMITED TO,
THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
PURPOSE.  THE ENTIRE RISK AS TO THE QUALITY AND PERFORMANCE OF THE PROGRAM
IS WITH YOU.  SHOULD THE PROGRAM PROVE DEFECTIVE, YOU ASSUME THE COST OF
ALL NECESSARY SERVICING, REPAIR OR CORRECTION.

  16. Limitation of Liability.

  IN NO EVENT UNLESS REQUIRED BY APPLICABLE LAW OR AGREED TO IN WRITING
WILL ANY COPYRIGHT HOLDER, OR ANY OTHER PARTY WHO MODIFIES AND/OR CONVEYS
THE PROGRAM AS PERMITTED ABOVE, BE LIABLE TO YOU FOR DAMAGES, INCLUDING ANY
GENERAL, SPECIAL, INCIDENTAL OR CONSEQUENTIAL DAMAGES ARISING OUT OF THE
USE OR INABILITY TO USE THE PROGRAM (INCLUDING BUT NOT LIMITED TO LOSS OF
DATA OR DATA BEING RENDERED INACCURATE OR LOSSES SUSTAINED BY YOU OR THIRD
PARTIES OR A FAILURE OF THE PROGRAM TO OPERATE WITH ANY OTHER PROGRAMS),
EVEN IF SUCH HOLDER OR OTHER PARTY HAS BEEN ADVISED OF THE POSSIBILITY OF
SUCH DAMAGES.

  17. Interpretation of Sections 15 and 16.

  If the disclaimer of warranty and limitation of liability provided
above cannot be given local legal effect according to their terms,
reviewing courts shall apply local law that most closely approximates
an absolute waiver of all civil liability in connection with the
Program, unless a warranty or assumption of liability accompanies a
copy of the Program in return for a fee.

                     END OF TERMS AND CONDITIONS

            How to Apply These Terms to Your New Programs

  If you develop a new program, and you want it to be of the greatest
possible use to the public, the best way to achieve this is to make it
free software which everyone can redistribute and change under these terms.

  To do so, attach the following notices to the program.  It is safest
to attach them to the start of each source file to most effectively
state the exclusion of warranty; and each file should have at least
the "copyright" line and a pointer to where the full notice is found.

    <one line to give the program's name and a brief idea of what it does.>
    Copyright (C) <year>  <name of author>

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <https://www.gnu.org/licenses/>.

Also add information on how to contact you by electronic and paper mail.

  If the program does terminal interaction, make it output a short
notice like this when it starts in an interactive mode:

    <program>  Copyright (C) <year>  <name of author>
    This program comes with ABSOLUTELY NO WARRANTY; for details type `show w'.
    This is free software, and you are welcome to redistribute it
    under certain conditions; type `show c' for details.

The hypothetical commands `show w' and `show c' should show the appropriate
parts of the General Public License.  Of course, your program's commands
might be different; for a GUI interface, you would use an "about box".

  You should also get your employer (if you work as a programmer) or school,
if any, to sign a "copyright disclaimer" for the program, if necessary.
For more information on this, and how to apply and follow the GNU GPL, see
<https://www.gnu.org/licenses/>.

  The GNU General Public License does not permit incorporating your program
into proprietary programs.  If your program is a subroutine library, you
may consider it more useful to permit linking proprietary applications with
the library.  If this is what you want to do, use the GNU Lesser General
Public License instead of this License.  But first, please read
<https://www.gnu.org/licenses/why-not-lgpl.html>.
```

### GNU Affero General Public License, version 3

```text
                    GNU AFFERO GENERAL PUBLIC LICENSE
                       Version 3, 19 November 2007

 Copyright (C) 2007 Free Software Foundation, Inc. <http://fsf.org/>
 Everyone is permitted to copy and distribute verbatim copies
 of this license document, but changing it is not allowed.

                            Preamble

  The GNU Affero General Public License is a free, copyleft license for
software and other kinds of works, specifically designed to ensure
cooperation with the community in the case of network server software.

  The licenses for most software and other practical works are designed
to take away your freedom to share and change the works.  By contrast,
our General Public Licenses are intended to guarantee your freedom to
share and change all versions of a program--to make sure it remains free
software for all its users.

  When we speak of free software, we are referring to freedom, not
price.  Our General Public Licenses are designed to make sure that you
have the freedom to distribute copies of free software (and charge for
them if you wish), that you receive source code or can get it if you
want it, that you can change the software or use pieces of it in new
free programs, and that you know you can do these things.

  Developers that use our General Public Licenses protect your rights
with two steps: (1) assert copyright on the software, and (2) offer
you this License which gives you legal permission to copy, distribute
and/or modify the software.

  A secondary benefit of defending all users' freedom is that
improvements made in alternate versions of the program, if they
receive widespread use, become available for other developers to
incorporate.  Many developers of free software are heartened and
encouraged by the resulting cooperation.  However, in the case of
software used on network servers, this result may fail to come about.
The GNU General Public License permits making a modified version and
letting the public access it on a server without ever releasing its
source code to the public.

  The GNU Affero General Public License is designed specifically to
ensure that, in such cases, the modified source code becomes available
to the community.  It requires the operator of a network server to
provide the source code of the modified version running there to the
users of that server.  Therefore, public use of a modified version, on
a publicly accessible server, gives the public access to the source
code of the modified version.

  An older license, called the Affero General Public License and
published by Affero, was designed to accomplish similar goals.  This is
a different license, not a version of the Affero GPL, but Affero has
released a new version of the Affero GPL which permits relicensing under
this license.

  The precise terms and conditions for copying, distribution and
modification follow.

                       TERMS AND CONDITIONS

  0. Definitions.

  "This License" refers to version 3 of the GNU Affero General Public License.

  "Copyright" also means copyright-like laws that apply to other kinds of
works, such as semiconductor masks.

  "The Program" refers to any copyrightable work licensed under this
License.  Each licensee is addressed as "you".  "Licensees" and
"recipients" may be individuals or organizations.

  To "modify" a work means to copy from or adapt all or part of the work
in a fashion requiring copyright permission, other than the making of an
exact copy.  The resulting work is called a "modified version" of the
earlier work or a work "based on" the earlier work.

  A "covered work" means either the unmodified Program or a work based
on the Program.

  To "propagate" a work means to do anything with it that, without
permission, would make you directly or secondarily liable for
infringement under applicable copyright law, except executing it on a
computer or modifying a private copy.  Propagation includes copying,
distribution (with or without modification), making available to the
public, and in some countries other activities as well.

  To "convey" a work means any kind of propagation that enables other
parties to make or receive copies.  Mere interaction with a user through
a computer network, with no transfer of a copy, is not conveying.

  An interactive user interface displays "Appropriate Legal Notices"
to the extent that it includes a convenient and prominently visible
feature that (1) displays an appropriate copyright notice, and (2)
tells the user that there is no warranty for the work (except to the
extent that warranties are provided), that licensees may convey the
work under this License, and how to view a copy of this License.  If
the interface presents a list of user commands or options, such as a
menu, a prominent item in the list meets this criterion.

  1. Source Code.

  The "source code" for a work means the preferred form of the work
for making modifications to it.  "Object code" means any non-source
form of a work.

  A "Standard Interface" means an interface that either is an official
standard defined by a recognized standards body, or, in the case of
interfaces specified for a particular programming language, one that
is widely used among developers working in that language.

  The "System Libraries" of an executable work include anything, other
than the work as a whole, that (a) is included in the normal form of
packaging a Major Component, but which is not part of that Major
Component, and (b) serves only to enable use of the work with that
Major Component, or to implement a Standard Interface for which an
implementation is available to the public in source code form.  A
"Major Component", in this context, means a major essential component
(kernel, window system, and so on) of the specific operating system
(if any) on which the executable work runs, or a compiler used to
produce the work, or an object code interpreter used to run it.

  The "Corresponding Source" for a work in object code form means all
the source code needed to generate, install, and (for an executable
work) run the object code and to modify the work, including scripts to
control those activities.  However, it does not include the work's
System Libraries, or general-purpose tools or generally available free
programs which are used unmodified in performing those activities but
which are not part of the work.  For example, Corresponding Source
includes interface definition files associated with source files for
the work, and the source code for shared libraries and dynamically
linked subprograms that the work is specifically designed to require,
such as by intimate data communication or control flow between those
subprograms and other parts of the work.

  The Corresponding Source need not include anything that users
can regenerate automatically from other parts of the Corresponding
Source.

  The Corresponding Source for a work in source code form is that
same work.

  2. Basic Permissions.

  All rights granted under this License are granted for the term of
copyright on the Program, and are irrevocable provided the stated
conditions are met.  This License explicitly affirms your unlimited
permission to run the unmodified Program.  The output from running a
covered work is covered by this License only if the output, given its
content, constitutes a covered work.  This License acknowledges your
rights of fair use or other equivalent, as provided by copyright law.

  You may make, run and propagate covered works that you do not
convey, without conditions so long as your license otherwise remains
in force.  You may convey covered works to others for the sole purpose
of having them make modifications exclusively for you, or provide you
with facilities for running those works, provided that you comply with
the terms of this License in conveying all material for which you do
not control copyright.  Those thus making or running the covered works
for you must do so exclusively on your behalf, under your direction
and control, on terms that prohibit them from making any copies of
your copyrighted material outside their relationship with you.

  Conveying under any other circumstances is permitted solely under
the conditions stated below.  Sublicensing is not allowed; section 10
makes it unnecessary.

  3. Protecting Users' Legal Rights From Anti-Circumvention Law.

  No covered work shall be deemed part of an effective technological
measure under any applicable law fulfilling obligations under article
11 of the WIPO copyright treaty adopted on 20 December 1996, or
similar laws prohibiting or restricting circumvention of such
measures.

  When you convey a covered work, you waive any legal power to forbid
circumvention of technological measures to the extent such circumvention
is effected by exercising rights under this License with respect to
the covered work, and you disclaim any intention to limit operation or
modification of the work as a means of enforcing, against the work's
users, your or third parties' legal rights to forbid circumvention of
technological measures.

  4. Conveying Verbatim Copies.

  You may convey verbatim copies of the Program's source code as you
receive it, in any medium, provided that you conspicuously and
appropriately publish on each copy an appropriate copyright notice;
keep intact all notices stating that this License and any
non-permissive terms added in accord with section 7 apply to the code;
keep intact all notices of the absence of any warranty; and give all
recipients a copy of this License along with the Program.

  You may charge any price or no price for each copy that you convey,
and you may offer support or warranty protection for a fee.

  5. Conveying Modified Source Versions.

  You may convey a work based on the Program, or the modifications to
produce it from the Program, in the form of source code under the
terms of section 4, provided that you also meet all of these conditions:

    a) The work must carry prominent notices stating that you modified
    it, and giving a relevant date.

    b) The work must carry prominent notices stating that it is
    released under this License and any conditions added under section
    7.  This requirement modifies the requirement in section 4 to
    "keep intact all notices".

    c) You must license the entire work, as a whole, under this
    License to anyone who comes into possession of a copy.  This
    License will therefore apply, along with any applicable section 7
    additional terms, to the whole of the work, and all its parts,
    regardless of how they are packaged.  This License gives no
    permission to license the work in any other way, but it does not
    invalidate such permission if you have separately received it.

    d) If the work has interactive user interfaces, each must display
    Appropriate Legal Notices; however, if the Program has interactive
    interfaces that do not display Appropriate Legal Notices, your
    work need not make them do so.

  A compilation of a covered work with other separate and independent
works, which are not by their nature extensions of the covered work,
and which are not combined with it such as to form a larger program,
in or on a volume of a storage or distribution medium, is called an
"aggregate" if the compilation and its resulting copyright are not
used to limit the access or legal rights of the compilation's users
beyond what the individual works permit.  Inclusion of a covered work
in an aggregate does not cause this License to apply to the other
parts of the aggregate.

  6. Conveying Non-Source Forms.

  You may convey a covered work in object code form under the terms
of sections 4 and 5, provided that you also convey the
machine-readable Corresponding Source under the terms of this License,
in one of these ways:

    a) Convey the object code in, or embodied in, a physical product
    (including a physical distribution medium), accompanied by the
    Corresponding Source fixed on a durable physical medium
    customarily used for software interchange.

    b) Convey the object code in, or embodied in, a physical product
    (including a physical distribution medium), accompanied by a
    written offer, valid for at least three years and valid for as
    long as you offer spare parts or customer support for that product
    model, to give anyone who possesses the object code either (1) a
    copy of the Corresponding Source for all the software in the
    product that is covered by this License, on a durable physical
    medium customarily used for software interchange, for a price no
    more than your reasonable cost of physically performing this
    conveying of source, or (2) access to copy the
    Corresponding Source from a network server at no charge.

    c) Convey individual copies of the object code with a copy of the
    written offer to provide the Corresponding Source.  This
    alternative is allowed only occasionally and noncommercially, and
    only if you received the object code with such an offer, in accord
    with subsection 6b.

    d) Convey the object code by offering access from a designated
    place (gratis or for a charge), and offer equivalent access to the
    Corresponding Source in the same way through the same place at no
    further charge.  You need not require recipients to copy the
    Corresponding Source along with the object code.  If the place to
    copy the object code is a network server, the Corresponding Source
    may be on a different server (operated by you or a third party)
    that supports equivalent copying facilities, provided you maintain
    clear directions next to the object code saying where to find the
    Corresponding Source.  Regardless of what server hosts the
    Corresponding Source, you remain obligated to ensure that it is
    available for as long as needed to satisfy these requirements.

    e) Convey the object code using peer-to-peer transmission, provided
    you inform other peers where the object code and Corresponding
    Source of the work are being offered to the general public at no
    charge under subsection 6d.

  A separable portion of the object code, whose source code is excluded
from the Corresponding Source as a System Library, need not be
included in conveying the object code work.

  A "User Product" is either (1) a "consumer product", which means any
tangible personal property which is normally used for personal, family,
or household purposes, or (2) anything designed or sold for incorporation
into a dwelling.  In determining whether a product is a consumer product,
doubtful cases shall be resolved in favor of coverage.  For a particular
product received by a particular user, "normally used" refers to a
typical or common use of that class of product, regardless of the status
of the particular user or of the way in which the particular user
actually uses, or expects or is expected to use, the product.  A product
is a consumer product regardless of whether the product has substantial
commercial, industrial or non-consumer uses, unless such uses represent
the only significant mode of use of the product.

  "Installation Information" for a User Product means any methods,
procedures, authorization keys, or other information required to install
and execute modified versions of a covered work in that User Product from
a modified version of its Corresponding Source.  The information must
suffice to ensure that the continued functioning of the modified object
code is in no case prevented or interfered with solely because
modification has been made.

  If you convey an object code work under this section in, or with, or
specifically for use in, a User Product, and the conveying occurs as
part of a transaction in which the right of possession and use of the
User Product is transferred to the recipient in perpetuity or for a
fixed term (regardless of how the transaction is characterized), the
Corresponding Source conveyed under this section must be accompanied
by the Installation Information.  But this requirement does not apply
if neither you nor any third party retains the ability to install
modified object code on the User Product (for example, the work has
been installed in ROM).

  The requirement to provide Installation Information does not include a
requirement to continue to provide support service, warranty, or updates
for a work that has been modified or installed by the recipient, or for
the User Product in which it has been modified or installed.  Access to a
network may be denied when the modification itself materially and
adversely affects the operation of the network or violates the rules and
protocols for communication across the network.

  Corresponding Source conveyed, and Installation Information provided,
in accord with this section must be in a format that is publicly
documented (and with an implementation available to the public in
source code form), and must require no special password or key for
unpacking, reading or copying.

  7. Additional Terms.

  "Additional permissions" are terms that supplement the terms of this
License by making exceptions from one or more of its conditions.
Additional permissions that are applicable to the entire Program shall
be treated as though they were included in this License, to the extent
that they are valid under applicable law.  If additional permissions
apply only to part of the Program, that part may be used separately
under those permissions, but the entire Program remains governed by
this License without regard to the additional permissions.

  When you convey a copy of a covered work, you may at your option
remove any additional permissions from that copy, or from any part of
it.  (Additional permissions may be written to require their own
removal in certain cases when you modify the work.)  You may place
additional permissions on material, added by you to a covered work,
for which you have or can give appropriate copyright permission.

  Notwithstanding any other provision of this License, for material you
add to a covered work, you may (if authorized by the copyright holders of
that material) supplement the terms of this License with terms:

    a) Disclaiming warranty or limiting liability differently from the
    terms of sections 15 and 16 of this License; or

    b) Requiring preservation of specified reasonable legal notices or
    author attributions in that material or in the Appropriate Legal
    Notices displayed by works containing it; or

    c) Prohibiting misrepresentation of the origin of that material, or
    requiring that modified versions of such material be marked in
    reasonable ways as different from the original version; or

    d) Limiting the use for publicity purposes of names of licensors or
    authors of the material; or

    e) Declining to grant rights under trademark law for use of some
    trade names, trademarks, or service marks; or

    f) Requiring indemnification of licensors and authors of that
    material by anyone who conveys the material (or modified versions of
    it) with contractual assumptions of liability to the recipient, for
    any liability that these contractual assumptions directly impose on
    those licensors and authors.

  All other non-permissive additional terms are considered "further
restrictions" within the meaning of section 10.  If the Program as you
received it, or any part of it, contains a notice stating that it is
governed by this License along with a term that is a further
restriction, you may remove that term.  If a license document contains
a further restriction but permits relicensing or conveying under this
License, you may add to a covered work material governed by the terms
of that license document, provided that the further restriction does
not survive such relicensing or conveying.

  If you add terms to a covered work in accord with this section, you
must place, in the relevant source files, a statement of the
additional terms that apply to those files, or a notice indicating
where to find the applicable terms.

  Additional terms, permissive or non-permissive, may be stated in the
form of a separately written license, or stated as exceptions;
the above requirements apply either way.

  8. Termination.

  You may not propagate or modify a covered work except as expressly
provided under this License.  Any attempt otherwise to propagate or
modify it is void, and will automatically terminate your rights under
this License (including any patent licenses granted under the third
paragraph of section 11).

  However, if you cease all violation of this License, then your
license from a particular copyright holder is reinstated (a)
provisionally, unless and until the copyright holder explicitly and
finally terminates your license, and (b) permanently, if the copyright
holder fails to notify you of the violation by some reasonable means
prior to 60 days after the cessation.

  Moreover, your license from a particular copyright holder is
reinstated permanently if the copyright holder notifies you of the
violation by some reasonable means, this is the first time you have
received notice of violation of this License (for any work) from that
copyright holder, and you cure the violation prior to 30 days after
your receipt of the notice.

  Termination of your rights under this section does not terminate the
licenses of parties who have received copies or rights from you under
this License.  If your rights have been terminated and not permanently
reinstated, you do not qualify to receive new licenses for the same
material under section 10.

  9. Acceptance Not Required for Having Copies.

  You are not required to accept this License in order to receive or
run a copy of the Program.  Ancillary propagation of a covered work
occurring solely as a consequence of using peer-to-peer transmission
to receive a copy likewise does not require acceptance.  However,
nothing other than this License grants you permission to propagate or
modify any covered work.  These actions infringe copyright if you do
not accept this License.  Therefore, by modifying or propagating a
covered work, you indicate your acceptance of this License to do so.

  10. Automatic Licensing of Downstream Recipients.

  Each time you convey a covered work, the recipient automatically
receives a license from the original licensors, to run, modify and
propagate that work, subject to this License.  You are not responsible
for enforcing compliance by third parties with this License.

  An "entity transaction" is a transaction transferring control of an
organization, or substantially all assets of one, or subdividing an
organization, or merging organizations.  If propagation of a covered
work results from an entity transaction, each party to that
transaction who receives a copy of the work also receives whatever
licenses to the work the party's predecessor in interest had or could
give under the previous paragraph, plus a right to possession of the
Corresponding Source of the work from the predecessor in interest, if
the predecessor has it or can get it with reasonable efforts.

  You may not impose any further restrictions on the exercise of the
rights granted or affirmed under this License.  For example, you may
not impose a license fee, royalty, or other charge for exercise of
rights granted under this License, and you may not initiate litigation
(including a cross-claim or counterclaim in a lawsuit) alleging that
any patent claim is infringed by making, using, selling, offering for
sale, or importing the Program or any portion of it.

  11. Patents.

  A "contributor" is a copyright holder who authorizes use under this
License of the Program or a work on which the Program is based.  The
work thus licensed is called the contributor's "contributor version".

  A contributor's "essential patent claims" are all patent claims
owned or controlled by the contributor, whether already acquired or
hereafter acquired, that would be infringed by some manner, permitted
by this License, of making, using, or selling its contributor version,
but do not include claims that would be infringed only as a
consequence of further modification of the contributor version.  For
purposes of this definition, "control" includes the right to grant
patent sublicenses in a manner consistent with the requirements of
this License.

  Each contributor grants you a non-exclusive, worldwide, royalty-free
patent license under the contributor's essential patent claims, to
make, use, sell, offer for sale, import and otherwise run, modify and
propagate the contents of its contributor version.

  In the following three paragraphs, a "patent license" is any express
agreement or commitment, however denominated, not to enforce a patent
(such as an express permission to practice a patent or covenant not to
sue for patent infringement).  To "grant" such a patent license to a
party means to make such an agreement or commitment not to enforce a
patent against the party.

  If you convey a covered work, knowingly relying on a patent license,
and the Corresponding Source of the work is not available for anyone
to copy, free of charge and under the terms of this License, through a
publicly available network server or other readily accessible means,
then you must either (1) cause the Corresponding Source to be so
available, or (2) arrange to deprive yourself of the benefit of the
patent license for this particular work, or (3) arrange, in a manner
consistent with the requirements of this License, to extend the patent
license to downstream recipients.  "Knowingly relying" means you have
actual knowledge that, but for the patent license, your conveying the
covered work in a country, or your recipient's use of the covered work
in a country, would infringe one or more identifiable patents in that
country that you have reason to believe are valid.

  If, pursuant to or in connection with a single transaction or
arrangement, you convey, or propagate by procuring conveyance of, a
covered work, and grant a patent license to some of the parties
receiving the covered work authorizing them to use, propagate, modify
or convey a specific copy of the covered work, then the patent license
you grant is automatically extended to all recipients of the covered
work and works based on it.

  A patent license is "discriminatory" if it does not include within
the scope of its coverage, prohibits the exercise of, or is
conditioned on the non-exercise of one or more of the rights that are
specifically granted under this License.  You may not convey a covered
work if you are a party to an arrangement with a third party that is
in the business of distributing software, under which you make payment
to the third party based on the extent of your activity of conveying
the work, and under which the third party grants, to any of the
parties who would receive the covered work from you, a discriminatory
patent license (a) in connection with copies of the covered work
conveyed by you (or copies made from those copies), or (b) primarily
for and in connection with specific products or compilations that
contain the covered work, unless you entered into that arrangement,
or that patent license was granted, prior to 28 March 2007.

  Nothing in this License shall be construed as excluding or limiting
any implied license or other defenses to infringement that may
otherwise be available to you under applicable patent law.

  12. No Surrender of Others' Freedom.

  If conditions are imposed on you (whether by court order, agreement or
otherwise) that contradict the conditions of this License, they do not
excuse you from the conditions of this License.  If you cannot convey a
covered work so as to satisfy simultaneously your obligations under this
License and any other pertinent obligations, then as a consequence you may
not convey it at all.  For example, if you agree to terms that obligate you
to collect a royalty for further conveying from those to whom you convey
the Program, the only way you could satisfy both those terms and this
License would be to refrain entirely from conveying the Program.

  13. Remote Network Interaction; Use with the GNU General Public License.

  Notwithstanding any other provision of this License, if you modify the
Program, your modified version must prominently offer all users
interacting with it remotely through a computer network (if your version
supports such interaction) an opportunity to receive the Corresponding
Source of your version by providing access to the Corresponding Source
from a network server at no charge, through some standard or customary
means of facilitating copying of software.  This Corresponding Source
shall include the Corresponding Source for any work covered by version 3
of the GNU General Public License that is incorporated pursuant to the
following paragraph.

  Notwithstanding any other provision of this License, you have
permission to link or combine any covered work with a work licensed
under version 3 of the GNU General Public License into a single
combined work, and to convey the resulting work.  The terms of this
License will continue to apply to the part which is the covered work,
but the work with which it is combined will remain governed by version
3 of the GNU General Public License.

  14. Revised Versions of this License.

  The Free Software Foundation may publish revised and/or new versions of
the GNU Affero General Public License from time to time.  Such new versions
will be similar in spirit to the present version, but may differ in detail to
address new problems or concerns.

  Each version is given a distinguishing version number.  If the
Program specifies that a certain numbered version of the GNU Affero General
Public License "or any later version" applies to it, you have the
option of following the terms and conditions either of that numbered
version or of any later version published by the Free Software
Foundation.  If the Program does not specify a version number of the
GNU Affero General Public License, you may choose any version ever published
by the Free Software Foundation.

  If the Program specifies that a proxy can decide which future
versions of the GNU Affero General Public License can be used, that proxy's
public statement of acceptance of a version permanently authorizes you
to choose that version for the Program.

  Later license versions may give you additional or different
permissions.  However, no additional obligations are imposed on any
author or copyright holder as a result of your choosing to follow a
later version.

  15. Disclaimer of Warranty.

  THERE IS NO WARRANTY FOR THE PROGRAM, TO THE EXTENT PERMITTED BY
APPLICABLE LAW.  EXCEPT WHEN OTHERWISE STATED IN WRITING THE COPYRIGHT
HOLDERS AND/OR OTHER PARTIES PROVIDE THE PROGRAM "AS IS" WITHOUT WARRANTY
OF ANY KIND, EITHER EXPRESSED OR IMPLIED, INCLUDING, BUT NOT LIMITED TO,
THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
PURPOSE.  THE ENTIRE RISK AS TO THE QUALITY AND PERFORMANCE OF THE PROGRAM
IS WITH YOU.  SHOULD THE PROGRAM PROVE DEFECTIVE, YOU ASSUME THE COST OF
ALL NECESSARY SERVICING, REPAIR OR CORRECTION.

  16. Limitation of Liability.

  IN NO EVENT UNLESS REQUIRED BY APPLICABLE LAW OR AGREED TO IN WRITING
WILL ANY COPYRIGHT HOLDER, OR ANY OTHER PARTY WHO MODIFIES AND/OR CONVEYS
THE PROGRAM AS PERMITTED ABOVE, BE LIABLE TO YOU FOR DAMAGES, INCLUDING ANY
GENERAL, SPECIAL, INCIDENTAL OR CONSEQUENTIAL DAMAGES ARISING OUT OF THE
USE OR INABILITY TO USE THE PROGRAM (INCLUDING BUT NOT LIMITED TO LOSS OF
DATA OR DATA BEING RENDERED INACCURATE OR LOSSES SUSTAINED BY YOU OR THIRD
PARTIES OR A FAILURE OF THE PROGRAM TO OPERATE WITH ANY OTHER PROGRAMS),
EVEN IF SUCH HOLDER OR OTHER PARTY HAS BEEN ADVISED OF THE POSSIBILITY OF
SUCH DAMAGES.

  17. Interpretation of Sections 15 and 16.

  If the disclaimer of warranty and limitation of liability provided
above cannot be given local legal effect according to their terms,
reviewing courts shall apply local law that most closely approximates
an absolute waiver of all civil liability in connection with the
Program, unless a warranty or assumption of liability accompanies a
copy of the Program in return for a fee.

                     END OF TERMS AND CONDITIONS

            How to Apply These Terms to Your New Programs

  If you develop a new program, and you want it to be of the greatest
possible use to the public, the best way to achieve this is to make it
free software which everyone can redistribute and change under these terms.

  To do so, attach the following notices to the program.  It is safest
to attach them to the start of each source file to most effectively
state the exclusion of warranty; and each file should have at least
the "copyright" line and a pointer to where the full notice is found.

    <one line to give the program's name and a brief idea of what it does.>
    Copyright (C) <year>  <name of author>

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU Affero General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU Affero General Public License for more details.

    You should have received a copy of the GNU Affero General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.

Also add information on how to contact you by electronic and paper mail.

  If your software can interact with users remotely through a computer
network, you should also make sure that it provides a way for users to
get its source.  For example, if your program is a web application, its
interface could display a "Source" link that leads users to an archive
of the code.  There are many ways you could offer source, and different
solutions will be better for different programs; see section 13 for the
specific requirements.

  You should also get your employer (if you work as a programmer) or school,
if any, to sign a "copyright disclaimer" for the program, if necessary.
For more information on this, and how to apply and follow the GNU AGPL, see
<http://www.gnu.org/licenses/>.
```
