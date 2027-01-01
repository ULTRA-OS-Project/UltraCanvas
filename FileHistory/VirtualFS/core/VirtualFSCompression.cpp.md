# VirtualFS/core/VirtualFSCompression.cpp

- **1.1.0** (2026-12-05) every decoder stops at the in-memory limit (TooLarge): the buffers grow to it and no further, and a size a Zstd or LZ4 header claims is not allocated when it is over it
- **1.0.0**
