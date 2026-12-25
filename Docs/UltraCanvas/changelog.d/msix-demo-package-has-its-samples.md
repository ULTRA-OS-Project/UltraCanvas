- **UltraCanvasDemo's own MSIX package opened to empty pages.**
  `package-win-msix.sh --app UltraCanvasDemo` cut the demo down to the media
  every application reads, leaving out what the demo is there to show.
  - The package now has the complete `media/` (images, vector drawings, 3D
    scenes, videos, sounds) and `Docs/` folders and the source files behind
    *View Source*. The packages of other applications are unchanged.
  - A test compares the package's list with the paths the demo's sources name,
    so a page added later cannot be left without its files.
