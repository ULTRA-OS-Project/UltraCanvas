- **The macOS SDK is on start.ultraos.eu again.** Since 0.9.811 it was built
  in a run of its own, joined the GitHub release and never reached the
  website: the upload job had no condition, and GitHub skips such a job when
  any job before it was skipped, as the Linux check is in a run that builds
  macOS alone. The run ended green. UltraCanvasStart on a Mac found no
  archive of any of those versions there. The next version built for macOS
  is uploaded; the versions from 0.9.811 until then stay without one there.
