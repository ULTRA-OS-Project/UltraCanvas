- **macOS packaging: a signature that got no timestamp from Apple is tried
  again.** Every signature of a release asks Apple's timestamp server, and
  one "The timestamp service is not available." ended the run: 0.9.738 was
  not released, with every platform's build and tests green.
  `package-macos.sh` now signs again up to `SIGN_ATTEMPTS` times (default 8,
  about six minutes), for the apps, their libraries and the disk images. Any
  other signing error still ends the run at once.
