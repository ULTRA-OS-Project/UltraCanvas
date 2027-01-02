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
| `DocxReaderFuzz.cpp` | the parts of a .docx, one after the other (below), or a whole .docx | the .docx reader (`UltraCanvasDocxFormat.cpp`) and what it reads with: styles, numbering, tables, sections, headers and footers, notes, comments, revisions, fields, drawings (DrawingML and VML), charts, formulas - then the document as plain text, Markdown and HTML | `DocxReaderFuzzer` | `DocxReaderFuzzSmoke` |
| `DocReaderFuzz.cpp` | the streams of a .doc, one after the other (below), or a whole compound file | the Word 97-2003 reader (`UltraCanvasDocLegacyFormat.cpp`, `UltraCanvasOfficeArt.cpp`): the header, the piece table, pages of formatting, styles, lists, tables, sections, notes, text boxes, shapes, pictures - then the same three texts | `DocReaderFuzzer` | `DocReaderFuzzSmoke` |
| `OdtReaderFuzz.cpp` | the parts of an .odt, one after the other (below), or a whole .odt | the OpenDocument text reader (`UltraCanvasOdtFormat.cpp`) and what it reads with: styles, lists, tables, sections, page styles, notes, comments, tracked changes, frames and drawn shapes, chart objects (`UltraCanvasOdfChart.cpp`), MathML formulas, the description of an encrypted package (`UltraCanvasOdfEncryption.cpp`) - then the same three texts | `OdtReaderFuzzer` | `OdtReaderFuzzSmoke` |
| `CDRReaderFuzz.cpp` | a .cdr | the patched libcdr in `third_party/libcdr` and the CDR plug-in's painter (`UltraCanvasCDRPlugin::ParseCDRMemory`) | `CDRReaderFuzzer` | `CDRReaderFuzzSmoke` |
| `XARReaderFuzz.cpp` | a .xar / .web | the Xara reader (`XARDocument`: records, compressed sections, bitmaps, text) and the conversion into the vector model (`XARConverter`) | `XARReaderFuzzer` | `XARReaderFuzzSmoke` |
| `ODGReaderFuzz.cpp` | a .odg package or a .fodg | `ReadODGDocument` and the ZIP package reader under it (`UCZipPackageReader`) | `ODGReaderFuzzer` | `ODGReaderFuzzSmoke` |
| `EPSReaderFuzz.cpp` | an .eps (or a DOS EPS binary) | the EPS reader: the header, the DSC comments and the PostScript interpreter | `EPSReaderFuzzer` | `EPSReaderFuzzSmoke` |
| `IconReaderFuzz.cpp` | an .ico, an .icns or a PE binary | the portable icon reader (`UltraCanvasIconResource.h`); a PE binary through a temporary file | `IconReaderFuzzer` | `IconReaderFuzzSmoke` |
| `PptReaderFuzz.cpp` | a .ppt's "PowerPoint Document" stream (or a whole compound file) | the PowerPoint 97-2003 reader (`UltraCanvasPresentationPpt.h`): the edit chain, records, OfficeArt shapes, text runs, master styles, tables; the compound-file reader under it | - (needs the library) | `PptReaderFuzzSmoke` |

