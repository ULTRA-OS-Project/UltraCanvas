- **Office pictures and the profile picture: any file that can be looked at** -
  `LoadOfficePicture` reads drawings, layered images, a PDF's first page and 3D
  models besides the bitmap types, stored as PNG, or as JPEG where the PNG would be
  large (`UltraCanvasFileLoader::LoadPictureAs`). `IsOfficePictureFile` names them,
  so a document and a slide take them dropped and pasted too; a PDF is still a
  document to open. `UltraCanvasProfilePicture` offers them all and draws them for
  its crop dialog.
  - `LoadOfficePictureInBackground` and `UltraCanvasFileLoader::LoadInBackground`:
    the file read on a worker thread, the picture handed over on the UI thread.
- `LoadOfficePicture`: a camera's raw file is converted; it was kept as the TIFF it
  starts like, which no office program shows.
