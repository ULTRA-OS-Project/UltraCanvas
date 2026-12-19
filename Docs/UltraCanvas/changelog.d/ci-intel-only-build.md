- **CI: a Build dispatch can build macOS Intel alone.** The new `intel_only`
  input of the Build workflow builds the `macos-15-intel` row and nothing else
  (what the twice-weekly cache warm-up builds), so an x86_64 macOS disk image
  of a branch or of `main` no longer holds five other runners: before, the
  `intel` input added the row to Linux x86_64 and arm64, Windows x86_64 and
  macOS arm64. It cannot be combined with `release` (the gate refuses), the
  Android check is skipped, and the run - named "Build - macOS Intel only" -
  is left out of the commit's "Build result", as the warm-up is, and has a
  concurrency group of its own, so the branch's pull-request build neither
  cancels it nor is cancelled by it.
