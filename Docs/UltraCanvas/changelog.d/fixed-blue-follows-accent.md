- **The fixed blue follows the desktop's accent colour.** Elements whose
  style is not built from the theme kept the stock Windows blue
  (`0,120,215`, `0,122,204`) for selections, hover outlines, rubber bands and
  minimap viewports whatever accent the desktop chose. They now read it
  through the new `UltraCanvasTheme::Accented` when they draw - the stock
  blue becomes the theme's accent with its own alpha, any colour an
  application set stays: the Gantt chart, Kanban board, class, ER, flow,
  git graph, mind map, node, PERT, requirement and sequence diagrams, the
  diagram viewport, the spreadsheet and its charts, the notification toast,
  a tree styled by hand. `ButtonStyles::PrimaryStyle` / `SecondaryStyle`,
  `SegmentedControlStyle::Modern` / `Flat` and `BreadcrumbStyle::Pills` /
  `Arrow` / `Steps` take the accent (and `onAccent`) when built - the file
  dialog's path bar among them; the eBook viewer's open contents button, the
  drag badge's outline and the compact clipboard row's selection bar too.
  UltraFiler's own path bar keeps the colours of its setting (#0078D7 by
  default).
- **The media viewer's folder path bar has UltraFiler's design**: arrow
  segments, the folders on the way in the dark look's raised grey, the
  folder shown in #0078D7 with white on it (it was the orange parallelogram
  strip).
- Apps: UltraPaint's and ArtCreator's active tool wash, the desktop
  clipboard panel's search focus ring, UltraAI's model download bar and the
  demo's OCR button and vector-tile hover border take the accent.
