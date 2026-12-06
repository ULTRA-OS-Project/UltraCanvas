- **Fuzzing for the drawing readers: Adobe Illustrator, DXF, DWG and
  CorelDRAW** (`Tests/Fuzz`, see its README). A drawing is somebody else's
  file as much as a mail is, and three of these four readers are code of the
  framework's own. `AiReaderFuzz`, `DxfReaderFuzz` and `DwgReaderFuzz` are
  libFuzzer targets under AddressSanitizer and UndefinedBehaviorSanitizer,
  built from the readers' sources alone (cairo and zlib are all they need),
  and `html-fuzz.yml` - now named *Fuzz* - runs each for four minutes
  whenever its reader changes and for forty on Sundays. CorelDRAW is fuzzed by
  `CDRReaderFuzzer` (`Tests/Fuzz/ReaderFuzzers.cmake`). Every `BUILD_TESTS`
  build runs the three as deterministic ctests (`AiReaderFuzzSmoke`,
  `DxfReaderFuzzSmoke`, `DwgReaderFuzzSmoke`). Each has a seed corpus and a
  dictionary. The first minutes of fuzzing found what follows.
- **DXF: a damaged or hostile drawing could read past memory, never finish
  opening, or take all the memory there is.**
  - A spline of a higher degree than its control points can carry - as an
    entity or as a hatch's edge - was evaluated anyway and read past the end
    of them. It is now drawn as its control polygon.
  - An arc, an ellipse or a hatch's arc edge between far-apart angles hung
    the import: the end angle was brought past the start angle one turn at a
    time, which is millions of steps for an angle of 1e9 and no end at all
    for 1e300. The angle is computed, and an arc of many turns is drawn as
    its first turn and the rest.
  - A DIMENSION inside the block it is drawn through expanded that block
    inside itself, seventeen levels deep: a 4 KB file asked for more than
    2 GB. It is refused, as an INSERT of its own block already was, and the
    import reports `DIMENSION(recursive)`. Block references as a whole now
    have a budget of 250,000 records - some 20 times what the building
    plan under `media/vector/DWG` needs - past which they draw nothing and
    the import reports `INSERT(drawing too large)`.
  - A `$INSUNITS` that is no unit code (9e71) is no unit, where it was
    converted to an integer that cannot hold it.
- **DWG: a count the object cannot hold is damage, where it was a number of
  times to read.** A lightweight polyline's vertex-id count had no limit, so
  one damaged object could be read four thousand million times; points,
  knots, reactors and owned handles were read up to their caps past the end
  of every damaged object. Intact drawings decode as before.
- **Adobe Illustrator: a private data index or object number of more digits
  than an integer holds no longer overflows it.**
- **DXF: a layer colour or a polyface vertex index of -2147483648 is no
  longer negated**, which no `int` can hold.
- **DWG: every read checks its position without overflowing it.** A string
  stream that a short object places before its own start put the read
  position near the top of the integer's range; the bounds check then
  wrapped and the read ran wild.
- **DXF: a hatch's counts are limited to what its record holds.** A boundary
  that claimed 65536 vertices, or a spline edge that many control points,
  got them - all zeros - whether the record had the tags or not, and a block
  drawn many times multiplied that into seconds and gigabytes. A long record
  inside a block also spends more of the block-reference budget.
