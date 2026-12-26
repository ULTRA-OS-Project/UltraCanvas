- **A finished release build is no longer refused by GitHub (403).** The tag of
  a version was made when its release build published, hours after the version's
  commit. GitHub allows that only while a branch still has the same workflow
  files as the commit, so a change to `build.yml` on `main` in between could
  stop it: 0.9.730, 0.9.734, 0.9.735 and 0.9.764 were built on every platform
  and never released. `changelog-fold.yml` now makes the tag together with the
  version's commit, and the release build uses it.
