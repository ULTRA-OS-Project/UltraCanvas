- **A second tooltip in the same window no longer ends the program on Wayland.**
  A popup that was hidden kept its last picture on its surface, and shown again
  that is a protocol error: the compositor (labwc, the one ULTRA OS ships, Sway)
  closed the connection. The tooltip's window is shown again for every tooltip
  after the first. `Hide` now takes the picture off.
