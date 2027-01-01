# UltraCanvas/core/UltraCanvasSlideshow.cpp

- **1.6.1** (2026-11-25) the transitions' frames come from UltraCanvasSlideTransition, shared with the slide show player
- **1.6.0** Make/Register descriptor: "slideshow" in the element registry, bundled or as a runtime module
- **1.5.1** the slide counter is centred on its capitals, not its line box
- **1.5.0** a picture saved over shows its new content: the drawn paths go to an UltraCanvasImageFileWatch, checked on its worker, never on the paint path
