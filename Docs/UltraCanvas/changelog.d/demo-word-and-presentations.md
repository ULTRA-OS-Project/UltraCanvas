- **Demo: Word documents and presentations in the tree.** *Document support*
  lists **Word Documents (.docx, .doc, .odt)** (was *ODT Documents*, with a
  description that still said "rendered as markdown") and a new
  **Presentations (.pptx, .ppt, .odp)** page
  (`Apps/DemoApp/UltraCanvasPresentationExamples.cpp`): a sample deck in each
  of the three formats (`media/docs/presentation.pptx` / `.ppt` / `.odp`),
  Open and Save As through `UltraCanvasFileLoader`, the slides in
  `UltraCanvasSlideEdit` and the slide sorter, and the show with
  `UltraCanvasSlideShowPlayer` in the page or full screen. The formats are
  in the labels, so the tree's filter finds "docx", "ppt" or "odp".
- **FileLoader: `AddPresentationLoadTypes`** - the Open dialog's types for a
  deck: one "Presentations" filter with every type `LoadPresentation` reads,
  then each under its name.
