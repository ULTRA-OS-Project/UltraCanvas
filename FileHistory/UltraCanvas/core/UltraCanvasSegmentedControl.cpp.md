# UltraCanvas/core/UltraCanvasSegmentedControl.cpp

- **1.9.1** (2027-01-01) the corners are the theme's; the control with the keyboard shows the focus line
- **1.9.0** (2026-12-22) style.minFontSize: captions too wide for the control are drawn smaller before they are shortened; a control laid out before it has a window no longer crashes in FitContent mode
- **1.8.0** a one-character caption alone in its segment is centred on its ink (DrawTextCentredOnInk)
- **1.8.0** SetSegmentBadge: a count chip after the caption; in Equal mode the control measures as wide as its widest segment times their number
- **1.7.0** SetSegmentTooltip: the tooltip follows the segment under the pointer
- **1.6.1** a caption stays on one line, shortened with an ellipsis when the segment is too narrow, instead of wrapping out of the segment
- **1.6.0** a caption is centred on its capitals (the layout gets the segment's height), not on its line box, which sat high or low with the font
- **1.5.0** style.iconAsMask tints the icon with the text colour; an icon and a centred caption are centred as one
- **1.4.0** SetSegmentTextColor: a segment's own text colour while unselected
- **1.3.1** the key switch says the keys it ignores (default; -Wswitch)
- **1.3.0**
