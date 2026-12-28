- **pixman's source no longer comes from one server only, and an incomplete set
  of the macOS libraries' sources is no longer kept as a complete one.**
  `gitlab.freedesktop.org`, pixman's single address, sent a page in the
  archive's place on pull request #1691, and the macOS build failed for want
  of 800 KB. `scripts/vcpkg_seed_gnu_sources.py` now takes it from copies on
  GitHub first, as freetype and fontconfig already: byte for byte the same
  file, since vcpkg's SHA512 decides. The macOS, iOS and Android libraries all
  use it.
  - vcpkg ends a download-only run with success whatever is missing, so CI
    saved its source cache without pixman, and no later run would have filled
    the gap. `scripts/macos-deps.sh` now reads vcpkg's log, names the libraries
    whose source is missing and fails, so only a complete set is saved.
  - What the mirrors deliver goes into that source cache too, where vcpkg
    would not have added it.
