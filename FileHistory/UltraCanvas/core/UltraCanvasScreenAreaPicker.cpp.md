# UltraCanvas/core/UltraCanvasScreenAreaPicker.cpp

- **1.6.1** (2026-12-31) Space with Ctrl, Alt or Super is a shortcut (the next keyboard layout), not a choice
- **1.6.0** the hint centred on the pointer's monitor or under the caller's bar (SetHintCentre); the glass in a corner of the pointer's monitor
- **1.5.0** a drag stays on the monitor it began on (the rectangle stops at its edges); the size label keeps to that monitor and goes over the rectangle near its bottom - it went by the whole desktop's height, under a shorter monitor's foot
- **1.4.0** SetScreenMarks: a monitor's number drawn large in its middle
- **1.3.1** SetCoveredArea; the glass in the very corner, giving way to what covers it
- **1.3.0** the mouse pointer magnification glass: the capture's pixels around the pointer four times enlarged in a corner, UltraPaint's glass
- **1.2.2** X11, Windows: the window is the capture's size at a display scale above 1 too. SetWindowSize takes logical pixels and was handed the capture's physical ones: at 150 % the frozen screen was shown one and a half times too large, running off the screen, and a drag chose other pixels than it showed. The frozen picture is laid out in logical pixels on every platform (the capture's over the scale; it was given the capture's pixel count)
- **1.2.1** macOS: placed and scaled from the capture's own scale (DesktopScreenImage::scale), on the display the capture shows
- **1.2.0** GetPlacement
- **1.1.0** the window kept above every other (alwaysOnTop); Escape and Enter held for the whole desktop while it is open (Windows, X11)
- **1.0.0** from UltraSnip's overlay 0.4.0 and its capture helpers; on macOS placed in points, above the menu bar (WindowType::Overlay)
