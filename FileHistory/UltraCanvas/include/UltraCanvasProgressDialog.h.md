# UltraCanvas/include/UltraCanvasProgressDialog.h

- **2.2.0** (2026-11-20) time left from the whole run so far (EstimateSecondsLeft over CombinedProgress: the share of items and of bytes done, the active time spent), not from the last seconds' speed, which jumped from seconds to hours over many small files
- **2.1.0** ProgressDialogOptions::onBackground: a "Run in background" button that closes the window without cancelling (IsInBackground); startPaused, for a window opened again on paused work
- **2.0.0** the transfer layout: route chips, a strip of figures (speed, time left, items, size; ProgressDialogOptions / SetFigures), Pause / Resume; texts at most four times a second, as plain labels
- **1.1.0** the ring, its track and the percentage take the theme's colours, and again on a theme change while the window is open (the percentage was dark grey on a dark dialog)
- **1.0.0**
