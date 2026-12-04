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
| `CdrReaderFuzz.cpp` | a .cdr or .cmx | the CorelDRAW reader: the patched libcdr in `third_party/libcdr` and the CDR plug-in's painter recording its pages (`UltraCanvasCDRPlugin::ParseCDRMemory`) | - (needs libcdr and the plug-in) | `CdrReaderFuzzSmoke` |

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

`corpus/dxf/damaged-numbers.dxf` and `corpus/ai/long-object-number.ai` hold
what the first runs found (below), written out by hand.

A real Illustrator file and a real drawing run as seeds too, from where they
already are: `media/vector/AI/mandalorian-star-wars.ai` and
`media/vector/DWG/Audi-Q5-DWGFree.com_.dwg` (R2013: compressed pages, which
the R2000 fixture has none of). `ai.dict`, `dxf.dict`, `dwg.dict` and
`cdr.dict` hold the formats' keywords, markers and edge counts.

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

The parser and CSS targets need nothing but the HTMLReader sources, and the
Illustrator, DXF and DWG targets nothing but their readers, a handful of
files of the plug-in and the core, cairo and zlib
(`VECTOR_READER_FUZZ_SOURCES` in `CMakeLists.txt`; without cairo and zlib
they are left out). So `Tests/Fuzz` is also a project of its own:

```sh
# Ubuntu: apt install clang libclang-rt-dev   (drawing readers: libcairo2-dev zlib1g-dev)
cmake -S Tests/Fuzz -B build-fuzz -G Ninja -DCMAKE_CXX_COMPILER=clang++ \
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

Still open - **CorelDRAW: a damaged file can take minutes.**
`media/vector/CDR/dubai-atlantis.cdr` with the byte at offset 5705 changed
from 0xD7 to 0x57 and the one at 70052 from 0x6E to 0x66 takes libcdr a
minute and a half: dozens of paths of some 75,000 points each, where the
file's own have eight to sixteen. Nothing is read out of bounds; the time goes into
writing those paths out as property lists. Until libcdr bounds a path's
points by its record, `CdrReaderFuzzSmoke` mutates the small RIFF seed only.
