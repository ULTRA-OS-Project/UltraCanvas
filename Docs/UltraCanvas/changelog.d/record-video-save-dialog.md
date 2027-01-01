- **The open and save dialogs of the audio and video players and recorders, and
  those `UltraCanvasFileLoader` gives a title, are in the person's language** -
  the title and the file types.
- **A file type names its pattern once.** A description that already held it came
  out twice ("MP4 video (*.mp4) (*.mp4)"): `FileFilter::ToDisplayString()` adds
  the pattern only to a description that has none.
