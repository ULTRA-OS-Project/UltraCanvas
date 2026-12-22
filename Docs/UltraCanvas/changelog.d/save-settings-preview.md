- **The save settings show what the file will look like.** Beside the controls
  of a picture type - JPEG, PNG, WebP, AVIF, TIFF, GIF and the others the build
  writes and reads - there is now a square part of the picture enlarged, left
  of it a small picture of the whole with a frame that chooses the part and a
  *Zoom* list from 1 to 5 times, and about how large the file will be. It is
  the real file, written in the background with the settings on the screen, and
  follows every change of them. In the media viewer's *Save image as* and *Save
  drawing as*, and in any program that passes the picture
  (`FileDialogOptions::SetPicturePixels`). The new element is
  `UltraCanvasExportPreview`.
- **Quality is greyed out while Lossless is on**, where it has no effect on the
  picture (WebP, AVIF, HEIF, JPEG XL, JPEG 2000), and WebP's *Transparency
  quality* also without *Keep transparency*. A format says so with
  `FileSaveSettingSpec::UnusedWhen`.
- **A lossless AVIF or HEIF is lossless now.** It was still written at the
  Quality that was set and with colour at half the resolution, so colours at
  sharp edges bled: by up to 9 steps of 255 in a test picture, now 1 at most,
  which is the rounding of the format's colour model. Such files get larger.
- The number beside a slider in the save settings follows while the slider is
  dragged, not only when it is let go.
