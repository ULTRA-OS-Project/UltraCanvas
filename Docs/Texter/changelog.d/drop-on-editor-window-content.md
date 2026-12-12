- **A tab dropped on another editor window is found by that window's
  content.** The window under the drop was looked for from the corner of
  its frame with the size of its content, so the strip of the title bar
  counted as the editor and the same strip at the bottom did not - on
  Windows and macOS always, on Linux since the framework reports the
  frame's corner there too. It is measured from the content's corner now.
