# UltraCanvas/include/UltraCanvasContainer.h

- **4.13.0** (2026-12-30) the scrollbars in the theme's shape (ScrollbarStyle::Gutter); nothing drawn in the corner between two bars
- **4.12.0** OnWheelTravel: a wheel event's measured travel scrolls the container, a touchpad's fraction as it comes (ScrollByWheelTravel for a derived class)
- **4.11.0** ForgetDestroyedWindow reaches its scrollbars too
- **4.10.0** a finger's drag scrolls it (CanScrollByTouch / ScrollByTouch); its own scrollbar keeps a drag that starts on it (ClaimsTouchDrag)
- **4.9.0** ContainerStyle::FromTheme, ApplyTheme: a container's scrollbars follow the theme; the constructor tail of a container that follows by default
- **4.8.1** the wheel scrolls a container whose bar autoShowScrollbars showed, not only a forced one
- **4.8.0** the corner between two showing scrollbars is painted in the track's colour, not left to whatever is beneath
- **4.7.0** children are laid out clear of a showing vertical scrollbar
- **4.6.0** OnThemeChanged reaches every child
- **4.5.0** FinishArrange for subclasses that place their own children
- **4.4.0** ContainerStyle::clipChildren (false: CSS overflow: visible)
- **4.3.0**
