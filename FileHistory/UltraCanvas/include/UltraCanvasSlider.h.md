# UltraCanvas/include/UltraCanvasSlider.h

- **3.12.1** (2027-01-01) cornerRadius is the theme's unless a number is set: a Field slider as the fields beside it
- **3.12.0** (2026-12-28) takes the keyboard focus, on a click and by Tab, and shows it: AcceptsFocus, SetAcceptsFocus, SetFocusOnClick, hasFocusRing / focusRingColor; with two handles Tab goes from the one to the other and then on
- **3.11.0** a finger dragging along the slider moves its thumb; across it, the view around scrolls
- **3.10.0** sizes itself: MeasureOwnContent / ComputeIntrinsicSizes, GetMinimumSize, and a size given too small across the bar for its ticks, labels or value grows to fit (SetGrowToFit)
- **3.9.0** tick marks and tick labels, stop labels, more handle shapes (Pointer, Bar, Block, FaderCap, NoHandle), a value bubble, a fill origin, a reset value, the Knob / Field / Seek / Ruler / Segmented styles, a buffered (secondary) value, a histogram, colour zones; the circular style draws its value arc over SetArcAngles; the track and fill round their ends with cornerRadius
- **3.8.0** FromTheme sets the value's font at the caption size; the SetStyle rule and the constructor tail
- **3.7.1** a slider that shows no value centres its bar across its box
- **3.7.0** the handle as element roles (slider.handle, slider.handle-border)
- **3.6.0** SliderVisualStyle::FromTheme, ApplyTheme
- **3.5.0** a slider to screen readers, with a value they can read and set
- **3.3.1**
