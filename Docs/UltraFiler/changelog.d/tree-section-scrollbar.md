- **The folder tree's scrollbar follows a section that comes or goes.**
  Unpinning the last folder hides the tree's "Pinned" section, but the
  scrollbar stayed sized for the rows the section had - a bar over nothing,
  or a scroll range past the last row. The same held for "Remote Drives",
  "RAM Discs", "WSL" and "Cloud Storage" appearing or going away. They are
  now shown and hidden through the tree's `SetNodeVisible`, which measures
  the rows again.
