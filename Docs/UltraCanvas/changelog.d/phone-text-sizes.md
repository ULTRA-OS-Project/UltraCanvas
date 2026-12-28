- **Android: an application follows the phone's dark mode and text size**
  (Settings, Display, Font size), at its start and when they are switched, as
  it did on the desktops and on iOS. An app with a manifest of its own adds
  `uiMode|fontScale` to `configChanges`; without them Android restarts it.
- **The media viewer's phone layout uses the theme's text sizes.** Its header,
  menu and bar were a third too large: sizes meant as screen units were taken
  as points.
- **The album widget's grid fills its width.** The rest of dividing it by the
  columns was left empty at the right edge, up to six pixels with seven.
- **Album widget: one item per row can show each picture whole**
  (`AlbumConfig::wholeAtOnePerRow`), and a thumbnail drawn larger than it was
  made for asks for a sharper one (`AlbumItem::thumbnailSide`,
  `onSharperThumbnailNeeded`).
