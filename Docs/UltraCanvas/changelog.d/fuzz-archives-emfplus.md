- **VirtualFS: the archive provider and the decompressors are fuzzed.** Two
  new fuzz targets - `ArchiveReaderFuzz` (the libarchive
  provider: list, read, test, unpack) and `DecompressFuzz` (the buffer
  decompressors of VirtualFS and of `UltraCanvasVirtualFSBridge`) - run
  against the in-memory limit (`VirtualFS_SetMaxDecompressedSize`) and found:
  - `ReadFile` crashed on a read error libarchive has no message for (a null
    pointer into a `std::string`), and an entry dated beyond what the
    calendar holds was formatted from a null `tm`.
  - `ExtractAll` ended the whole extraction on a hard link that could not be
    made (one that names itself, in a damaged archive): the entry's bytes
    were written to a file that was never created. Such an entry is now
    listed among those that failed, and the rest is unpacked. Each failed
    extraction also leaked libarchive's owner-name caches; they are no longer
    set up (owners were never restored).
  - `Test` answered `Ok` for an archive with an entry whose data does not
    read; it answers `ArchiveCorrupt`. It and `ExtractAll` (which answers
    `ReadError`) stop at such an entry: going on to the next one crashed
    inside libarchive 3.7.2's cabinet reader.
  - `UltraCanvasVirtualFSBridge::ZstdDecompress` allocated the size a frame
    announces - seventeen bytes could ask for exabytes - and failed on a
    frame that records none; it goes through `VirtualFS_DecompressBuffer`
    now, and so stops at the in-memory limit. `LZ4Decompress` refuses an
    expected size over that limit.
  - The unpack target also checks that nothing is ever written beside the
    destination folder.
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
