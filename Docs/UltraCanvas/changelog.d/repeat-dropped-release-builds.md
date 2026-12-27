- **A release build that GitHub had no macOS machine for is tried again.** The
  workflow that repeats such builds (`build-result.yml`) goes by the events
  GitHub sends when a Build run ends, and GitHub sends none for a release
  build, which `changelog-fold.yml` starts with the repository's own token: 20
  of the 46 release builds that failed between 2026-11-26 and 2026-12-25 had
  only lost their macOS job that way, and nobody repeated them.
  `scripts/rerun_dropped_builds.py` now looks for them itself, whenever a
  Build run ends and once an hour, and gives them the same six attempts.
  - Only the newest dropped version is repeated, and none once a later build
    of `main` has published: each version has the changes of those before it.
  - GitHub's "Latest" release is the newest version, also when an older one
    is made after it.
