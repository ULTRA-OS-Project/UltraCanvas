- **A damaged CorelDRAW file could take a minute and a half to open.** In a
  file from CorelDRAW X6 on, an object's record is a reference into one
  stream shared by all objects, and libcdr limited a path's point count by
  what was left of that whole stream - so in a damaged file one path took
  everything up to the stream's end as its points, and so did each record
  after it: a 98 KB sample with two bytes changed produced dozens of paths
  of some 75,000 points each. The vendored libcdr now limits a path's points
  to its own record (patch 4, `third_party/libcdr/README.md`, with an
  upstream-style patch beside the other three). That file opens in 0.05 s;
  the three samples under `media/vector/CDR` export byte for byte the SVG
  they did.
- **DWG: LibreDWG's converters are run without a shell, on files nobody else
  can reach - and a damaged drawing is no longer handed to one by default.**
  - `dxf2dwg` (DWG export) and `dwg2dxf` (the import fallback) were started
    through `std::system` with a command pasted together from paths, and
    their files were `/tmp/uc_dwg_<number>.dwg` / `.dxf`, the number an
    address mixed with a size. Another user of the machine could predict the
    name and plant it first - as a link, so the drawing was written over a
    file of the victim's, or as the "converted" drawing that was then read
    back. A converter under a path with a space in it (`Program Files`) did
    not run at all.
  - Both are now started directly with their arguments as a list
    (`RunProcessCaptured`), on two files in a directory made for the one
    call (`mkdtemp`: an unguessable name, the user's alone) and removed with
    it. They are found by looking along `PATH`, not by asking a shell; an
    empty `PATH` entry - the current directory - is not searched.
  - The import fallback had every drawing the native decoder declined go to
    whatever `dwg2dxf` was on `PATH`. A drawing older than the decoder reads
    (pre-R13) still does. One of a version the decoder does read and has
    just refused is a damaged file, and goes to `dwg2dxf` only when
    `ULTRACANVAS_DWG2DXF` names the program; the import's warning says so.
- **DXF: a whole number too long for an `int` is read as the largest one.**
  Group values, layer colours and flags were read with `atoi` / `atol`, whose
  result is undefined when the digits do not fit.
- **Fuzzing for eight more readers** (`Tests/Fuzz`, see its README): EMF,
  WMF, OpenDocument Drawing, Xara, EPS, icon files (.ico, .icns), QOI images
  and the zip package reader every .odg, .docx, .xlsx, .pptx and .epub is
  opened with. EMF, WMF, QOI and zip are libFuzzer targets of the standalone
  project and deterministic ctests in every `BUILD_TESTS` build
  (`EmfReaderFuzzSmoke`, `WmfReaderFuzzSmoke`, `QoiImageFuzzSmoke`,
  `ZipPackageFuzzSmoke`), and the *Fuzz* workflow runs them like the others.
  The readers that live in plug-ins and the core library (CorelDRAW, ODG,
  Xara, EPS, icons) are fuzzed by `Tests/Fuzz/ReaderFuzzers.cmake`'s targets;
  this adds seeds and dictionaries for them.
  The standalone fuzz project now needs clang for C as well
  (`-DCMAKE_C_COMPILER=clang`): the bundled miniz is instrumented too.
  Every one of the eight had something to find:
  - **EMF and WMF read past the end of the file.** A record names its own
    length, and the counts and offsets inside it are the file's word too: a
    polygon of 65535 points in a record of ten bytes was read out all the
    same. Both readers now read a field only inside the record it belongs
    to, and a point count is no more than the record holds. EMF also
    subtracted the header's frame edges as `int`s, which overflowed.
  - **QOI: a file of 22 bytes could ask for 1.6 GB** and the seconds it takes
    to fill them - the decoder believed the header's width and height up to
    400 million pixels. An image that claims more pixels than its data could
    encode (62 a byte) is refused before anything is allocated. `qoi.h`
    itself is unchanged.
  - **Zip packages: an entry's size was believed.** A package of a few
    hundred bytes could name an entry of four gigabytes and have a document
    reader allocate them. `UCZipPackageReader::ReadEntry` refuses an entry
    that claims more than deflate could make of its compressed bytes, or
    more compressed bytes than the archive is long.
  - **EPS: a file could end the application.** `exit` outside a loop and
    `stop` outside `stopped` threw past the interpreter; both now end the
    program, as in PostScript. `copy` between a dictionary and a string
    dereferenced a null pointer. An arc between far-apart angles took a step
    per turn. The execution budget was forty million operators - nine
    seconds for a 1.5 KB file that only loops - and is ten million; a
    program cut short is reported as before.
  - **OpenDocument Drawing: an ellipse section with an end angle of -1e300
    never finished opening**, and a modifier reference of `$1e308` was
    converted to an index.
  - **Icons: an `.icns` element of noise could take gigabytes.** Elements
    went to the image pipeline to be recognised, and its loaders of last
    resort recognise anything - here as a Targa picture of the size the
    first bytes spelled. Only a PNG or a JPEG 2000 is passed on.
  - **Xara: coordinate arithmetic overflowed** on a damaged file's values;
    coordinates are kept within 2^30 millipoints (378 m) as they are read.
- **Zip packages opened from memory read through the framework's own
  callback.** miniz's added an offset taken from a damaged directory to the
  buffer before checking it (undefined, though nothing was then copied).
