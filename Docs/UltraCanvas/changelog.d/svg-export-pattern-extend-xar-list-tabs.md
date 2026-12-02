- **SVG export: a fill drawn once stays drawn once; Xara numbered lists and
  tabbed text keep their tab stops.**
  - The SVG writer wrote every pattern as a repeating `<pattern>`, so a
    diamond fill or a picture fill Xara draws only once tiled across the
    shape in an exported SVG. A pattern whose `PatternData::Extend` is
    `NoExtend` or `Pad` is now written as one tile that covers the whole
    element it paints, with the picture where its tile lies; a padded diamond
    sits on a rectangle of its outer colour, so the colour carries on past
    the parallelogram. A browser draws both as the framework does.
  - A Xara numbered list in the Filer's preview pane read "1.short" where
    Xara and the XAR plugin's own viewer have "1. short". Xara writes the
    number between two tabs and lays them out on the paragraph's tab ruler,
    which the reader skipped. It now reads the ruler (`TAG_TEXT_RULER`, as
    `XARTabStop`s), the story's left indent and the tabs before each span,
    and the converter ends the number on its right tab and starts the text on
    the next stop, as in Xara's PDF export.
  - The XAR plugin's own viewer lays its lists out the same way: both it and
    the converter call `XARLayoutTabbedLine`, so they put a list's numbers and
    its text in the same places, within a pixel of each other and of Xara's
    PDF. The viewer measures its widths with the font, and the converter
    estimates them. Before, the viewer used fixed indents - the number from
    0.375 em, the text from 1.5 em - which stay only for a list line without
    tabs. A line an item's text wraps onto starts on the paragraph's left
    indent.
  - Ordinary Xara text with tabs is set on its tab stops too, in both
    renderers: a line "Name, tab, Value, tab, 42" ran together as
    "NameValue42". A right or centred stop lines the text after it up with
    the stop. Past the last stop a tab goes to the left indent, if that is
    still ahead, and otherwise to the next half inch.
  - `media/vector/XAR/text_test_2.xar`, a Designer Pro X19 page of text with
    a numbered list and a diamond-filled ball, is a new sample. The XAR demo
    page shows it as a fourth tile, `XARProbeTest` probes it, and
    `XARFidelityTest` checks its six list items against the positions in
    Xara's PDF and its diamond fill.
