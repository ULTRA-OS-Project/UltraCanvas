# UltraCanvas/include/UltraCanvasUIElement.h

- **4.14.1** (2027-01-01) a border's radius may be ThemeRadius::Control, Surface or Mark: the theme's
- **4.14.0** (2026-12-30) IsPointerOver: the pointer is over this element or one inside it
- **4.13.0** OnWheelTravel: an element that scrolls or zooms takes a wheel event's measured travel; every other one keeps getting whole steps through OnEvent
- **4.12.0** EndScrollByTouch: a scroll view that settles itself learns when the finger lets go
- **4.11.0** ForgetDestroyedWindow: an element whose window is being destroyed forgets it, and every element inside it, without SetWindow's work
- **4.10.0** finger-drag scrolling: CanScrollByTouch / ScrollByTouch for a scroll view, ClaimsTouchDrag for an element that uses a finger's drag itself
- **4.9.0** GetAccessiblePartsInterface / GetAccessibleTableInterface: what an element draws itself
- **4.8.0** WarnIfIdentifierReadsAsText, for the one-string constructors: one string is an element's identifier, on every element
- **4.7.1** whether a new element follows the theme is kept in the library, not in a header's inline function: on Windows the program had a copy of its own
- **4.7.0** SetFollowThemeByDefault: whether a new element follows the theme (the policy sets it); ApplyThemeIfFollowing for a constructor's tail; StyleSetByHand: a style set by hand stops the following
- **4.6.0** SetFollowTheme / ApplyTheme / OnThemeChanged: an element that follows the current UltraCanvasTheme
- **4.5.0** the size-only constructor is border-box too, like the full-rect one
- **4.4.0** GetPopupShadow: a soft drop shadow the window paints under a popup
- **4.3.1** default bodies mark unused parameters (void): no -Wunused-parameter
- **4.3.0** accessible name/description overrides, toggle state, range value, value text and default action
- **4.2.0** ArrangeOwnBox: take a box without laying the children out
- **4.1.0** SetBorderRadius: rounded corners without a border
