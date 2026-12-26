- **What the file display says is in the user's language**: the info bar's
  counts ("12 items", "5 files, 7 folders", "3 items selected", "4 MB total"),
  "Loading folder...", an empty display ("Folder is empty!", "No entries", "No
  matches for ..."), "3 items are hidden here" and what a delete reports
  (`FilerDeleteResult::message`) of `UltraCanvasFilerWidget` were English in
  every language. The texts are the framework's, so every application with a
  file display has them.
