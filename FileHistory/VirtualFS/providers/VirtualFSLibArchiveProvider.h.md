# VirtualFS/providers/VirtualFSLibArchiveProvider.h

- **1.2.0** (2026-10-31) ApplyArchiveWriteOptions answers NotSupported for a compressionMethod that cannot be written; ResolveLinks
- **1.1.0** creating an archive follows VirtualFSOpenOptions::archiveWrite: compressor level / threads / zstd long mode, the TAR header format, each file's own time, permissions, owner and links, and the exclusions; files are streamed, not read whole
- **1.0.1**
