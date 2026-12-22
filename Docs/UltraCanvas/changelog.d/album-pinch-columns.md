- **Album: two fingers change how many photos fit in a row.** With the new
  `AlbumConfig::pinchItemsPerRow` a pinch on a touch screen goes between
  `pinchMinItemsPerRow` and `pinchMaxItemsPerRow` (3 and 7 by default):
  fingers apart for larger photos, together for more of them. The photo
  between the fingers stays there, and `onItemsPerRowPinched` tells the app
  the new count. It works in the Uniform Grid, Cards, Masonry and Mosaic
  layouts and is off by default; the demo's Album page has it on.
- **Album: a second finger landing no longer clicks the photo under the
  first one.** The touch backends end the first finger's press when another
  joins it, and the album took that for a tap: starting a pinch opened a photo.
