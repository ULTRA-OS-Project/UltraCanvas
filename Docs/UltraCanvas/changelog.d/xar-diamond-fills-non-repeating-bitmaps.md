- **Xara drawings: diamond fills and non-repeating bitmap fills.** A green
  ball with a diamond fill vanished from the Filer's preview pane, and a
  shopping-bag sheet's gear, a bitmap fill in a perspective mould, sat too
  high with a tooth cut off.
  - Diamond fills (`TAG_DIAMONDFILL`, and `TAG_SQUAREFILLMULTISTAGE` with
    stops) were read as their first colour, white on a white page. They now
    read as `VectorStorage::MakeDiamondFill`: the colour runs from the centre
    to the edge of the fill's parallelogram, every contour a smaller
    parallelogram like it, and the end colour carries on beyond - measured
    against Xara's PDF export. The model keeps the picture with its stops
    (`PatternData::Diamond`), and the XAR writer writes Xara's diamond record.
  - The XAR plugin's own renderer drew a diamond fill as a radial one; it
    draws the same diamond now. `TAG_SQUAREFILLMULTISTAGE` was read as an
    elliptical fill.
  - `PatternData::Extend` (new) says what lies beyond a pattern's tile:
    `Repeat` (the default), `Pad` (the edge carried on outward, for the
    diamond) or `NoExtend` (the tile once). A Xara bitmap fill marked
    `TAG_FILL_NONREPEATING` is drawn once: the gear's picture repeated into
    the shape where the mould stretched it, and a "Zarch" picture on the
    Backside sample showed a sliver of its next copy along two edges. The XAR
    writer writes the repeat record with every bitmap and diamond fill.
  - The shopping-bag sheet showed no preview on `main` for the same reason as
    the cube logo before it: the mould outline misread three bytes off made
    the drawing about 53 by 56 metres.
