- **CI: "Build result" no longer re-runs the build of a commit that a push
  has replaced.** A build job GitHub never started is repeated at once - but
  "at once" is when the status job gets its machine, and by then a push can
  have made another commit the pull request's head. The re-run then joined
  the branch's build queue and cancelled the new head's build, which was
  left with no build at all (#1643, 2026-12-24). The pull request's head is
  now read first: a replaced commit's run is left alone. On `main`, where
  there is no pull request to ask, a run that a newer build has followed is
  not repeated either, and says so in red.
