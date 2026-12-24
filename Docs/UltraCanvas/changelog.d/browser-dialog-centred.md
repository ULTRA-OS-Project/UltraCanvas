- **In the browser a dialog opens in the middle of its window.** A dialog is
  fitted to its content and then centred, but the browser backend reported the
  size it had before: a tall one opened too low, and in a small browser window
  its buttons were below the page. `UltraCanvasWASMWindow::SetWindowSize` now
  notes the new size at once, as the other platforms do.
