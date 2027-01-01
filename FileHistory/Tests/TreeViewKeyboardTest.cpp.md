# Tests/TreeViewKeyboardTest.cpp

- **1.2.1** (2026-11-15) RowShows / RingSides moved to DisplayTestSupport.h, for the list view's test
- **1.2.0** the ring is looked for along the row's edges, on all four sides: a white pixel anywhere in the row also matched the label, white on the selection, so the ring never seemed to go; ULTRACANVAS_TEST_DISPLAY_REQUIRED=1 makes a skip fail
- **1.1.1** the selection is looked for as an area of its colour, so the coloured fringes subpixel antialiasing leaves on black text no longer make the plain row look selected
- **1.1.0** the focus ring, on real pixels
- **1.0.0**
