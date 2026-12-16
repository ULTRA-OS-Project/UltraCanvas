- **WebAssembly builds read Xara drawings.** The XAR plugin is no longer
  compiled out under Emscripten: it is a static library on zlib alone, and
  the Vector plugin's `.xar` / `.web` reader. ArtCreator in a browser saved
  a drawing as `.xar`, the first type it offers, and could not open it
  again ("No reader for this file type"); it opens there now, as on the
  desktop.
