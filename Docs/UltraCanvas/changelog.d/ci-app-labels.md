- **CI builds an app outside the standard build only when asked.** Each app
  takes longer to build, so `.github/ci-apps.json` now lists the apps that
  `build.yml` leaves out unless a pull request carries the label
  `ci:<app>` (any case), or a manual run names it in its `apps` input. The
  list holds UltraFIBU, which is no longer built or tested on every row:
  label a pull request that changes it `ci:UltraFIBU`. Adding another app
  is one entry (its name and the CMake options that build it).
