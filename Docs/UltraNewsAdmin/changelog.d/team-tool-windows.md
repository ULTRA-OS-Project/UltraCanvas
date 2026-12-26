- **No longer in the public downloads.** It is the team's own tool, but unlike
  the other admin tools it was built with the standard build and went out with
  the Windows package and the SDK. It is now in the `admin` group: the Build
  workflow builds and tests it on a pull request labelled `ci:admin`, and the
  Windows packager leaves it out whatever the build tree holds. The team
  builds it from the source.
- **Windows: no console window beside it.** A release build started as a
  console program, so a console window could open with it. `--help` and
  `--version` still print at a prompt.
