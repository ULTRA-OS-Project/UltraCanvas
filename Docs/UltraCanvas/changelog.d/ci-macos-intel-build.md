- **CI: a Build dispatch can build one platform alone.** Six new inputs of the
  Build workflow - `macos-arm64`, `macos-intel`, `linux-x86_64`,
  `linux-arm64`, `windows-x86_64`, `windows-arm64` - build exactly the rows
  ticked and nothing else, so an x86_64 macOS disk image of a branch or of
  `main` no longer holds five other runners: before, the `intel` input added
  the Intel row to Linux x86_64 and arm64, Windows x86_64 and macOS arm64.
  They cannot be combined with `release` (the gate refuses), the Android
  check is skipped, and the run - named "Build - <rows>", e.g. "Build -
  macos-intel" - is left out of the commit's "Build result", as the scheduled
  Intel warm-up is, and has a concurrency group of its own, so the branch's
  pull-request build neither cancels it nor is cancelled by it.
- **CI: an Android build started by hand is no longer cancelled by its
  branch's pull request.** android-build.yml's Run workflow (the Android-only
  build; iOS has its own) shared the branch's concurrency group with the pull
  request's run.
- **CI: the `ci:intel` label is now `ci:macos-intel`**, named as the
  `macos-intel` dispatch input is. The label was renamed on GitHub, so a pull
  request that carried it carries the new name.
- **CI: a label per row.** `ci:macos-arm64`, `ci:macos-intel`,
  `ci:linux-x86_64`, `ci:linux-arm64`, `ci:windows-x86_64` and
  `ci:windows-arm64`, named as the one-row dispatch inputs, each add their row
  to a pull request's build - Linux arm64 without the Windows ARM row
  `ci:distro` brings along, say. A label never takes away a row a pull request
  always builds.
- **CI: a `ci:ios` label builds iOS on a pull request.** ios-build.yml ran on
  `main` and by hand only, since its two jobs take two of the scarce macOS
  runners; a pull request labelled `ci:ios` now builds it on each push, and
  adding the label starts a run (as `ci:wasm` does for the WebAssembly build).
  Unlabelled pull-request runs skip the job in a concurrency group of their
  own, a run started by hand is no longer cancelled by its branch's pull
  request, and the Build ignores the label as it does `ci:wasm`.
