# UltraCanvas/core/UltraCanvasTooltipManager.cpp

- **2.5.5** (2027-01-01) the corners are the theme's
- **2.5.4** (2026-11-18) no crash for a tooltip asked of a window closing: a window not created is no target, the layout stops without a render context, and a text layout that could not be made measures 0
- **2.5.3** PointerLeftWindow: the pointer leaving the window a tooltip belongs to, or the window losing the focus, takes the tooltip away - shown in its own window above every other, it stayed over the window that covered it
- **2.5.2** an element with no window (and a program with no application) asks for a tooltip without crashing: nothing is shown
- **2.5.1** in a window of its own on macOS too
- **2.5.0** shown in a window of its own (WindowType::Tooltip) above every other window, placed on the screen rather than inside the window it belongs to; drawn in that window only where the platform has none
- **1.2.0** SetStyle static
- **2.4.1** long words wrap between characters when they must, so a URL or a path stays inside the tooltip's box
- **2.4.0** the tooltip sits above and to the right of the pointer, clear of the line under it (below the pointer's arrow only when there is no room above)
- **2.3.0**
