- **A wave separator cut off the highlight of the button next to it.** A
  bar tucks its `UltraCanvasWaveSeparator` a few pixels over the last button
  of the group before it (a negative margin), and the separator, painted
  after that group, filled the strip with the group's colour again - over the
  button's hover or pressed highlight, whose edge then ended in a straight
  cut. The separator now leaves that strip to the group and paints there only
  the sliver of the next group's colour the curve cuts off, so the highlight
  shows whole with the wave under it. Seen on UltraDesktop's right bar, on
  the last icon of the desktop organiser, and on the taskbar's Applications
  button.
