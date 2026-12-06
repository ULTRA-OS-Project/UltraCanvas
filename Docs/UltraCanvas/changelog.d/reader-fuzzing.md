- **The file readers are fuzzed under the sanitizers.** CorelDRAW (the
  patched libcdr and the CDR plug-in), Xara, OpenDocument Drawing (with the
  ZIP package reader), EPS (the PostScript interpreter) and icons (.ico,
  .icns, PE resources) each have a fuzz target (`Tests/Fuzz/*ReaderFuzz.cpp`,
  `Tests/Fuzz/ReaderFuzzers.cmake`). Each target runs as a ctest smoke run
  with `BUILD_TESTS`, and as a libFuzzer binary under AddressSanitizer and
  UndefinedBehaviorSanitizer with `ULTRACANVAS_BUILD_FUZZERS`. The
  `html-fuzz.yml` workflow's new `readers` job runs all five for four
  minutes whenever one of the readers changes, and for forty on Sundays.
  The first runs found:
  - **XAR**: crafted coordinates overflowed `int` (undefined behaviour) in
    a relative coordinate's delta, a page's size, the viewport, an object's
    bounds and a radial fill's radius.
  - **XAR**: a compressed section that ended early made the reader loop for
    ever (124 bytes were enough).
  - **ODG**: a ZIP entry whose header claimed 2.4 GB was allocated in full.
  - **EPS**: an `arc` with a huge angle looped for ever, and an infinite
    hue in `sethsbcolor` became an integer through NaN; every number a
    program gives is now clamped before it becomes an integer.
  - **CDR**: libcdr visited every pixel a bitmap's header claimed, data or
    no data - an 840-byte file took a second to read. Patched in
    `third_party/libcdr` (its README's fourth patch).
  - **Icons**: a 47-byte .icns whose picture claimed a huge size made the
    image pipeline allocate 150 GB.
  - All of these are fixed, and their inputs are in the seed corpora.
