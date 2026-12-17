- **Windows opened over a browser page now fit it and can be closed.** In
  the WebAssembly build, the first Standard window is the page's own, and
  the demo, UltraPaint and ArtCreator maximize it to fill the browser
  window. A window opened over it, such as the demo's documentation or
  source view, used to open at the page's top-left corner at its full
  desktop size. It had no title bar, so on a smaller browser window it was
  cut off and could be neither moved nor closed. It also renamed the page.
  Such a window now gets the title bar a dialog has, with a close button.
  The close button asks the window to close as a window manager's does. A
  double click on the bar maximizes or restores the window. A window too
  large for the browser window is made to fit it, one given no position
  is centred, and a click brings it to the front. Its title stays on its
  own bar.
- **A test checks that the demo fills the browser window.** The WebAssembly
  workflow runs `OS/WASM/demo/fullwindow.mjs` on the demo page. It checks
  that the demo covers the page, covers it again after the browser window
  shrinks, and that the documentation window fits and closes.
