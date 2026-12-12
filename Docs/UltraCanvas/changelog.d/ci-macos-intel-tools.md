- **CI: the macOS Intel row installs its build tools again.** Homebrew builds
  no bottles for x86_64 Macs any more, so *Install build tools (macOS)* had
  begun compiling them: cmake from 4.4.3 to 4.5.1 (a ten-minute `./bootstrap`
  alone) and ccache with fifteen dependencies, llvm and rust among them. The
  step ran into its 15 minutes and `build (macos-15-intel)` went red before
  a line of the project was compiled. On Intel the step now keeps every
  formula the runner image already has at the version it has, installs only
  the missing ones (autoconf-archive, automake, nasm), and takes ccache from
  its own release - one universal binary, pinned by version and SHA-256 -
  instead of from Homebrew. The arm64 row installs as before. Both rows
  now end the step by checking that each tool the build calls is on `PATH`.
