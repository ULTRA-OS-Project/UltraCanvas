# UltraCanvas/include/UltraCanvasVirtualFSBridge.h

- **1.4.0** (2026-12-05) ReadFromCHM removed: it needed libmspack, which no build detects, so it only ever reported an error; IsLZXSupported and LZXDecompress say what is there (LZX inside a CAB, through libarchive)
- **1.3.0** ExtractArchive's onExistingFile: what to do with an entry whose file exists already (overwrite, skip, or write it under another name)
- **1.2.0** UCVFSArchiveWriteOptions::method: what CreateArchive compresses a ZIP / 7-Zip with; UCVFSCompressionOptions::type is said to be the buffer compressors' choice only
- **1.1.0** UCVFSArchiveWriteOptions (UCVFSCompressionOptions::archive): the compressor level, threads and zstd long mode, the TAR header format and what of a file CreateArchive stores
- **1.0.0**
