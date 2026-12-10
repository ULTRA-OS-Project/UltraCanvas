- **One DNS failure on a macOS runner failed the whole row.**
  `scripts/macos-deps.sh` fetched vcpkg from GitHub once, so a runner whose
  DNS was down for a moment stopped at "Could not resolve host: github.com"
  (pull request #1492's macOS Intel row, whose re-run then took five hours).
  The fetch of the pinned vcpkg commit and the bootstrap's download of the
  vcpkg tool are now tried up to four times, 15, 30 and 60 seconds apart
  (`UC_NET_ATTEMPTS`, `UC_NET_RETRY_DELAY`). The bootstrap's own
  `curl --retry` does not retry a host that did not resolve.
