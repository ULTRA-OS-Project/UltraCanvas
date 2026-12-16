- **The file dialog's folder tree shows the folders pinned in UltraFiler.**
  A **Pinned** section (a heart, expanded) now heads the tree of the
  framework's Open / Save / Select Folder dialog, holding the folders pinned
  in UltraFiler's own tree (Pin > Treeview, or a folder dropped on its Pinned
  section) in the order they were pinned - so a folder pinned once is at hand
  in every application. Each opens on a click, expands to its sub-folders and
  takes a drop like any place. The dialog only reads the pins
  (`ReadFilerTreePins`, new header `UltraCanvasFilerPins.h`); a pin whose
  folder is gone is left out, and with nothing pinned the section is absent.
