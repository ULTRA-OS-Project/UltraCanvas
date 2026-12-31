- **A version is built for macOS once.** When only applications get a new
  version, the framework keeps its number and is released again from the
  later commit; each of the two release builds started a macOS run of about
  three hours (0.9.817 on 2026-12-30, with UltraDBAdmin 0.20 after it). The
  earlier build now leaves it to the later one, unless that one failed. A
  push that brings no new version releases the last one again and starts no
  macOS run when that release has its macOS archives already.