`corpus/html` and `corpus/css` are the seeds, and `html.dict` / `css.dict` are
libFuzzer dictionaries (tags, attributes, entities, properties, values).
`corpus/ppt` holds the stream of `Tests/fixtures/ppt-features.ppt`, the deck
`PresentationPptTest` builds record by record (`built-deck.bin`), and a
compound file whose FAT loops (`cfb-looping-chain.bin`: the first smoke runs
found the compound-file reader copying two gigabytes of it, seconds a file,
until a chain was bounded by the file's sector count); `ppt.dict` holds
record types and edge lengths.

`corpus/cdr`, `corpus/xar`, `corpus/odg` and `corpus/eps` hold small drawings
the framework's own writers made (one of shapes and text, one of pictures and
crops), with the shipped EPS samples; `corpus/icon` the .ico, .icns and PE
binary `IconResourceTest` assembles, and `media/images/dice.ico`. The other
files in them are the inputs the first runs found problems with.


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
| `corpus/docx` | `text.parts` (styles, lists, tables, fields, notes, comments, revisions, sections), `shapes.parts`, `header-shapes.parts`, `gradients.parts`, `vml.parts`, `charts.parts` (five kinds), `formulas.parts`, and `package.docx`, a whole file with a metafile picture: cut down from the .docx files in `Tests/fixtures` or written by hand |
| `corpus/doc` | `*.streams`: the streams of the .doc files in `Tests/fixtures` - character and paragraph formatting, lists and tables, sections, notes, shapes, shapes in headers, gradients |
| `corpus/odt` | `text.parts` (styles, lists, tables, fields, notes, comments, changes, sections, page styles), `frames.parts`, `header-frames.parts`, `shapes.parts`, `gradients.parts`, `patterns.parts`, `drawing.parts` (paths, polygons, custom shapes, groups, turned), `charts.parts` (seven kinds), `formulas.parts`, `encrypted.parts`, and `package.ott`, a copy of `media/templates/office/memo.ott`: cut down from the .odt files in `Tests/fixtures` or written by hand |
| `corpus/emfplus` | written by hand, record by record: `shapes.bin` (rectangles, polygons, ellipses, pies, arcs, curves, Beziers), `objects.bin` (every brush, pen and path encoding, then the records that draw with them and the ones that fall back), `text.bin`, `containers.bin` (save / restore, containers, the world transforms), `continued.bin` (a path sent in two parts). `corpus/emf/emfplus-dual.emf` is `shapes.bin` inside an .emf comment, followed by its GDI copy |
| `corpus/archive` | `plain.*`: the same four entries (two files, a folder, a symbolic link) as zip, 7z, tar, tar.gz / .bz2 / .xz / .zst / .lz4, cpio, xar, ar and a stored cab; `climbing.*`: entries named `../climb.txt` and `/abs.txt`, a link `up -> ..` with a file written through it, a link to itself |
| `corpus/decompress` | one short text per method and envelope: raw deflate, gzip, zlib, Zstandard, an LZ4 block, an LZ4 frame, each behind its method byte |

A .docx or an .odt is a zip and a .doc a compound file, and a mutation of one
mostly damages the container, which then refuses the entry before the reader
has seen any of it. So the three Word targets take the container's parts one after the
other, each under a line with its name, and pack them themselves
(`FuzzParts.h`, and `WordPackageFuzz.h` for the two zips); a file that is a
container already is read as it is:

```
=== word/document.xml
<w:document ...>...</w:document>
=== word/styles.xml
<w:styles ...>...</w:styles>
```

`corpus/dxf/damaged-numbers.dxf` and `corpus/ai/long-object-number.ai` hold
what the first runs found (below), written out by hand. The other seeds
named for a fault - `points-past-record.emf`, `huge-entry.zip`,
`exit-outside-loop.eps`, `shared-stream-points.cdr` and the like - are the
inputs the fuzzers found it with.

A whole Illustrator file and a real drawing run as seeds too, from where they
already are: `media/vector/AI/lighthouse.ai` and
`media/3D/DWG/bagno_3d_1.dwg` (R2013: compressed pages, which the R2000
fixture has none of; at 920 KB it is why the DWG target takes inputs of up to
1 MB). So do `media/vector/CDR/dubai-atlantis.cdr`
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
what it reports. The Word targets compile the readers of
`Plugins/Documents/Word` and what those use of the core
(`WORD_READER_FUZZ_SOURCES`), and link the system's tinyxml2, which is not
instrumented either (left out without it). So `Tests/Fuzz` is also a project of its own (clang for
C as well as C++: miniz is C, and instrumented like the rest):

```sh
# Ubuntu: apt install clang libclang-rt-dev   (drawing readers: libcairo2-dev zlib1g-dev;
#         archives: libarchive-dev libzstd-dev liblz4-dev; Word: libtinyxml2-dev)
cmake -S Tests/Fuzz -B build-fuzz -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
      -DCMAKE_BUILD_TYPE=RelWithDebInfo -DULTRACANVAS_BUILD_FUZZERS=ON
cmake --build build-fuzz
mkdir -p work && cp Tests/Fuzz/corpus/html/* work/
build-fuzz/bin/HTMLParserFuzzer work -dict=Tests/Fuzz/html.dict -max_len=65536 -max_total_time=600
build-fuzz/bin/HTMLParserFuzzer crash-<hash>                      # reproduce one crash

mkdir -p work-dwg && cp Tests/Fuzz/corpus/dwg/* media/3D/DWG/bagno_3d_1.dwg work-dwg/
build-fuzz/bin/DwgReaderFuzzer work-dwg -dict=Tests/Fuzz/dwg.dict -max_len=1048576 -max_total_time=600
```

