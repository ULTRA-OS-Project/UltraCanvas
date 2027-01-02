# UltraCanvas/Plugins/Documents/UltraCanvasPDFView.cpp

- **1.13.0** (2026-12-27) OnWheelTravel: the zoom takes a wheel event's measured travel as it comes, on Wayland and the web too; the page and the strip scroll by its whole steps
- **1.12.0** the wheel zooms by the travel the event measured (UCEvent::wheelNotches: Windows, macOS), by its timing where the platform gives none
- **1.11.0** Ctrl+wheel zooms whatever the plain wheel does; where the plain wheel zooms (WheelAction::Zoom), Shift+wheel scrolls; a touchpad's stream of wheel events zooms by a third of a notch each (UltraCanvasWheelZoomStep); zoom steps that arrive between two frames add up (GetPendingZoom); the page is drawn on whole pixels (it was blurred at every other zoom step)
- **1.10.0** LoadFromPath records why it failed (GetLastOpenError) and does not retry a password refusal as a stream
- **1.9.1** a press of a button other than left or right leaves the focus where it is and goes on to the elements around
- **1.9.0**
