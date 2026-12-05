- **`ReadFromCHM` has a test and a fixture.** `VirtualFSBridgeChmTest` reads
  a compiled help file (`Tests/fixtures/chm/sample.chm`) through
  `UltraCanvasVirtualFSBridge::ReadFromCHM`: a small page, one of 112 KB
  across LZX reset intervals, a file in a folder, an entry that is not there,
  a file that is no CHM - and that nothing stays in the temp folder. It reads
  the fixture where libmspack is installed (the Linux CI rows now install it)
  and checks the "not available" answer elsewhere.
- **A build without charts or without audio builds and passes its tests.**
  `ChartElementBehaviourTest`, `RichTextEditElementTest`, `KanbanFileDropTest`
  and `ElementPressTakenTest` use chart elements and failed to link with
  `-DULTRACANVAS_ENABLE_CHARTS=OFF`; they are now left out there, as the other
  chart tests are. `FileLoaderExtractTextTest` skips its recording checks in
  a build whose format inventory has no audio
  (`-DULTRACANVAS_ENABLE_AUDIO=OFF`), where a `.wav` is not a recording.
- **The `Fuzz` workflow's main-build job uses ccache**, restored on every
  run and saved by `main`, so a change to one reader no longer recompiles the
  library.