A reader that starts to need another source file fails to link here first:
add the file to `VECTOR_READER_FUZZ_SOURCES` (or `WORD_READER_FUZZ_SOURCES`),
and to the workflow's `paths`.

The readers in the plug-ins and the core library (CorelDRAW, Xara, ODG, EPS,
icons) need the library, so their fuzzers are targets of the main
project (`Tests/Fuzz/ReaderFuzzers.cmake`). The library is built as always;
each fuzzer compiles its reader's own sources again with the sanitizers and
libFuzzer's coverage, and those stand in for the library's copies:

```sh
cmake -S . -B build -G Ninja -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_C_COMPILER=clang \
      -DCMAKE_BUILD_TYPE=Release -DULTRACANVAS_BUILD_FUZZERS=ON
cmake --build build --target XARReaderFuzzer
mkdir -p work && cp Tests/Fuzz/corpus/xar/* work/
build/bin/XARReaderFuzzer work -max_len=65536 -max_total_time=600
```

The targets set the in-memory limit (`UltraCanvasFileLoader::SetMaxDecompressedSize`)
to 256 MiB, as a viewer of files from strangers would, so a size a header
only claims fails the read rather than the fuzzer's memory limit.

A reader measures the texts of a drawing, so these fuzzers load fonts.
fontconfig keeps the entries of its font patterns in a way LeakSanitizer
cannot follow and would report as leaked; `FuzzLeakSuppressions.cpp` leaves
out what fontconfig itself allocated, and nothing else.

The libFuzzer binaries are built with AddressSanitizer and
UndefinedBehaviorSanitizer. `.github/workflows/html-fuzz.yml` runs each
target for four minutes whenever its reader changes, and for forty on
Sundays, and uploads any crashing input as an artifact; its `readers` job does
the same for the five file readers, all five at once, whenever one of them
changes. The EPS fuzzer's timeout is 90 seconds: a program that runs to the
interpreter's operation budget (`kOpBudget`) takes about 1.5 s in a release
build and longer than ten under the sanitizers.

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
  its record (patch 5 in `third_party/libcdr/README.md`);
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

Later, found by CI runs of pull requests:

- **EPS: a program could keep any amount of memory.** `gsave` copies the
  path, so 1.9 KB that saved a growing path in a loop took all there was
  (found by CI after some weeks). Another such input, which CI saved after it
  ran past the 90-second timeout (`gsave`/`grestore` around a fill in a
  `repeat`, 53 s even without the sanitizers), is
  `gsave-in-loop-from-ci.eps`: about 2 s under the sanitizers now, 0.2 s
  without. Strings, arrays, dictionaries, names and the
  stacks could each do the same, so the limit is not at `gsave`: everything a
  program makes comes from one allocator (`PSAlloc`), which ends the program
  with a warning at 256 MB (`kMaxHeld`), and large copies count towards the
  operation budget. Reading the interpreter for it turned up more, each now a
  case of `Tests/EPSLimitsTest.cpp`: procedures and arrays nested without end,
  names standing for each other and `bind` on a procedure that holds itself
  overflowed the stack; a procedure, or what `forall` goes through, changed
  while it ran was read after it was freed; `colorimage` of no components and
  images of no bits read outside their data; a dictionary that holds itself,
  as many prologs' do, was leaked at every redraw.
- **ODG: an inline picture of three characters, `i==`, ended the
  application.** `Base64Decode` reserved `length / 4 * 3 - padding` bytes,
  which is negative for a text that short (an uncaught `std::length_error`).
  The function is the core's: encoded e-mail subjects and messengers' data go
  through it too. `corpus/odg/picture-cut-short.fodg` is that case.
