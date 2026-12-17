- **`ci:wasm` builds the browser on a pull request.** The WebAssembly
  workflow ran on `main` and by hand only, so a pull request that changed
  UltraPaint, ArtCreator or the WebAssembly backend was first built for the
  browser after it merged. A pull request labelled `ci:wasm` (any letter
  case) now runs every variant on each push, and adding the label starts a
  run. Without it, the pull request's run skips every job and cancels
  nothing (a concurrency group of its own), as `ci:emulator` does for
  Android.
