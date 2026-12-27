- **The macOS libraries no longer depend on one server for pixman, freetype
  and fontconfig.** Their sources have a single address, `gitlab.freedesktop.org`,
  which refuses build machines now and then: on pull request #1691 it sent a
  page in the place of pixman's archive, and the macOS build failed for want
  of 800 KB. `scripts/macos-deps.sh` now fills in these archives first, made
  from the same tags on git mirrors by `scripts/vcpkg_seed_gnu_sources.py` -
  byte for byte the file the original address sends, since vcpkg's SHA512
  decides - and the GNU archives from other GNU mirrors when their own servers
  fail. The original address is asked for what is still missing. Android's
  libraries, which use the same script, get the same.
  - **An incomplete set of sources was kept as a complete one.** vcpkg ends a
    download-only run with success whatever is missing, so CI saved its source
    cache without pixman, and no later run would have filled the gap. The
    script now reads vcpkg's log, names the libraries whose source is missing
    and fails, so only a complete set is saved.