- **ODG: an arc of 1e14 degrees** in a custom shape's path was more quarter
  turns than an `int` holds (undefined), and one of 1e10 degrees filled the
  memory with curves. `BoundedSweep` draws once round and what is left over
  (`arc-sweep-past-int-from-ci.fodg`, found by the run on `main`, and
  `arc-sweep-of-many-turns.fodg`); one of 1e308 degrees, infinite in radians,
  is left out (`arc-sweep-past-double.fodg`). Reading the reader for other
  numbers that became an `int` unchecked turned up the tiles of a picture
  fill and the lines of a hatch (`picture-fill-tiny-tiles.fodg`,
  `hatch-past-double.fodg`).

The third round - archives, the stream decompressors, EMF+ on its own, and
the Xara record reader made safe by construction:

- **Archives: a read error without a message was a null pointer into a
  `std::string`** (`read-error-without-message.bin`), and a date beyond the
  calendar a null `tm`.
- **Archives: a hard link naming itself ended the extraction.** libarchive
  answers such a link with a warning and creates nothing; the entry's bytes
  were then written to no file, an internal error that stopped the walk and
  leaked the writer's tables (`hard-link-to-itself.bin`). The entry is
  skipped and reported; the rest is unpacked.
- **Decompressors and entries read into memory: nothing beyond the
  in-memory limit** (`VirtualFS_SetMaxDecompressedSize`); the targets lower
  it to 32 MiB so the fuzzer reaches it.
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

What the first runs of the file readers found:

- XAR: a relative coordinate's delta, a page's size and an object's bounds
  were subtracted in `int` and overflowed on crafted coordinates (undefined
  behaviour); so did a radial fill's radius in the converter. The delta now
  wraps in 32 bits as Xara's does, the page size is clamped, and the others
  subtract in floating point (`relative-coord-overflow.xar`,
  `page-corners-overflow.xar`, `viewport-overflow.xar`,
  `radial-radius-overflow.xar`).
- XAR: a compressed section that ends early looped for ever - zlib answers
  `Z_BUF_ERROR` when it can make no progress, and the reader asked again
  (`truncated-compression.xar`, 124 bytes). It now fails the read.
- ODG: a ZIP entry whose header claims 2.4 GB made miniz allocate that much
  before inflating a byte. `UCZipPackageReader` now checks the claim against
  the in-memory limit first.
- EPS: an `arc` with an angle of about -1e300 looped for ever, bringing its
  sweep into range by adding 2 pi; it is folded with `fmod` now
  (`huge-arc-angle.eps`). The first CI run found `sethsbcolor` with an
  infinite hue turning NaN into an integer, undefined behaviour; every
  number a program gives is now clamped before it becomes an integer (an
  image's size, `bitshift` - at most 63 places - and `cvs` of 1e300 had the
  same flaw) (`infinite-hue.eps`, and the input CI found,
  `hsb-nan-from-ci.eps`).
- CDR: libcdr converts a bitmap by visiting every pixel its header claims,
  whether the file holds data for it or not, so an 840-byte file took a
  second to read (over ten under the sanitizers). A bitmap whose data is
  smaller than one bit a pixel is skipped now - the fourth patch in
  `third_party/libcdr` (`bitmap-without-data.cdr`).
- Icons: a 47-byte .icns whose PNG rendition claims a huge size made the
  image pipeline allocate 150 GB. A frame larger than 4096 px a side is
  refused before it is decoded (`huge-frame.icns`).

The Word readers. Fuzzing found the first two of these in the .doc reader
within half a minute each; the others, in both readers, came from reading them
for more of the same, and each is a seed here or a case of
`Tests/WordFormatsTest.cpp`:

- **DOC: a page of formatting was read past its end**, and past the end of the
  file when it was the last (a heap overflow). The number of its runs is the
  page's last byte, up to 255, and a page has room for 101 at most
  (`runs-past-the-page.streams`). Every read of a stream now checks where it
  reads (`ReadU8`, `ReadU16`, `ReadU32`).
- **DOC: room was made for as many characters as the header says**, up to
  four thousand million (`characters-past-the-file.streams`, 1 KB). No more
  than the stream's bytes could be.
