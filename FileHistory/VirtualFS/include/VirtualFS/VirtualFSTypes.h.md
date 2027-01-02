# VirtualFS/include/VirtualFS/VirtualFSTypes.h

- **1.4.0** (2026-12-05) VirtualFSResult::TooLarge: data over the in-memory limit (VirtualFS_SetMaxDecompressedSize)
- **1.3.0** VirtualFSExtractOptions::onExistingFile: ExtractAll asks what to do with an entry whose file exists already (overwrite, skip, or write under another name)
- **1.2.0** compressionMethod (ZIP / 7-Zip method; refused when it cannot be written) and followSymlinks (links inside an archive are followed when reading) are honoured
- **1.1.1** compressionLevel is honoured when creating: the level preset of ZIP / 7-Zip and of a stream compressor
- **1.1.0** VirtualFSArchiveWriteOptions (VirtualFSOpenOptions::archiveWrite): compressor level, threads, zstd long mode, TAR header format, what of a file is kept, symlinks, exclusions
- **1.0.0**
