# Fuzzing the HTML reader and the file readers

Everything the HTMLReader reads comes from someone else: a mail body, an
eBook chapter, a web page. These targets feed it bytes nobody would write on
purpose and look for crashes, hangs, sanitizer reports and memory blow-ups.

| Target | Input | Exercises | libFuzzer binary | ctest smoke run |
|---|---|---|---|---|
| `HTMLParserFuzz.cpp` | HTML | `HTML::Parser`, the DOM, the cascade over the document's own `<style>`, `DecodeEntities`, `ExtractPlainText` | `HTMLParserFuzzer` | `HTMLParserFuzzSmoke` |
| `CSSFuzz.cpp` | CSS | `StyleSheet::ParseAppend`, `ParseDeclarationList`, `MediaMatches`, colours and lengths, every property handler of the resolver (as a sheet and as a `style=""`) | `CSSFuzzer` | `CSSFuzzSmoke` |
| `HTMLBuilderFuzz.cpp` | HTML | all of the above, then `ElementBuilder` and the CSSLayout engine at 360 and 1024 px (flex, grid, tables, floats) | - (needs the UI library) | `HTMLBuilderFuzzSmoke` |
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

The parser and CSS targets need nothing but the HTMLReader sources, so
`Tests/Fuzz` is also a project of its own:

```sh
# Ubuntu: apt install clang libclang-rt-dev
cmake -S Tests/Fuzz -B build-fuzz -G Ninja -DCMAKE_CXX_COMPILER=clang++ \
      -DCMAKE_BUILD_TYPE=RelWithDebInfo -DULTRACANVAS_BUILD_FUZZERS=ON
cmake --build build-fuzz
mkdir -p work && cp Tests/Fuzz/corpus/html/* work/
build-fuzz/bin/HTMLParserFuzzer work -dict=Tests/Fuzz/html.dict -max_len=65536 -max_total_time=600
build-fuzz/bin/HTMLParserFuzzer crash-<hash>                      # reproduce one crash
```

The file readers need the library, so their fuzzers are targets of the main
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

The libFuzzer binaries are built with AddressSanitizer and
UndefinedBehaviorSanitizer. `.github/workflows/html-fuzz.yml` runs each
target for four minutes whenever the HTMLReader changes, and for forty on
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
