- **The emulator test checks UltraViewer and Texter too.** UltraViewer shows a
  PNG and Texter opens a JSON file from the media MobilePC carries, and the
  test fails unless UltraViewer reports the picture on show at its size
  (256 x 256) and Texter its lines - so every application MobilePC carries
  now has to show it did its job on every run. MobilePC logs the same for
  anything handed to them with `--open`.
