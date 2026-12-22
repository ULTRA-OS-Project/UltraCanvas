- **Album: thumbnails made as they come into view.** With the new
  `onThumbnailNeeded` the album names the tiles in view that have no
  thumbnail, then those just above and below, and `SetItemThumbnail` puts one
  in place without moving the grid or losing the selection. A library of
  20,000 photos opens at once, and no full-size photo is read for a tile.
- **Album: a length on videos and a heart on favourites.**
  `AlbumItem::badgeText` is drawn on a tile's lower right and
  `AlbumItem::favourite` puts a heart on its lower left.
