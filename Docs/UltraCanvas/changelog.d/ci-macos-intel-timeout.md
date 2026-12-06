- **CI: the macOS Intel row may run for 360 minutes**, up from 300. That is
  the most a job may run on a GitHub-hosted runner. The Intel runner is
  about five times slower than the ARM one: when it has to build the
  bundled libraries from source, it needs about 320 minutes, and it was
  cut off in its last packaging step.
