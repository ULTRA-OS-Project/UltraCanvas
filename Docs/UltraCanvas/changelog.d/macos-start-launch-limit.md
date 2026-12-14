- **The macOS packager's proof run of UltraCanvasStart waits for Rosetta.**
  `package-macos.sh` runs the packaged UltraCanvasStart with `--version`
  and stopped it after 30 s, the limit meant for apps that never end. On
  CI's Intel row the x86_64 bundle is built on Apple silicon and runs under
  Rosetta, whose first launch translates the program and every library it
  loads: 23 to 25 s, and once past 30 s, which failed a package that was
  fine. UltraCanvasStart now has 180 s (`STANDALONE_ANSWER_LIMIT`); the apps
  that open a window keep 30 s, and the log says how long the answer took.
