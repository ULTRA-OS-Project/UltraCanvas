- **One scrollbar for every element.** The file view's bar - a round, dark
  thumb on a faint track - is the only one now, 8 px wide instead of 6. The
  text area, rich text edit, spreadsheet, Markdown view, album, calendar and
  video timeline painted bars of their own in seven widths, some in greys no
  theme reached; a rich text edit had a white one in dark mode.
  - `UltraCanvasTheme` has a `shape` (`ThemeShape`, `ThemeScrollbar`): the
    bar's width, distance, ends, and when it shows. A `ScrollbarStyle` that
    states no size takes it each time the bar is drawn, so a change reaches
    bars that exist.
  - `UltraCanvasScrollbarPainter.h` draws every bar, sharp at 125 % and 175 %
    display scaling. Its thumb reaches 3 : 1 on the track in every look.
  - A click on the track turns a page everywhere; the file view, album,
    spreadsheet and timeline jumped, the text elements did nothing. The thumb
    is stronger while pointed at and while held, and a held one follows the
    pointer outside the view too.
- **The person chooses the scrollbar.** `Appearance.conf` takes `scrollbar=`
  (`slim`, `normal`, `wide`), `scrollbarshow=` (`always`, `pointing`, `system`)
  and `corners=` (`square`, `soft`, `round`), and `ULTRACANVAS_HOST_APPEARANCE`
  the same. `HostAppearance` says whether the desktop hides scrollbars that
  are not in use. Lines of the file this version does not know are kept.
- **For code:** the room beside the content is `ScrollbarStyle::Gutter()`;
  `trackSize` is 0 while the theme decides. The text area's `scrollbarWidth`,
  `scrollbarCornerRadius`, `scrollbarThumbInset` and colours, the rich text
  edit's and the Markdown view's `scrollbarWidth` and the scrollbar colours of
  the file view, album, spreadsheet and timeline are one `scrollbarStyle`. An
  application with a theme of its own calls `TakeHostShape` beside
  `TakeHostFonts`.
- `scripts/check_ui_reuse.py` finds a scrollbar drawn by hand and a layout that
  guesses its width; `ScrollbarShapeTest` measures the bar of every element.
- The hex view's marked line no longer runs on under the scrollbar.
