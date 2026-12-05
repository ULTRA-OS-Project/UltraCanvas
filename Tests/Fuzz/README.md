# Fuzzing the readers of other people's files

Everything the HTMLReader reads comes from someone else: a mail body, an
eBook chapter, a web page. So does every drawing and every presentation that
is opened: an attachment, a download, a file on a stick. These targets feed
the readers bytes nobody would write on purpose and look for crashes, hangs,
sanitizer reports and memory blow-ups.

| Target | Input | Exercises | libFuzzer binary | ctest smoke run |
|---|---|---|---|---|
| `HTMLParserFuzz.cpp` | HTML | `HTML::Parser`, the DOM, the cascade over the document's own `<style>`, `DecodeEntities`, `ExtractPlainText` | `HTMLParserFuzzer` | `HTMLParserFuzzSmoke` |
| `CSSFuzz.cpp` | CSS | `StyleSheet::ParseAppend`, `ParseDeclarationList`, `MediaMatches`, colours and lengths, every property handler of the resolver (as a sheet and as a `style=""`) | `CSSFuzzer` | `CSSFuzzSmoke` |
| `HTMLBuilderFuzz.cpp` | HTML | all of the above, then `ElementBuilder` and the CSSLayout engine at 360 and 1024 px (flex, grid, tables, floats) | - (needs the UI library) | `HTMLBuilderFuzzSmoke` |
| `PptReaderFuzz.cpp` | a .ppt's "PowerPoint Document" stream (or a whole compound file) | the PowerPoint 97-2003 reader (`UltraCanvasPresentationPpt.h`): the edit chain, records, OfficeArt shapes, text runs, master styles, tables; the compound-file reader under it | - (needs the library) | `PptReaderFuzzSmoke` |
| `AiReaderFuzz.cpp` | a .ai, PDF-based or legacy (anything else is read as the art language alone) | the Adobe Illustrator reader (`UltraCanvasAIReader.cpp`): the PDF container's object references and stream filters (hex, ASCII85, inflate), the header comments, the art language's operand stack, paths, colours, groups and layers | `AiReaderFuzzer` | `AiReaderFuzzSmoke` |
| `DxfReaderFuzz.cpp` | a .dxf | the DXF reader (`UltraCanvasDXFReader.cpp`): tags, the LAYER / LTYPE / STYLE tables, block definitions and their INSERTs, arcs, bulges, splines, hatch boundaries, polyface meshes, text and MTEXT codes | `DxfReaderFuzzer` | `DxfReaderFuzzSmoke` |
| `DwgReaderFuzz.cpp` | a .dwg | the native DWG decoder (`UltraCanvasDWGDecoder.cpp`): section locators, the R2004+ page map and LZ77 pages, the R2007 Reed-Solomon pages, the object map, classes, bit-coded objects - then the DXF reader on the drawing it wrote | `DwgReaderFuzzer` | `DwgReaderFuzzSmoke` |
| `EmfReaderFuzz.cpp` | an .emf | the Enhanced Metafile reader (`UltraCanvasEMFReader.cpp`): record lengths, point and polygon counts, the object table, text records, and the EMF+ records inside comments (`UltraCanvasEMFPlus.cpp`) | `EmfReaderFuzzer` | `EmfReaderFuzzSmoke` |
| `EmfPlusFuzz.cpp` | EMF+ records, as they follow "EMF+" in an .emf comment | the EMF+ player (`UltraCanvasEMFPlus.cpp`) on its own: brush, pen, path, font and format objects (also sent in parts), transforms and containers, every drawing record | `EmfPlusFuzzer` | `EmfPlusFuzzSmoke` |
| `WmfReaderFuzz.cpp` | a .wmf, placeable or not | the Windows Metafile reader (`UltraCanvasWMFReader.cpp`): 16-bit records, polygon counts, object slots, text, an embedded EMF | `WmfReaderFuzzer` | `WmfReaderFuzzSmoke` |
| `QoiImageFuzz.cpp` | a .qoi | the QOI decoder (`libspecific/Cairo/qoi.cpp`), as the file has it and as RGBA | `QoiImageFuzzer` | `QoiImageFuzzSmoke` |
| `ZipPackageFuzz.cpp` | a zip package | `UCZipPackageReader` over the bundled miniz - what every .odg, .docx, .xlsx, .pptx and .epub is opened with: the central directory, then every entry listed and read | `ZipPackageFuzzer` | `ZipPackageFuzzSmoke` |
| `ArchiveReaderFuzz.cpp` | an archive: zip, 7z, tar (plain or compressed), cpio, cab, xar, ar | VirtualFS's `VirtualFSLibArchiveProvider` over the system's libarchive: opened from memory, every entry described, the first few read, the whole tested, then unpacked - whole and one entry by name - into a folder beside which nothing may appear | `ArchiveReaderFuzzer` | `ArchiveReaderFuzzSmoke` |
| `DecompressFuzz.cpp` | one byte choosing the method, then a compressed stream | `UltraCanvasVirtualFSBridge::Decompress` / `DecompressAuto` and `VirtualFS_DecompressBuffer`: deflate, gzip, Zstandard, LZ4 blocks and frames | `DecompressFuzzer` | `DecompressFuzzSmoke` |
| `CdrReaderFuzz.cpp` | a .cdr or .cmx | the CorelDRAW reader: the patched libcdr in `third_party/libcdr` and the CDR plug-in's painter recording its pages (`UltraCanvasCDRPlugin::ParseCDRMemory`) | `CdrReaderFuzzer` (main build) | `CdrReaderFuzzSmoke` |
| `OdgReaderFuzz.cpp` | an .odg / .otg package or a flat .fodg | the OpenDocument Drawing reader (`UltraCanvasODGReader.cpp`): styles and their inheritance, enhanced-geometry paths and equations, transforms, gradients, embedded pictures | `OdgReaderFuzzer` (main build) | `OdgReaderFuzzSmoke` |
| `XarReaderFuzz.cpp` | a .xar | the Xara reader (the XAR plug-in's `XARDocument`, through `XARConverter`): tagged records, zlib-compressed sections, paths, colours and bitmaps by reference | `XarReaderFuzzer` (main build) | `XarReaderFuzzSmoke` |
| `EpsReaderFuzz.cpp` | an .eps | the EPS plug-in's PostScript interpreter (`EPSDocument`): loaded, then rendered to a small page | `EpsReaderFuzzer` (main build) | `EpsReaderFuzzSmoke` |
| `IconReaderFuzz.cpp` | an .ico or .icns | `DecodeIconFileBytes` (`UltraCanvasIconResource.cpp`): the icon directory, BMP and PNG frames, .icns chunks and their packed pictures | `IconReaderFuzzer` (main build) | `IconReaderFuzzSmoke` |

"(main build)": the reader lives in a plug-in or in the core library, so the
target has no build of its own. See *The targets of the main build* below.

`corpus/html` and `corpus/css` are the seeds, and `html.dict` / `css.dict` are
libFuzzer dictionaries (tags, attributes, entities, properties, values).
`corpus/ppt` holds the stream of `Tests/fixtures/ppt-features.ppt`, the deck
`PresentationPptTest` builds record by record (`built-deck.bin`), and a
compound file whose FAT loops (`cfb-looping-chain.bin`: the first smoke runs
found the compound-file reader copying two gigabytes of it, seconds a file,
until a chain was bounded by the file's sector count); `ppt.dict` holds
record types and edge lengths.

The drawing readers' seeds are small on purpose - a mutation of a short file
reaches further than one of a long file - and written by this framework where
it can write the format:

| Corpus | Seeds |
|---|---|
| `corpus/ai` | `legacy.ai`, the version 8 file `AIReaderTest` reads; `private-data.ai`, the same art in a PDF's two private data streams (one deflated, one hex-encoded and deflated) |
| `corpus/dxf` | `written.dxf`, a drawing from the DXF writer (hatches with spline edges, a dashed line, text); `blocks.dxf`, the drawing `DWGReaderTest` builds its block checks on |
| `corpus/dwg` | `r2000.dwg`, a copy of `Tests/DataFormats/cad-test-document.r2000.dwg` |
| `corpus/cdr` | `written.cdr`, a version 7 drawing from the CDR writer |
| `corpus/emf`, `corpus/wmf`, `corpus/xar` | `written.*`, the same small drawing from each format's writer |
| `corpus/odg` | `written.odg`, that drawing as a package; `flat.fodg`, a flat-XML drawing written by hand: inherited styles, a gradient, a path, a transformed polygon, a custom shape with equations, an inline picture |
| `corpus/eps` | `written.eps` from the EPS writer; `program.eps`, a page that uses the language: procedures, `for`, `ifelse`, dictionaries, arrays, an inline image, text |
| `corpus/icon` | `three-sizes.ico` (a 32-bit, a 4-bit and a PNG frame); `packed-and-png.icns` (a packed 16-pixel picture with its mask, and a PNG) |
| `corpus/qoi` | `small.qoi`, a copy of `media/images/test_small.qoi` |
| `corpus/zip` | `package.zip`: a stored entry, a directory, a deflated entry |
| `corpus/emfplus` | written by hand, record by record: `shapes.bin` (rectangles, polygons, ellipses, pies, arcs, curves, Beziers), `objects.bin` (every brush, pen and path encoding, then the records that draw with them and the ones that fall back), `text.bin`, `containers.bin` (save / restore, containers, the world transforms), `continued.bin` (a path sent in two parts). `corpus/emf/emfplus-dual.emf` is `shapes.bin` inside an .emf comment, followed by its GDI copy |
| `corpus/archive` | `plain.*`: the same four entries (two files, a folder, a symbolic link) as zip, 7z, tar, tar.gz / .bz2 / .xz / .zst / .lz4, cpio, xar, ar and a stored cab; `climbing.*`: entries named `../climb.txt` and `/abs.txt`, a link `up -> ..` with a file written through it, a link to itself |
| `corpus/decompress` | one short text per method and envelope: raw deflate, gzip, zlib, Zstandard, an LZ4 block, an LZ4 frame, each behind its method byte |

`corpus/dxf/damaged-numbers.dxf` and `corpus/ai/long-object-number.ai` hold
what the first runs found (below), written out by hand. The other seeds
named for a fault - `points-past-record.emf`, `huge-entry.zip`,
`exit-outside-loop.eps`, `shared-stream-points.cdr` and the like - are the
inputs the fuzzers found it with.

A real Illustrator file and a real drawing run as seeds too, from where they
already are: `media/vector/AI/mandalorian-star-wars.ai` and
`media/vector/DWG/Audi-Q5-DWGFree.com_.dwg` (R2013: compressed pages, which
the R2000 fixture has none of). So do `media/vector/CDR/dubai-atlantis.cdr`
(a zip of streams, as CorelDRAW X4 and later write), `ODG/gradients.odg`,
`XAR/Apple5.xar`, the two under `EPS` and `media/images/dice.ico`. Each
target has a dictionary of its format's keywords, markers and edge counts
(`ai.dict` ... `zip.dict`).

## The smoke runs (every build)

`FuzzSmokeMain.cpp` stands in for libFuzzer's driver. It runs every seed once,
then a fixed number of deterministic mutations of them (bit flips, dictionary
tokens, deleted, repeated and spliced ranges), with any compiler. With
`BUILD_TESTS` they are ctests, so a parser change that crashes on the corpus
fails the build like any other test. The smoke runs find far less than real
fuzzing, but they catch the shallow cases on every build.

```sh
build/bin/HTMLParserFuzzSmoke -runs=3000 -seed=7 -dict=Tests/Fuzz/html.dict Tests/Fuzz/corpus/html
build/bin/HTMLBuilderFuzzSmoke -runs=0 crash-input.html          # replay one file
build/bin/CSSFuzzSmoke -save_last=last.css -runs=100000 Tests/Fuzz/corpus/css   # last.css: what crashed
```

## Real fuzzing (clang)

The parser and CSS targets need nothing but the HTMLReader sources; the QOI
and zip targets nothing but the decoder and the bundled miniz; and the
Illustrator, DXF, DWG, EMF and WMF targets nothing but their readers, a
handful of files of the plug-in and the core, cairo and zlib
(`VECTOR_READER_FUZZ_SOURCES` in `CMakeLists.txt`; without cairo and zlib
they are left out). The archive and decompressor targets compile VirtualFS
and its bridge from their sources and link the system's libarchive and zlib
(left out without them), and Zstandard and LZ4 where they are installed -
VirtualFS builds those two in only on request, the fuzzer always. libarchive
itself is not instrumented: those targets are about what VirtualFS does with
what it reports. So `Tests/Fuzz` is also a project of its own (clang for
C as well as C++: miniz is C, and instrumented like the rest):

```sh
# Ubuntu: apt install clang libclang-rt-dev   (drawing readers: libcairo2-dev zlib1g-dev;
#         archives: libarchive-dev libzstd-dev liblz4-dev)
cmake -S Tests/Fuzz -B build-fuzz -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
      -DCMAKE_BUILD_TYPE=RelWithDebInfo -DULTRACANVAS_BUILD_FUZZERS=ON
cmake --build build-fuzz
mkdir -p work && cp Tests/Fuzz/corpus/html/* work/
build-fuzz/bin/HTMLParserFuzzer work -dict=Tests/Fuzz/html.dict -max_len=65536 -max_total_time=600
build-fuzz/bin/HTMLParserFuzzer crash-<hash>                      # reproduce one crash

mkdir -p work-dwg && cp Tests/Fuzz/corpus/dwg/* media/vector/DWG/Audi-Q5-DWGFree.com_.dwg work-dwg/
build-fuzz/bin/DwgReaderFuzzer work-dwg -dict=Tests/Fuzz/dwg.dict -max_len=262144 -max_total_time=600
```

A reader that starts to need another source file fails to link here first:
add the file to `VECTOR_READER_FUZZ_SOURCES`, and to the workflow's `paths`.

The libFuzzer binaries are built with AddressSanitizer and
UndefinedBehaviorSanitizer. `.github/workflows/html-fuzz.yml` runs each
target for four minutes whenever its reader changes, and for forty on
Sundays, and uploads any crashing input as an artifact.

### The targets of the main build

CorelDRAW, OpenDocument Drawing, Xara, EPS and the icons are read by plug-ins
and the core library, which the standalone project does not build. Their
libFuzzer binaries come from the main build with
`-DULTRACANVAS_BUILD_FUZZERS=ON`. In each, the reader's own sources are
compiled a second time under AddressSanitizer and UndefinedBehaviorSanitizer
and with coverage (`ultracanvas_fuzz_instrumented` in `CMakeLists.txt`: the
patched libcdr and the CDR plug-in; the ODG reader, its converter and the zip
package reader; the Xar plug-in and its converter; the EPS plug-in; the icon
decoder) and linked in front of the project's libraries, which stay as the
build compiled them. `MainBuildFuzz.cmake` is a configuration of the main
build with just what these need - the core library, VirtualFS and the vector
plug-ins, no application:

```sh
cmake -S . -B build-fuzz-main -G Ninja -C Tests/Fuzz/MainBuildFuzz.cmake
cmake --build build-fuzz-main --target XarReaderFuzzer
mkdir -p work-xar && cp Tests/Fuzz/corpus/xar/* media/vector/XAR/Apple5.xar work-xar/
ASAN_OPTIONS=detect_container_overflow=0:detect_leaks=0 \
build-fuzz-main/bin/XarReaderFuzzer work-xar -dict=Tests/Fuzz/xar.dict -max_len=131072 -max_total_time=600
```

The two `ASAN_OPTIONS` are needed because only the reader is instrumented: a
`std::vector` filled on one side of that line and grown on the other trips
AddressSanitizer's container annotations, and the start-up allocations of
GLib, fontconfig and Pango are reported as leaks. What is not seen this way
is a fault inside the uninstrumented rest (the vector storage a reader fills,
cairo); for that, give the whole build the flags
(`-DCMAKE_C_FLAGS=... -DCMAKE_CXX_FLAGS="-fsanitize=fuzzer-no-link,address,undefined"`),
which works and is a much longer build.

The workflow's `fuzz-main-build` job builds that configuration once and runs
the five one after another - three minutes each when a reader changes,
twenty-five on Sundays.

## When a crash turns up

1. Reproduce it with the smoke binary or the fuzzer and the saved input.
2. Fix the cause in the reader, not in the target.
3. Add the input, minimised (`-minimize_crash=1`), to the target's corpus
   directory, so every later build replays it.

What the first runs found, and what fixed it:

- Ten thousand nested `<div>`s overflowed the stack in the resolver (and would
  have in the builder, the layout and the DOM destructor). The parser now caps
  the depth at `HTML::kMaxTreeDepth` (`corpus/html/nesting.html` is that case).
- `grid-column: span 9` in a three-column grid hung the grid engine's
  auto-placement. Such an item now adds implicit columns.
- Nested flex containers took time exponential in their depth, because each
  element cached a single measurement. `Element::measureCache` fixed that.

The drawing readers' first runs, a few minutes each:

- **DXF: a spline of a higher degree than its control points can carry read
  past them** (a heap overflow in `DeBoor`, from a SPLINE or from a hatch's
  spline edge). Such a spline is now drawn as its control polygon, as one
  with too few knots already was.
- **DXF: an arc between far-apart angles never ended.** The end angle was
  brought past the start angle a turn at a time: millions of steps for an
  angle of 1e9, and no end at 1e300, where adding a turn changes nothing.
  `TurnPast` computes it, and `AppendArc` draws at most the first turn and
  what is left over.
- **DXF: a DIMENSION inside the block it is drawn through** expanded that
  block inside itself, seventeen levels deep: a file of four kilobytes ran
  into the fuzzer's two-gigabyte limit. It is refused like an INSERT of its own block, and block
  references as a whole have a budget (`kMaxExpandedRecords`).
- **DXF: `$INSUNITS` of 9e71** was converted to an `int` (undefined).
- **AI: a private data index or an object number of twenty digits**
  overflowed the `int` it was read into.
- **DWG: a count the object cannot hold was read anyway** - vertex ids, with
  no limit at all, four thousand million times; points, knots, reactors and
  owned handles up to their caps, in every damaged object. `BitReader::Fits`
  checks a count against what is left of the object.

- **CorelDRAW: a damaged file took a minute and a half.** In a file from X6
  on, an object's record is a reference into one stream shared by all
  objects, and libcdr limited a path's point count by what was left of that
  stream: `dubai-atlantis.cdr` with two bytes changed gave dozens of paths of
  some 75,000 points each. The vendored libcdr now limits a path's points to
  its record (patch 4 in `third_party/libcdr/README.md`);
  `corpus/cdr/shared-stream-points.cdr` is that file and parses in 0.05 s.

The second round - EMF, WMF, OpenDocument Drawing, Xara, EPS, icons, QOI and
zip packages - found something in every one within two minutes:

- **EMF and WMF: fields and points were read wherever a record said they
  were**, past the record and past the end of the file (a heap overflow,
  found in the first second of each). Both readers now read a field only
  inside the record it belongs to, and a point count is no more than the
  record holds. EMF also subtracted the header's frame edges as `int`s.
- **QOI: fourteen bytes could ask for 1.6 GB.** The decoder allocates and
  fills what the header's width and height say, up to 400 million pixels,
  whatever the file holds. `qoi_decode` now refuses an image with more
  pixels than its data could encode (62 a byte).
- **Zip: an entry's size was believed.** miniz allocates the uncompressed
  size the directory names before inflating a byte. `ReadEntry` refuses an
  entry that claims more than deflate could make of its compressed bytes, or
  more compressed bytes than the archive has.
- **EPS: `exit` outside a loop ended the application**, and so did `stop`
  outside `stopped` (an uncaught exception). `copy` between a dictionary and
  a string dereferenced nothing. An arc between far-apart angles was the DXF
  hang over again. And the interpreter's budget of forty million operators
  was nine seconds for a 1.5 KB file; it is ten million.
- **ODG: an ellipse section with an end angle of -1e300** was the same hang
  (`SweepDegrees`); a modifier reference of `$1e308` was converted to an
  index (undefined).
- **Icons: an .icns element of noise was decoded as a Targa picture** of
  whatever size its first bytes spelled. The element went to the image
  pipeline to be recognised, and the loaders of last resort recognise
  anything. Only a PNG or a JPEG 2000 is passed on now.
- **Xara: coordinate differences overflowed `int`.** Coordinates are kept
  within 2^30 millipoints (378 m) as they are read.

The third round - archives, the stream decompressors, EMF+ on its own, and
the Xara record reader made safe by construction:

- **Archives: `ReadFile` allocated what an entry's header said.** A cpio
  header naming a size of gigabytes got them before a byte was read. The
  buffer now grows with the bytes that arrive, up to
  `VirtualFS_GetMaxInMemoryBytes()` (`corpus/archive/huge-entry-size.bin`).
- **Archives: a read error without a message was a null pointer into a
  `std::string`** (`read-error-without-message.bin`), and a date beyond the
  calendar a null `tm`.
- **Archives: a hard link naming itself ended the extraction.** libarchive
  answers such a link with a warning and creates nothing; the entry's bytes
  were then written to no file, an internal error that stopped the walk and
  leaked the writer's tables (`hard-link-to-itself.bin`). The entry is
  skipped and reported; the rest is unpacked.
- **Decompressors: a Zstandard frame's content size was allocated on its
  word** - seventeen bytes asking for exabytes (`zstd-announced-size.bin`),
  in VirtualFS and in the bridge; an LZ4 frame's likewise. One limit now
  serves every in-memory buffer; the targets lower it to 32 MiB so the
  fuzzer reaches it.
- **Nothing was written outside the destination** in any run: the unpack
  target aborts when anything appears beside its folder.
- **EMF+: nothing.** `EmfReaderFuzz` had reached 1.5 % of the player's lines
  (measured with `-fprofile-instr-generate -fcoverage-mapping` over its
  corpus): every mutation has to keep the comment record around the EMF+
  bytes intact. `EmfPlusFuzz` reaches 98.7 % and ran two million inputs
  clean - the player reads through a bounded `Reader` already.
- **Xara: nothing new, by construction now.** The record readers
  (`ReadByte` ... `ReadRelativeCoord`) indexed the record unchecked and
  relied on each handler's own length test. They now check every read
  against the stream or record it comes from (`XARDocument::Readable`) and
  answer zero beyond it. None of the four sample drawings has a read
  refused, and 110,000 fuzzed inputs neither.
