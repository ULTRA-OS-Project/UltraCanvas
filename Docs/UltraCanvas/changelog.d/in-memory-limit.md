- **One in-memory limit for everything that inflates a file.** A few
  kilobytes of crafted Deflate, Zstandard, LZ4 or Brotli - or a header that
  only claims a size - used to make a reader allocate until the process
  died. Everything below now stops at one process-wide limit, 2 GiB unless
  set.
  - **The limit**: `UltraCanvasFileLoader::SetMaxDecompressedSize` /
    `GetMaxDecompressedSize` (and `VirtualFS_SetMaxDecompressedSize`
    underneath). A program that opens files from strangers - a viewer, a
    mail attachment preview - sets a lower one at start-up.
  - **VirtualFS**: its buffer decoders (`VirtualFS_DecompressBuffer`) and an
    archive entry read into memory (the libarchive provider's `ReadFile`, now
    read in pieces rather than into the size the entry claims) stop with the
    new `VirtualFSResult::TooLarge`.
  - **`UltraCanvasFileLoader::LoadFile`**: a `.gz`, `.zst` or `.lz4` that
    decompresses past the limit fails to load, with an error that names the
    limit, rather than handing back the compressed bytes.
  - **ZIP packages** (`UCZipPackageReader`: .odg, .docx and the other office
    formats): an entry whose header claims more than the limit is refused
    before miniz allocates for it (`SetMaxEntrySize`, which the file loader
    sets).
  - **The XAR reader**: a compressed section inflates to at most the limit.
  - `DecompressLimitTest` covers the codecs, an archive entry and the file
    loader.