- **DOC: the same bytes used again and again.** Groups that are members of
  groups many times over were built every time, 8^14 shapes out of 10 KB
  (`groups-in-groups.streams`); every note, section and text box may name the
  whole of its story (`notes-share-a-story.streams`); a picture that is none
  was looked for at every character that names it. Each has a budget now, 16
  times what the file holds.
- **DOC: styles based on one another by the thousand** overflowed a stack of
  1 MB, which is what a Windows program has
  (`styles-based-on-each-other.streams`), fields inside fields took time by
  their square (`fields-in-fields.streams`), and the sides of a shape were
  subtracted as `int`s (`corners-far-apart.streams`).
- **DOCX: a list level of 2147483647** is an indent of four thousand million
  spaces in Markdown (`list-level-out-of-range.parts`, 889 bytes). A level is
  one of Word's nine.
- **DOCX: a cell that spans 2147483647 columns** made a grid of that many
  (`column-span-of-millions.parts`). A span is at most 1024 columns, and
  `BuildTableGrid` keeps the grid in proportion to the cells there are.
- **DOCX: what the file says once and every part has a copy of**: a link's
  target in each run of the link, a header in each section after it, a list
  level's text in each item, the open comments in each run. All are limited
  (`kMaxSharedText`, `kMaxFurnitureBytes`).
- **DOCX: tables in tables and text boxes in text boxes**, as deep as XML is
  read (500 elements; 100 with a tinyxml2 before version 10), took up to
  700 KB of stack, and a thread may have 512 KB (`tables-in-tables.parts`).
  Forty levels are read.
- **DOCX: a text of nothing but spaces** took time by its square: three
  million of them more than fifteen seconds, 0.2 now.

The OpenDocument text reader. Fuzzing found the first two of these in the
first minute, both in the chart objects that spreadsheets and presentations
(.ods, .odp) read with the same code; the others came from reading on. Each
but the last has a seed here or a case in `Tests/WordFormatsTest.cpp`; the
last was measured on files too large to keep here:

- **ODT: a chart's cell in row 0** ("`$B$0`") was read from in front of the
  table (`chart-cell-in-row-zero.parts`): a wrong address, and a crash or
  whatever lay there. The first row is 1.
- **ODT: a cell's address of many digits or letters** overflowed an `int`
  (`chart-cell-past-any-sheet.parts`).
- **ODT: a range of 268 million cells** in twenty bytes
  (`chart-range-of-millions.parts`), and a table cell repeated a thousand
  times in every row. A chart's ranges name four million cells together, and
  its table has a million; what is past them is left out.
- **Charts: an axis that begins at 1e17 and goes on by 1** never ended, for
  the step is lost in a number of that size (`chart-axis-past-counting.parts`;
  a .docx did the same). The marks are counted now. Columns on one another
  higher than a `double` became an `int` (`chart-sum-past-a-double.parts`).
- **ODT: two thousand million spaces** from one `text:s`
  (`spaces-by-the-billion.parts`, 180 bytes). Writer's 65535 is the most.
- **ODT: a list style's level 2147483647** made a number text of that many
  parts (`list-level-out-of-range.parts`). A level is one of ten.
- **Lists: the item after number 2147483647** was one more than an `int` has
  (`list-past-the-last-number.parts`).
- **ODT: text boxes, notes and sections inside one another**, as deep as XML
  is read, overflowed a stack of 1 MB (`boxes-in-boxes.parts`). Forty
  sections are read, twenty tables, thirteen notes or sixteen text boxes, and
  of spans deeper than eighty the words.
- **ODT: what the file says once and many parts have a copy of**: link
  targets, style names, fonts, colours, tab stops, the text of one tracked
  deletion, the comments that are open, a formula or a chart in any number of
  frames (the .docx reader, too, kept a chart's shapes for every drawing of it:
  4000 drawings, 1 MB of XML, took over 5 GB). All are limited, and an object
  is read once.
- **Time by the square of the size**: a list of 60,000 items, 60,000 tracked
  changes, comments and changes full of blanks, a page style looked for at
  every page, a formula of 300,000 letters (the last in .docx as well).
  Each took more than five seconds, and takes less than half a second now.
