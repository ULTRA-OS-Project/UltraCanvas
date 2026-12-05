- **Two new cards on the widget board: a system monitor and air quality.**
  - **System monitor** - how busy the processor is, how much memory is in use
    and how full the home folder's disk is, as three rings (blue, orange above
    70 %, red above 90 %); the processor's load over the last two minutes as
    a graph; the memory and the disk in figures and the network's speed in
    each direction. Read every three seconds on a worker thread, only while
    the card is on the board, and updated in place - the board is no longer
    laid out again when nothing but a card's values changed.
  - **Air quality** - at the weather's place, from Open-Meteo's air quality
    API (Copernicus CAMS, no key): the European index (or, with imperial
    units, the US one) large, in its band's colour, with its band's words;
    PM2.5, PM10, ozone and nitrogen dioxide in µg/m³, the UV index, and the
    pollen in the air now (alder, birch, grass, mugwort, olive, ragweed;
    Europe only). Fetched with the weather's refresh interval; **Place**
    chooses the place.
  - Both are in the board's **Add** menu, saved as the `system` and `air`
    kinds. German translations included. Tested by
    `Tests/UltraDesktopWidgetFeedsTest.cpp`.
