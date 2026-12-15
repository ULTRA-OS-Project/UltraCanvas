- **An area stays on one monitor.** With several monitors, the rectangle
  you drag stops at the edges of the monitor you began on, however far the
  pointer goes on; it could run across onto the next screen. (The
  framework's `UltraCanvasScreenAreaPicker`, framework changelog.)
- **The size label stays in sight at a monitor's bottom.** Near the bottom
  of the monitor it moves over the rectangle, and just inside the
  rectangle's foot when the rectangle is the monitor's full height. It went
  by the whole desktop's height, so on a monitor shorter than the one beside
  it the label was below the monitor's edge.
