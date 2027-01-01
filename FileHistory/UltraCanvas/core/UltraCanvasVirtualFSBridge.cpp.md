# UltraCanvas/core/UltraCanvasVirtualFSBridge.cpp

- **1.4.1** (2026-12-06) ZstdDecompress goes through VirtualFS_DecompressBuffer, so a frame's announced size is not allocated on its word and a frame that records none unpacks too; LZ4Decompress refuses an expected size over the in-memory limit or an int (both found by DecompressFuzzer)
- **1.4.0** ReadFromCHM and the libmspack code removed: nothing defined VIRTUALFS_HAS_LIBMSPACK, so it was never compiled in
- **1.3.0** ExtractArchive hands onExistingFile on to VirtualFS (VirtualFSExtractOptions)
- **1.2.0** CreateArchive hands options.archive.method on as the archive's compressionMethod (refusing a type no archive can be written in)
- **1.1.0** CreateArchive hands options.archive on to VirtualFS
- **1.0.0**
