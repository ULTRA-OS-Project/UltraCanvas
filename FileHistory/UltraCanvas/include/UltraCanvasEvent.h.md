# UltraCanvas/include/UltraCanvasEvent.h

- **2.8.0** (2026-12-31) UCEvent::MayTypeText: whether a key press may type its text, or is a shortcut
- **2.6.0** UCEvent::heldButtons: the mouse buttons held during a MouseMove, where the platform says (Windows, X11) - a press whose release went to another window
- **2.7.0** UCEvent::wheelTouchpad, WheelTravel(); wheelNotches is set by Wayland and the web too, and the application turns it into whole steps for every element that does not take travel (OnWheelTravel)
- **2.5.0** UCEvent::wheelNotches: how far the wheel or the touchpad really moved, in notches and fractions of one, where the platform measures it (Windows, macOS)
- **2.4.0** UCEvent::fromTouch: a mouse event a touch backend made from a finger
- **2.3.0**
