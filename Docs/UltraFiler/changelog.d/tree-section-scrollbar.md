- **The folder tree's scrollbar follows a section that comes or goes.**
  Unpinning the last folder hides the tree's "Pinned" section, but the
  scrollbar stayed sized for the rows the section had - a bar over nothing,
  or a scroll range past the last row. The same held for "Remote Drives",
  "RAM Discs", "WSL" and "Cloud Storage" appearing or going away. They are
  now shown and hidden through the tree's `SetNodeVisible`, which measures
  the rows again.
- **Pinning a file closes the menu.** A file - or an application, or a
  selection with a file in it - can only be pinned to Favorites, so after
  ticking Pin › To Favorites (or Unpin › To Favorites) there is nothing left
  to choose and the menu now closes. A folder can go to the Treeview and to
  Favorites, so its Pin and Unpin lists stay open for the other flag.
