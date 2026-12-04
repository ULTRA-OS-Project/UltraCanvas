- **CI: the macOS Intel row keeps a warm cache.** Only a run on `main` saves
  ccache, and since 2026-11-25 `main` never builds the Intel row - so there
  was no Intel ccache at all, and the vcpkg libraries a `ci:intel` pull
  request built were saved in that pull request's own cache scope, which no
  other pull request can read. Every `ci:intel` run started cold: #1472 on
  2026-12-04 spent 85 minutes building the bundled libraries from source and
  about two hours compiling, against about 13 minutes of compiling with a
  warm ccache. `build.yml` now has a schedule (Mondays and Thursdays, 03:17
  UTC) whose run builds the Intel row alone on `main`'s head: it saves both
  caches where every pull request restores them, and its restores keep them
  from GitHub's 7-day eviction. It runs no other row, no Android check, no
  clean-Ubuntu SDK check and reports no skipped rows; `build-result.yml`
  leaves scheduled runs out, so an Intel-only run never sets a commit's
  "Build result" over the push's build of it.
