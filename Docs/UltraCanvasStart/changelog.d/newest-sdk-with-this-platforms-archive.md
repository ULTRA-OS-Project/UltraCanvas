- **A Mac is offered the newest SDK that has macOS files.** macOS is built
  after the other platforms, and only for the newest version, so the newest
  release often has no macOS archive for a while. *Newest SDK* on the
  Framework step then said "0.9.816 is out, without ... yet" and offered
  nothing, although 0.9.813 had one and was newer than the SDK in use. It now
  offers that version - *Download 0.9.813*, with the UltraCanvasStart of the
  same release linked - and says that 0.9.816 has none for this machine yet.
  `--update-check` and `--update-sdk` do the same, and so does every other
  platform a release lacks (Windows on ARM, macOS on Intel). The version is
  named in `pub/LATEST-<OS>-<arch>`, a new file beside `pub/LATEST`, asked for
  only when the newest version lacks this machine's archive; a server without
  it is answered as before.
