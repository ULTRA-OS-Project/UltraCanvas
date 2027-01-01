# UltraCanvas/include/UltraCanvasScreenAreaPicker.h

- **1.6.0** (2026-12-15) the hint and the glass on one monitor: the hint centred on the pointer's monitor, or under a point the caller gives (SetHintCentreX - a bar over the picker), the glass in a corner of the pointer's monitor; both went by the whole desktop, across two monitors' seam or in a corner off any monitor
- **1.5.0** a drag stays on the monitor it began on; the size label keeps to that monitor, over the rectangle near its bottom (ScreenIndexAt, KeepInRect, PlaceSizeLabel); it went by the whole desktop, off a shorter monitor's foot
- **1.4.0** SetScreenMarks: a large number (or any short text) drawn in the middle of each monitor of the dimmed screen, as display settings identify them - for a choice of monitor made beside the picker (UltraSnip's Full screen with several)
- **1.3.1** SetCoveredArea: the glass lies in the very corner and gives way only to what the caller keeps over the picker (it started where the hint starts)
- **1.3.0** the mouse pointer magnification glass (SetMagnifier), as UltraPaint has it
- **1.2.2** X11, Windows: at a display scale above 1 (125 %, 150 %, 200 %) the picker is the size of the capture and shows it one pixel to one; it was that many times too large, and a drag chose other pixels than it showed
- **1.2.1** macOS: the picker opens on the display the capture shows (any of them)
- **1.2.0** GetPlacement: the screen rectangle the picker covers, in the units windows are placed in (a bar kept above it goes onto a monitor it covers)
- **1.1.0** the picker's window is kept above every other, and Escape and Enter are held for it while it is open: it answers after a key that no window had (the Print Screen key through a hook), when the system leaves the keyboard elsewhere
- **1.0.0** from UltraSnip's overlay 0.4.0 and its capture helpers
