- **`UltraCanvasHistogramChart` 1.1.0: all four channels at once, and a
  plot that fits a tool panel.**
  - `HistogramDisplay::All` shows every channel and the overall one
    together: the luminosity behind red, green and blue, each switched off
    and on in the legend.
  - `SetCompact(true)` draws the plot alone - no axes, tick labels, titles or
    legend - for a column beside a picture; the level under the pointer
    still reads out.
  - `SetClipEndPeaks(true)` ends the count axis at the tallest level between
    the two ends: the pile-ups at level 0 and 255 (clipped shadows and
    highlights, a white page) are cut off at the top instead of flattening
    everything between them to a line along the bottom.
  - **A count of five or six digits read "1,0,000".** The read-out's
    grouping subtracted the leading group's length from an unsigned index
    before it reached it, and put a comma wherever the wrapped number
    divided by three. 10,000 pixels at a level now reads "10,000".
  - `HistogramChartRenderTest` covers the four.
