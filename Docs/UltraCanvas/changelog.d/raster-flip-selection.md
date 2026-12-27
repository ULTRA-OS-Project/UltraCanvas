- **`UltraCanvasRasterDocument::FlipSelection(horizontal)`** mirrors the active
  layer's selected pixels inside the selection's bounds, and the selection with
  them, as one undo step. It returns false without a selection or on a locked
  layer. `FlipHorizontal` / `FlipVertical` still turn the whole image.
- **A toolbar item removed while it was in the overflow menu was read after it
  was freed.** `UltraCanvasToolbar` keeps the items that do not fit in a list of
  their own, and `RemoveItem`, `RemoveItemAt` and `ClearItemBadge` left them in
  it, so the next layout touched an element that no longer existed. An element
  the program itself kept stayed hidden for good.
