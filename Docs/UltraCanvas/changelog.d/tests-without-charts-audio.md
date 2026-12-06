- **A build without charts or without audio builds and passes its tests.**
  `ChartElementBehaviourTest`, `RichTextEditElementTest`, `KanbanFileDropTest`
  and `ElementPressTakenTest` use chart elements and failed to link with
  `-DULTRACANVAS_ENABLE_CHARTS=OFF`; they are now left out there, as the other
  chart tests are. `FileLoaderExtractTextTest` skips its recording checks in
  a build whose format inventory has no audio
  (`-DULTRACANVAS_ENABLE_AUDIO=OFF`), where a `.wav` is not a recording.
