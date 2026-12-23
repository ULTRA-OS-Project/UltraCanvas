- **The media viewer turns to the next file with a finger's swipe.** The
  picture follows the finger with its neighbour beside it, and slides on or
  springs back when let go. A zoomed-in picture is moved by the finger as
  before, and the first and the last file do not go round.
  - A finger's tap on a picture no longer turns to the next file; a mouse's
    click still does. A pinch begun on a picture could turn it as well.
  - A fitted picture is no longer dragged off its place by a finger.
- **A layout for a phone in the media viewer** (`SetPhoneLayout`;
  `MediaViewerWindowOptions::phoneLayout` for its window): a Back button, a
  caption of two lines and a menu above the picture, the information line and
  Details under it, all of a size for a finger. A tap on the picture hides
  both bars and brings them back.
- **The media viewer's window lets go of its file however it is closed.**
  Closed by its title bar or a phone's back key, a video went on playing
  unseen until the next file was opened.
- **`UltraCanvasMediaViewer::SetFilesOnRequest`: a list whose files are fetched
  when they are reached**, for a photo library or a cloud folder; for the
  viewer's window `MediaViewerWindowOptions::requestFile`.
- **`UltraCanvasUIElement::EndScrollByTouch`** tells an element that a finger
  scrolled when the finger lets go and how fast it was, so that it can settle
  by itself in place of being flung on.
