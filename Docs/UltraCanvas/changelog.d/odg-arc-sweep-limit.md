- **A damaged LibreOffice drawing could fill the memory or stop the program
  that opened it.** An arc in a custom shape (the enhanced path's `G`) is
  drawn as one curve for every quarter turn, and the file's angle had no
  limit: 1e10 degrees made more than a hundred million curves, and 1e14
  degrees are more quarter turns than an `int` counts (undefined; found by the
  fuzzer on `main`). An arc of more than two turns is now drawn once round
  plus what is left over (`BoundedSweep`): the same ellipse, ending at the
  same place, so what follows it stays where it was. One up to two turns is
  drawn as before.
  - The same conversion without a check, in the same reader
    (`UltraCanvasODGReader.cpp`): a picture fill with tiles of 1e-13 cm (now
    stretched, with the note it already gave for too many tiles) and a hatched
    shape of 1e308 cm (now without its lines). An arc of 1e308 degrees, which
    is no number any more in radians, is left out.
