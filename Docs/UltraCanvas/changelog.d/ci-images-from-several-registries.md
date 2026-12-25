- **CI no longer hangs on Docker Hub for its container images.** The *Linux
  SDK on a clean Ubuntu 22.04* job took its image as the job's `container:`,
  from Docker Hub alone; when Docker Hub turned the pull away (it limits by
  address, and a hosted runner shares its address with thousands of others)
  none of the job's steps ran and a build whose every row had passed read
  red. `scripts/ci-pull-image.sh` (new) takes an image from the first of
  several registries that answers - Microsoft's mirror, Amazon's copy,
  Docker Hub - and goes round again after a pause when none did; the SDK job
  starts its container from that image in a step, and the database tests'
  MariaDB and MongoDB containers come the same way.
  The UltraStore portal's tests start their MySQL and PostgreSQL the same
  way, in a step instead of as `services:`; a test fails any workflow that
  takes a job container, a service or a `docker run` image from Docker Hub
  alone.
