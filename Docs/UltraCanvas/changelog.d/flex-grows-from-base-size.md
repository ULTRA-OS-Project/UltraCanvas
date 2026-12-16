- **Flex items that share a line equally are equal.** A line's free space
  was shared out on top of each item's size *after* its minimum had been
  applied, so two buttons with `flex: 1 1 0` - "half the line each" - came
  out as their own word plus half of what was left: "Auto" narrower than
  "Equalize". It is now shared out from the items' flex base sizes, as CSS
  does (Flexbox 9.7), and a minimum or maximum only decides where an item
  stops: the two buttons are equal, and one whose word needs more than its
  share keeps its word's width while the others share the rest. Nothing is
  ever narrower than its minimum, as before.
  - What changes on screen: rows whose growing or shrinking items have a
    zero (or set) basis or a set width *and* a minimum above it - in
    practice buttons told to share a row. Rows of items sized by their
    content (`flex-basis: auto`, no set width) are as they were. Across the
    test suite and the applications' main windows that is three places: the
    buttons of UltraPaint's Adjust panel, the *add to* buttons of
    UltraOffice's pivot fields, and the SmartHome blind control's rows.
  - A round that catches one item at its minimum and another at its maximum
    freezes only the kind the line came out wrong for; the other is sized
    again from what is then left (it was frozen too, and a third item got
    too little).
  - `CSSLayoutFlexBaseSizeTest` is new.
  - An item can now end up exactly at its minimum width, where it used to
    get its minimum plus a share of the spare room. A minimum that was a
    little too small therefore shows: the demo's page kit worked out a
    card's least width without the gap beside a row item that needs no
    width of its own (the audio recorder's level meter), and the layout
    audit found the recorder's last button 8 px past its edge. The kit
    counts that gap now.
