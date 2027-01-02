# UltraCanvas/include/UltraCanvasScrollbar.h

- **2.7.0** (2026-12-30) drawn, laid out and hit by ScrollbarPainter, in the theme's shape; ScrollbarStyle moved to UltraCanvasScrollbarPainter.h; the thumb is stronger wherever on the bar the pointer is; hidden while not in use where the person chose that
- **2.6.0** ScrollByTravel / OnWheelTravel: a wheel event's measured travel scrolls its share of a notch, a touchpad's fraction at once
- **2.5.0** a finger's drag on a scrollbar is the bar's, never a scroll of the view around it; CanFollowFinger / FollowFinger for the views that scroll by a finger
- **2.4.0** FromTheme under a dark theme: a thumb mixed from the track toward the ink (visible, not the bright control-border grey it was)
- **2.3.0** ScrollbarStyle::FromTheme, ApplyTheme: a standalone bar follows the theme (an owner's bar takes the owner's FromTheme); a SetStyle by hand stops the following
- **2.2.0**
