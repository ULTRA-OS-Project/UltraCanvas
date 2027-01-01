# scripts/check_libcxx_syntax.py

- **2.2.0** a build outside the checkout: no ValueError naming it; the reconfigure goes by the cache's own folders, so a build reached through a symbolic link is not re-homed; one whose cache names another folder (moved, or re-homed) is refused instead of crashing on a missing folder; the generated sources of the build checked are left out wherever it is
- **2.1.0** a private copy of libc++'s headers when none is installed (--fetch-libcxx): installing libc++-dev on Ubuntu 24.04 removes the libunwind-dev that GStreamer's dev package needs
- **2.0.0** every translation unit of the compile database, not only VideoFX's sources with a flag block of their own; Python
- **1.0.0** scripts/check_libcxx_syntax.sh: VideoFX against libc++
