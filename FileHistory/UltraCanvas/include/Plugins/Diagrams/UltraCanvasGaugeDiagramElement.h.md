# UltraCanvas/include/Plugins/Diagrams/UltraCanvasGaugeDiagramElement.h

- **2.8.0** (2026-12-28) the clock's designs: SetClockDesign (GaugeClockDesign, UltraCanvasGaugeClockDesigns.h), SetClockSeconds, SetClockHours, SetClockCompact; a clock is drawn again when the second (without seconds the minute) changes, at most a fifth of a second late
- **2.7.0** follows the theme: in a dark one its neutral greys and the default text, background, track and clock colours take the dark look (UltraCanvasTheme::ForDarkLook); a colour set by hand is kept
- **2.6.0** LinearBar's track takes SetTrackColor too
- **2.5.0** SetRingCompact / SetRingValueText: CircularRing as a small inline marker
- **2.4.0** SetClockHandColor / SetClockTickColor: an analog clock on a dark face
- **2.3.0**
