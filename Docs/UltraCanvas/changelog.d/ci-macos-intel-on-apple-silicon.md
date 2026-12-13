- **CI: the macOS Intel row is built on the Apple silicon runner.** GitHub's
  Intel macOS runners end in 2027, Homebrew builds no bottles for them any
  more, and the row took up to three hours there. `build (macos-15-intel)`
  keeps its name, label (`ci:intel`) and caches and now runs on `macos-15`:
  one step tells the build its architecture - `UC_MACOS_ARCH` for
  `scripts/macos-deps.sh` (the `x64-osx-ultracanvas` triplet, host tools
  for the runner), `package-macos.sh` and the store packagers (the archive
  names), CMake's own `CMAKE_APPLE_SILICON_PROCESSOR` for every CMake
  project of the job, the `x86_64-apple-darwin` target for cargo - and
  Rosetta runs the tests. A new step on both macOS rows reads the
  architecture back from every program and library that was built, and
  `package-macos.sh` refuses to name an image for an architecture its
  binaries are not built for. `MacOS/deps/README.md` has the same steps for
  a developer's Apple silicon Mac. One bundled library needed a change for
  it: pango's meson build adds Objective-C on macOS, and in a cross build
  meson takes compilers only from the file vcpkg writes, which named C and
  C++ alone - an overlay of vcpkg's pango port (`MacOS/deps/ports/pango`)
  names the language.
- **Rust crates follow the build's architecture on macOS.** Corrosion built
  the Vectorizer's and the Matrix provider's crates for rustc's own host; an
  x86_64 build on Apple silicon got arm64 crates the linker refused.
  `cmake/UltraCanvasRust.cmake` names cargo's target when the build is for
  the other architecture.
- **CI: one script installs the macOS build tools**
  (`scripts/ci-macos-tools.sh`), for the Build workflow's macOS rows and the
  iOS build. It keeps the formulae the runner image has at their versions,
  installs only the missing ones, takes ccache and ninja from their own
  releases (pinned by SHA-256) on an Intel Mac, where Homebrew would compile
  them, and fails the step when a tool is not on `PATH` afterwards. A plain
  `brew install` upgraded whatever the image had on every run.
- **whisper-server: the macOS x64 build is made on the Apple silicon
  runner** (`CMAKE_OSX_ARCHITECTURES=x86_64`, as before, with CMake told the
  processor) and its smoke test runs under Rosetta; the archive's
  architecture is read back before it is packed.
