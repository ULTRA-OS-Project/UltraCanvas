- **Adding a label the Build does not read no longer restarts the Build.**
  A `labeled` event shared the branch's concurrency group, so adding
  `ci:wasm`, `ci:emulator` or any non-`ci:` label to a pull request
  cancelled its desktop build in progress, which then started again from
  nothing. Such a label now starts a run in a group of its own, whose every
  job is skipped (`build.yml`'s gate); `ci:distro`, `ci:intel` and the
  `ci:<app>` labels start a build as before.
  - `build-result.yml` leaves a run that ended skipped out of a commit's
    newest run, so it can never set "Build result" to a failure over the
    real run.
