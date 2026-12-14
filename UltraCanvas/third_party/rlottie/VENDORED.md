# rlottie (vendored)

- Upstream: https://github.com/Samsung/rlottie
- Version: commit `e3026b1e1a516fff3c22d2b1b9f26ec864f89a82` (the one vcpkg's
  `rlottie` port pins).
- Licence: MIT (`licenses/COPYING.MIT`), with the parts listed in `COPYING`
  under their own licences: FreeType (`src/vector/freetype`, FTL), Skia
  (`src/vector`, BSD-3-Clause), stb_image (`src/vector/stb`, MIT), RapidJSON
  (`src/lottie/rapidjson`, MIT) and `src/vector/vinterpolator.cpp`
  (MPL-2.0). Full texts in `licenses/`.

The sources are unmodified. Removed to keep the tree small, none of it built
here: `.git` metadata, `example/`, `test/`, `src/binding/`, `src/wasm/`,
`src/vector/pixman/` (32-bit ARM assembly), `cmake/`, `.github/`, and every
upstream `CMakeLists.txt` and `meson.build`.

Two files here are not upstream's, written for UltraCanvas:

- `CMakeLists.txt` builds the static library `uc-rlottie`, with the image
  decoder compiled in rather than loaded as a plug-in, and `__ARM_NEON__`
  taken away (its NEON path needs the removed pixman assembly; Apple's arm64
  clang defines the macro).
- `uc_rlottie_prelude.h`, force-included into every source, includes the
  C++ standard headers rlottie uses (its sources count on headers pulling in
  others, which newer standard libraries no longer do: libc++ 23 dropped
  `<memory>` from `<future>`), and renames the C symbols of rlottie's private
  copy of miniz (`src/lottie/zip/zip.cpp`), so they cannot meet UltraCanvas's
  own miniz in one program. stb_image's are made `static` with
  `STB_IMAGE_STATIC`.

Used by ChatCube (`Apps/ChatCube/ui/ChatCubeLottie.cpp`) to play Telegram's
animated stickers, and only where the system has no rlottie (MSYS2 and
Homebrew package none; on Linux, `librlottie-dev` is used). ChatCube wraps it:
no rlottie type appears in a header of its own.

To update: clone the new commit, remove the same files and folders, replace
this folder but for `CMakeLists.txt`, `uc_rlottie_prelude.h` and this file,
compare the source list in `CMakeLists.txt` with upstream's
`src/{lottie,vector}/**/CMakeLists.txt`, regenerate the renames in
`uc_rlottie_prelude.h` as its header says, and update the version above and `THIRD_PARTY_LICENSES.md`,
`Docs/Dependencies.md` and `master_dependencies.yaml`.
