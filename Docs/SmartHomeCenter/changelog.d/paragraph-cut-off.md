- **Texts that wrap no longer lose their last line.** A paragraph was given
  a fixed height of its line count times a line that was too short, so on the
  first-run card "No radio adapter was found…" and the note under *Where is
  the home?* stopped halfway through their last line. A paragraph is now as
  tall as its wrapped text, on the first-run steps, the device and scene
  pages and Settings alike.
- **The first-run card grows with its step.** It was a fixed 640 × 520, so a
  step whose texts took more room than that (now that they are as tall as
  they need) would have spilled out of it. It keeps 520 as its least height,
  so the buttons do not jump between short steps, and grows when a step
  needs more.
