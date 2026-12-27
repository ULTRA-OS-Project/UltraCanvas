- **An EPS file could take all the memory there is.** An `.eps` is a program,
  and one of 1.9 KB that saved a growing path in a loop used more than 12 GB
  (found by the fuzzer in CI). What a program keeps - paths, saved states,
  arrays, dictionaries, strings, names - is now limited to 256 MB; beyond that
  it ends with a warning and what it has drawn so far is shown, as when it
  runs out of operators.
  - Copying large objects counts towards the operator budget, so a file of
    such copies ends within seconds instead of running for hours.
  - No longer a crash: procedures or arrays nested without end, two names
    standing for each other, a procedure that holds itself, an array,
    dictionary or procedure changed while it is being read, a color image
    of no components, an image of no bits.
  - A dictionary that holds itself, as many programs' prologs define, was
    leaked every time the picture was drawn.
  - `EPSLimitsTest` keeps each of these; 30 files from gnuplot, Graphviz,
    Matplotlib, ImageMagick, Ghostscript and the repository draw exactly as
    before.
