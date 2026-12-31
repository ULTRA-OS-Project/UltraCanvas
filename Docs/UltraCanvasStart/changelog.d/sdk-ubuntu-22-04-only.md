- **On Ubuntu 24.04 it warns before it downloads an SDK that does not work
  there.** The Linux SDK links the library versions of Ubuntu 22.04. On 24.04
  the Tools step found nothing missing, the SDK was downloaded and unpacked,
  and only then the new project failed to link. The Framework step now says
  that the SDK is made for Ubuntu 22.04 and names the way that works, a clone
  built from source, and *Download* asks before it fetches the SDK. The same
  goes for every other Linux that is not built on Ubuntu 22.04; Linux Mint 21
  and Pop!_OS 22.04 are, and get no warning. `--update-check`, `--update-sdk`
  and the report of `--check` and `--plan` say it too.
