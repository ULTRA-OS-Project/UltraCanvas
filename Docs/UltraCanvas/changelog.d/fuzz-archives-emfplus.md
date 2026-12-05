- **VirtualFS: an archive or a compressed stream no longer gets the memory
  it asks for.** Two new fuzz targets - `ArchiveReaderFuzz` (the libarchive
  provider: list, read, test, unpack) and `DecompressFuzz` (the buffer
  decompressors of VirtualFS and of `UltraCanvasVirtualFSBridge`) - found, in
  their first seconds:
  - `ReadFile` allocated the size an entry's header names before reading a
    byte, and a Zstandard or LZ4 frame's recorded content size was allocated
    the same way: a file of twenty bytes could ask for sixteen exabytes and
    end the program. Buffers now grow with the bytes that arrive and stop at
    a limit, `VirtualFS_GetMaxInMemoryBytes()` (2 GiB by default,
    `VirtualFS_SetMaxInMemoryBytes` to change it); beyond it the answer is
    `OutOfMemory`. `FileLoader`'s transparent decompression of `.gz` /
    `.zst` / `.lz4` goes through this code.
  - `ReadFile` crashed on a read error libarchive has no message for (a null
    pointer into a `std::string`), and an entry dated beyond what the
    calendar holds was formatted from a null `tm`.
  - `ExtractAll` ended the whole extraction on a hard link that could not be
    made (one that names itself, in a damaged archive): the entry's bytes
    were written to a file that was never created. Such an entry is now
    listed among those that failed, and the rest is unpacked. Each failed
    extraction also leaked libarchive's owner-name caches; they are no longer
    set up (owners were never restored).
  - The bridge's `ZstdDecompress` now also reads a frame that does not record
    its size (it assumed four times the input and failed otherwise).
  - `ReadFromCHM` (compiled only with libmspack, which no build enables yet)
    unpacked to `/tmp/chm_extract_<address>`, a name another user could
    plant as a link; it uses a private folder. `LZXDecompress` called
    libmspack functions that do not exist and could not have compiled.
  - `VirtualFSMemoryLimitTest` holds the limit; the unpack target also checks
    that nothing is ever written beside the destination folder.
- **Xara: the record reader is bounds-checked as a whole.** `ReadByte`,
  `ReadUInt16` ... `ReadRelativeCoord` and the string readers indexed the
  record with no check of their own - safe only as long as every one of some
  sixty record handlers checked its record's length first. Each now checks
  the read against the stream or the record it is taken from and answers
  zero beyond it, so a handler that misjudges a length reads zeros instead of
  the heap. The four sample drawings read without one refused read.
- **EMF+: fuzzed on its own.** Measured with coverage, `EmfReaderFuzz`
  reached 1.5 % of the EMF+ player's lines (12 of 787): the fuzzer has to
  keep an EMF comment intact around every EMF+ byte it changes. The new
  `EmfPlusFuzz` feeds the records directly, with seeds for every object and
  drawing record, and reaches 98.7 %; two million inputs found nothing. An
  `.emf` with EMF+ records in a comment is a seed of `EmfReaderFuzz` too
  (61 % of the player from the seeds alone).
- The *Fuzz* workflow runs the three new targets (`ArchiveReader`,
  `Decompress`, `EmfPlus`): twelve in all.
