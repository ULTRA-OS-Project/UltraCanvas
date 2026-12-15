- **UltraClaude is out of the standard build.** `BUILD_ULTRACLAUDE` is off
  by default, so a plain configure and CI leave UltraClaude and its
  `UltraClaudeProxyEnvironmentTest` out, and the Linux package
  (`package-linux.sh`) no longer carries it. `-DBUILD_ULTRACLAUDE=ON` builds
  it again; in CI it is listed in `.github/ci-apps.json` beside UltraFIBU, so
  a pull request labelled `ci:UltraClaude`, or a Build dispatch naming it in
  `apps`, builds and tests it.
