- **A maximized browser window now follows the browser window.** In the
  WebAssembly build, `Maximize()` sized a window to the browser viewport
  once. Resizing or zooming the browser window then left it at the old
  size, or cut it off. The browser window's `resize` now reaches every
  window. A maximized one fills the viewport again, and each one picks up a
  changed pixel ratio, as a desktop window does when it moves to a screen
  with another scale. While a window is maximized, the page shows no
  scrollbars.
